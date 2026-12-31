#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "cmpbe_options.h"

#define REAL_COMPILER_PATH "/usr/lib64/maleoon910/libbishenggpucompiler_v200.so.15"

static void *g_real_lib = NULL;
static pthread_mutex_t g_log_lock = PTHREAD_MUTEX_INITIALIZER;
static uint32_t g_compile_seq = 0;

/* Pointers + top-level AArch64 tail-call stubs (preserves all regs + stack) */
#define DECL_FORWARD(sym) \
	__attribute__((visibility("hidden"))) void *g_ptr_##sym = NULL; \
	__asm__( \
		".text\n" \
		".align 2\n" \
		".global " #sym "\n" \
		".type " #sym ", %function\n" \
		#sym ":\n" \
		"  adrp x16, g_ptr_" #sym "\n" \
		"  ldr  x16, [x16, :lo12:g_ptr_" #sym "]\n" \
		"  br   x16\n" \
		".size " #sym ", .-" #sym "\n" \
	);

DECL_FORWARD(cmpbe_blend_shadergen_generate_shader)
DECL_FORWARD(cmpbe_chunk_read_MBS2)
DECL_FORWARD(cmpbe_chunk_stream_init_for_read)
DECL_FORWARD(cmpbe_strdict_iter_init)
DECL_FORWARD(cmpbe_strdict_iter_next)
DECL_FORWARD(cmpbe_v2_free_compilation_result)
DECL_FORWARD(cmpbe_v2_free_tmcache)
DECL_FORWARD(CompilerComputeSha1HashKey)
DECL_FORWARD(CompilerFreeCShaderInfoListMemory)
DECL_FORWARD(CompilerQueryReplaceShader)
DECL_FORWARD(CompilerQueryShaderOption)
DECL_FORWARD(HiVoyagerConvertElfToMBS2)
DECL_FORWARD(HivoyagerIsElfBinary)

typedef void (*pfn_init_options)(void *opts);
typedef int (*pfn_set_option_value)(void *opts, uint32_t opt_id, uint32_t val);
typedef void *(*pfn_compile_multi)(
	void *opts,
	uint32_t shader_count,
	const void *const *shader_srcs,
	const size_t *shader_lens,
	void *arg4,
	const uint32_t *stages,
	uint32_t arg6,
	uint32_t arg7,
	void *arg8,
	void *arg9);
typedef void *(*pfn_compile_single)(
	void *opts,
	const void *shader_src,
	size_t shader_len,
	void *arg3,
	uint32_t stage,
	uint32_t arg5,
	uint32_t arg6,
	void *arg7,
	void *arg8);

static pfn_init_options g_real_init_options = NULL;
static pfn_set_option_value g_real_set_option_value = NULL;
static pfn_compile_multi g_real_compile_multi = NULL;
static pfn_compile_single g_real_compile_single = NULL;

static int g_log_enabled = 0;
static const char *g_dump_dir = NULL;
static const char *g_overrides = NULL;
static __thread void *tls_opts_list[8];
static __thread int tls_opts_cnt = 0;

static void record_opts(void *opts) {
	if (!opts) return;
	for (int i = 0; i < tls_opts_cnt; i++)
		if (tls_opts_list[i] == opts) return;
	if (tls_opts_cnt < 8)
		tls_opts_list[tls_opts_cnt++] = opts;
}

static void ensure_init(void) {
	if (g_real_lib)
		return;
	const char *env_log = getenv("CMPBE_SHIM_LOG");
	g_log_enabled = (env_log && env_log[0] && env_log[0] != '0');
	g_dump_dir = getenv("CMPBE_SHIM_DUMP_DIR");
	g_overrides = getenv("CMPBE_SHIM_OVERRIDES");

	const char *real_path = getenv("CMPBE_REAL_SO");
	if (real_path && real_path[0]) {
		g_real_lib = dlopen(real_path, RTLD_NOW | RTLD_LOCAL);
	} else {
		static const char *const candidates[] = {
			"/usr/lib64/maleoon910/libbishenggpucompiler_v200.so.15",
			"/usr/lib/aarch64-linux-gnu/maleoon910/libbishenggpucompiler_v200.so.15",
			"/usr/lib/maleoon910/libbishenggpucompiler_v200.so.15",
			"libbishenggpucompiler_v200.so.15",
		};
		for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
			real_path = candidates[i];
			if (real_path[0] == '/' && access(real_path, R_OK) != 0)
				continue;
			g_real_lib = dlopen(real_path, RTLD_NOW | RTLD_LOCAL);
			if (g_real_lib)
				break;
		}
	}
	if (!g_real_lib) {
		fprintf(stderr, "[cmpbe_shim] FATAL: dlopen(%s) failed: %s\n",
			real_path ? real_path : REAL_COMPILER_PATH, dlerror());
		abort();
	}

#define LOAD_FWD(sym) \
	g_ptr_##sym = dlsym(g_real_lib, #sym); \
	if (!g_ptr_##sym) fprintf(stderr, "[cmpbe_shim] WARN: missing %s\n", #sym)

	LOAD_FWD(cmpbe_blend_shadergen_generate_shader);
	LOAD_FWD(cmpbe_chunk_read_MBS2);
	LOAD_FWD(cmpbe_chunk_stream_init_for_read);
	LOAD_FWD(cmpbe_strdict_iter_init);
	LOAD_FWD(cmpbe_strdict_iter_next);
	LOAD_FWD(cmpbe_v2_free_compilation_result);
	LOAD_FWD(cmpbe_v2_free_tmcache);
	LOAD_FWD(CompilerComputeSha1HashKey);
	LOAD_FWD(CompilerFreeCShaderInfoListMemory);
	LOAD_FWD(CompilerQueryReplaceShader);
	LOAD_FWD(CompilerQueryShaderOption);
	LOAD_FWD(HiVoyagerConvertElfToMBS2);
	LOAD_FWD(HivoyagerIsElfBinary);
#undef LOAD_FWD

	g_real_init_options = (pfn_init_options)dlsym(g_real_lib, "cmpbe_v2_init_options");
	g_real_set_option_value = (pfn_set_option_value)dlsym(g_real_lib, "cmpbe_v2_set_option_value");
	g_real_compile_multi = (pfn_compile_multi)dlsym(g_real_lib, "cmpbe_v2_compile_multiple_shaders");
	g_real_compile_single = (pfn_compile_single)dlsym(g_real_lib, "cmpbe_v2_compile_single_shader");

	if (g_log_enabled) {
		fprintf(stderr, "[cmpbe_shim] loaded %s (overrides=%s, dump_dir=%s)\n",
			real_path, g_overrides ? g_overrides : "(none)", g_dump_dir ? g_dump_dir : "(none)");
	}
}

__attribute__((constructor))
static void shim_ctor(void) {
	ensure_init();
}

static const struct cmpbe_opt_desc *find_opt_by_name(const char *name, size_t nlen) {
	for (size_t i = 0; i < CMPBE_OPTS_COUNT; i++) {
		if (strlen(g_cmpbe_opts[i].name) == nlen &&
		    memcmp(g_cmpbe_opts[i].name, name, nlen) == 0)
			return &g_cmpbe_opts[i];
	}
	return NULL;
}

static const char *find_opt_name_by_id(uint32_t id) {
	for (size_t i = 0; i < CMPBE_OPTS_COUNT; i++) {
		if (g_cmpbe_opts[i].id == id && id != 0)
			return g_cmpbe_opts[i].name;
	}
	return "UNKNOWN";
}

static void apply_overrides(void *opts) {
	if (!g_overrides || !g_overrides[0] || !opts)
		return;
	uint8_t *base = (uint8_t *)opts;
	const char *p = g_overrides;
	while (*p) {
		while (*p == ',' || *p == ' ' || *p == ';')
			p++;
		if (!*p)
			break;
		const char *eq = strchr(p, '=');
		if (!eq)
			break;
		const char *end = eq + 1;
		while (*end && *end != ',' && *end != ';')
			end++;
		size_t klen = (size_t)(eq - p);
		uint32_t val = (uint32_t)strtoul(eq + 1, NULL, 0);

		const struct cmpbe_opt_desc *desc = find_opt_by_name(p, klen);
		if (desc) {
			uint32_t oldv = *(uint32_t *)(base + desc->offset);
			/* Sanity guard: never write through a stale stack pointer */
			if (desc->id == 1 && oldv > 4) {
				if (g_log_enabled) {
					fprintf(stderr, "[cmpbe_shim]   SKIP suspicious %s=%u (stale opts=%p)\n",
						desc->name, oldv, opts);
				}
				p = end;
				continue;
			}
			*(uint32_t *)(base + desc->offset) = val;
			if (g_log_enabled) {
				fprintf(stderr, "[cmpbe_shim]   override %s (id=%u, off=%u): %u -> %u\n",
					desc->name, desc->id, desc->offset, oldv, val);
			}
		} else if (klen > 3 && memcmp(p, "ID:", 3) == 0) {
			uint32_t id = (uint32_t)strtoul(p + 3, NULL, 0);
			g_real_set_option_value(opts, id, val);
			if (g_log_enabled) {
				fprintf(stderr, "[cmpbe_shim]   override ID:%u = %u\n", id, val);
			}
		} else if (klen > 4 && memcmp(p, "OFF:", 4) == 0) {
			uint32_t off = (uint32_t)strtoul(p + 4, NULL, 0);
			if (off + 4 <= CMPBE_V2_OPTIONS_SIZE) {
				uint32_t oldv = *(uint32_t *)(base + off);
				*(uint32_t *)(base + off) = val;
				if (g_log_enabled) {
					fprintf(stderr, "[cmpbe_shim]   override OFF:%u: %u -> %u\n", off, oldv, val);
				}
			}
		}
		p = end;
	}
}

static void dump_options_and_shaders(uint32_t seq, void *opts, uint32_t count,
				     const void *const *srcs, const size_t *lens,
				     const uint32_t *stages, uint32_t arg6, uint32_t arg7) {
	if (!g_log_enabled && !g_dump_dir)
		return;
	pthread_mutex_lock(&g_log_lock);
	uint8_t *base = (uint8_t *)opts;

	if (g_log_enabled) {
		fprintf(stderr, "[cmpbe_shim] === compile #%u count=%u arg6=%u arg7=%u ===\n",
			seq, count, arg6, arg7);
		for (uint32_t i = 0; i < count; i++) {
			uint32_t magic = 0;
			if (srcs && srcs[i] && lens && lens[i] >= 4)
				memcpy(&magic, srcs[i], 4);
			fprintf(stderr, "[cmpbe_shim]   shader[%u]: stage=%u len=%zu magic=0x%08x (%s)\n",
				i, stages ? stages[i] : 999u, lens ? lens[i] : 0, magic,
				magic == 0x07230203u ? "SPIR-V" : "TEXT/OTHER");
		}
		if (opts) {
			fprintf(stderr, "[cmpbe_shim]   active options:");
			for (size_t i = 0; i < CMPBE_OPTS_COUNT; i++) {
				uint32_t v = *(uint32_t *)(base + g_cmpbe_opts[i].offset);
				if (v != 0)
					fprintf(stderr, " %s=%u", g_cmpbe_opts[i].name, v);
			}
			fprintf(stderr, "\n");
		}
	}

	if (g_dump_dir && g_dump_dir[0]) {
		mkdir(g_dump_dir, 0755);
		char path[512];
		snprintf(path, sizeof(path), "%s/compile_%04u_opts.txt", g_dump_dir, seq);
		FILE *f = fopen(path, "w");
		if (f && opts) {
			fprintf(f, "count=%u arg6=%u arg7=%u\n", count, arg6, arg7);
			for (size_t i = 0; i < CMPBE_OPTS_COUNT; i++) {
				uint32_t v = *(uint32_t *)(base + g_cmpbe_opts[i].offset);
				fprintf(f, "id=%u off=%u %s=%u\n",
					g_cmpbe_opts[i].id, g_cmpbe_opts[i].offset,
					g_cmpbe_opts[i].name, v);
			}
			fclose(f);
		}
		for (uint32_t i = 0; i < count; i++) {
			if (!srcs || !srcs[i] || !lens || !lens[i])
				continue;
			uint32_t magic = 0;
			if (lens[i] >= 4)
				memcpy(&magic, srcs[i], 4);
			const char *ext = (magic == 0x07230203u) ? "spv" : "txt";
			snprintf(path, sizeof(path), "%s/compile_%04u_s%u_stage%u.%s",
				 g_dump_dir, seq, i, stages ? stages[i] : 999u, ext);
			FILE *sf = fopen(path, "wb");
			if (sf) {
				fwrite(srcs[i], 1, lens[i], sf);
				fclose(sf);
			}
		}
	}
	pthread_mutex_unlock(&g_log_lock);
}

__attribute__((visibility("default")))
void cmpbe_v2_init_options(void *opts) {
	ensure_init();
	record_opts(opts);
	if (g_log_enabled)
		fprintf(stderr, "[cmpbe_shim] init_options(opts=%p, idx=%d)\n", opts, tls_opts_cnt - 1);
	g_real_init_options(opts);
}

__attribute__((visibility("default")))
int cmpbe_v2_set_option_value(void *opts, uint32_t opt_id, uint32_t val) {
	ensure_init();
	record_opts(opts);
	if (g_log_enabled) {
		fprintf(stderr, "[cmpbe_shim] set_opt(opts=%p, %u=%s, %u)\n",
			opts, opt_id, find_opt_name_by_id(opt_id), val);
	}
	return g_real_set_option_value(opts, opt_id, val);
}

__attribute__((visibility("default")))
void *cmpbe_v2_compile_multiple_shaders(
	void *arg0,
	uint32_t shader_count,
	const void *const *shader_srcs,
	const size_t *shader_lens,
	void *arg4,
	const uint32_t *stages,
	uint32_t arg6,
	uint32_t arg7,
	void *arg8,
	void *arg9)
{
	ensure_init();
	uint32_t seq = __sync_fetch_and_add(&g_compile_seq, 1);

	const char *pass_flt = getenv("CMPBE_SHIM_PASS_FILTER");
	int want_pass = (pass_flt && pass_flt[0]) ? atoi(pass_flt) : 0;
	const char *idx_flt = getenv("CMPBE_SHIM_OPT_IDX");
	int want_idx = (idx_flt && idx_flt[0]) ? atoi(idx_flt) : -1;

	int base_idx = (tls_opts_cnt > (int)shader_count) ? (tls_opts_cnt - (int)shader_count) : 0;
	int live_cnt = tls_opts_cnt - base_idx;

	if (want_pass == 0 || (int)arg6 == want_pass) {
		for (int i = 0; i < live_cnt; i++) {
			if (want_idx < 0 || i == want_idx)
				apply_overrides(tls_opts_list[base_idx + i]);
		}
	}
	void *first_opts = (live_cnt > 0) ? tls_opts_list[base_idx] : NULL;
	dump_options_and_shaders(seq, first_opts, shader_count, shader_srcs, shader_lens, stages, arg6, arg7);

	void *res = g_real_compile_multi(arg0, shader_count, shader_srcs, shader_lens,
					 arg4, stages, arg6, arg7, arg8, arg9);
	/* Pass 7 (SPIR-V -> BIR) is immediately followed by Pass 8 (BIR -> ISA)
	 * reusing the same opts structs. Any other pass (Pass 8 or combined Pass 15)
	 * finishes the pipeline and its stack-allocated opts become invalid on return. */
	if (arg6 != 7)
		tls_opts_cnt = 0;
	if (g_log_enabled) {
		fprintf(stderr, "[cmpbe_shim] compile #%u (arg6=%u, opts_applied=%d) -> ret=%p\n",
			seq, arg6, live_cnt, res);
	}
	return res;
}

__attribute__((visibility("default")))
void *cmpbe_v2_compile_single_shader(
	void *opts,
	const void *shader_src,
	size_t shader_len,
	void *arg3,
	uint32_t stage,
	uint32_t arg5,
	uint32_t arg6,
	void *arg7,
	void *arg8)
{
	ensure_init();
	uint32_t seq = __sync_fetch_and_add(&g_compile_seq, 1);
	apply_overrides(opts);
	const void *srcs[1] = { shader_src };
	size_t lens[1] = { shader_len };
	uint32_t stages[1] = { stage };
	dump_options_and_shaders(seq, opts, 1, srcs, lens, stages, arg5, arg6);

	return g_real_compile_single(opts, shader_src, shader_len, arg3, stage, arg5, arg6, arg7, arg8);
}

/* ---------------------------------------------------------------------------
 * Vendor libhvgr.so DRM_MASTER guard (loaded RTLD_LOCAL|RTLD_DEEPBIND)
 *
 * Inside vkCreateInstance(), libhvgr.so unconditionally calls
 * Wsi::DrmInstance::Init() -> open("/dev/dri/card0", O_RDWR|O_CLOEXEC) and
 * keeps that primary KMS fd open for the lifetime of the VkInstance.
 * When a KMS compositor (e.g. KWin 6's GpuManager::scanForRenderDevices)
 * initializes Mesa Zink on /dev/dri/renderD128 BEFORE asking systemd-logind
 * for /dev/dri/card0, libhvgr.so's open("/dev/dri/card0") accidentally
 * acquires DRM_MASTER on the unowned primary node, causing logind TakeDevice
 * to fail with EBUSY ("Device or resource busy") and leaving the display
 * black.
 *
 * Because libmaleoon_cmpbe_shim_v200.so.15 is DT_NEEDED #1 in our private
 * libhvgr.so copy (ahead of libm_drm.so and libc.so.6), exporting versioned
 * open@@GLIBC_2.17 here cleanly blocks libhvgr.so from opening /dev/dri/card*
 * while keeping the host process's own libc/DRM open() completely untouched.
 * --------------------------------------------------------------------------- */

static inline bool shim_is_primary_drm_card(const char *path) {
	return path && strncmp(path, "/dev/dri/card", 13) == 0;
}

static int shim_openat_impl(int dirfd, const char *path, int flags, mode_t mode) {
	if (shim_is_primary_drm_card(path)) {
		if (g_log_enabled) {
			fprintf(stderr, "[cmpbe_shim] blocked vendor open(\"%s\") to protect DRM_MASTER\n", path);
		}
		errno = EACCES;
		return -1;
	}

	int fd = (int)syscall(__NR_openat, dirfd, path, flags, mode);
	if (fd < 0 && errno == ENOENT && path && strncmp(path, "/dev/hvgr", 9) == 0) {
		/* Flatpak --device=dri compatibility: /dev/hvgr0 mirrored at /dev/dri/hvgr0 */
		char alt[64];
		if (snprintf(alt, sizeof(alt), "/dev/dri/%s", path + 5) < (int)sizeof(alt)) {
			int saved = errno;
			fd = (int)syscall(__NR_openat, dirfd, alt, flags, mode);
			if (fd < 0)
				errno = saved;
		}
	}
	return fd;
}

__attribute__((visibility("default")))
int maleoon_shim_open(const char *path, int flags, ...) {
	mode_t mode = 0;
	if (flags & (O_CREAT | O_TMPFILE)) {
		va_list ap;
		va_start(ap, flags);
		mode = (mode_t)va_arg(ap, unsigned int);
		va_end(ap);
	}
	return shim_openat_impl(AT_FDCWD, path, flags, mode);
}

__attribute__((visibility("default")))
int maleoon_shim_open64(const char *path, int flags, ...) {
	mode_t mode = 0;
	if (flags & (O_CREAT | O_TMPFILE)) {
		va_list ap;
		va_start(ap, flags);
		mode = (mode_t)va_arg(ap, unsigned int);
		va_end(ap);
	}
	return shim_openat_impl(AT_FDCWD, path, flags, mode);
}

__attribute__((visibility("default")))
int maleoon_shim_openat(int dirfd, const char *path, int flags, ...) {
	mode_t mode = 0;
	if (flags & (O_CREAT | O_TMPFILE)) {
		va_list ap;
		va_start(ap, flags);
		mode = (mode_t)va_arg(ap, unsigned int);
		va_end(ap);
	}
	return shim_openat_impl(dirfd, path, flags, mode);
}

__attribute__((visibility("default")))
int maleoon_shim_openat64(int dirfd, const char *path, int flags, ...) {
	mode_t mode = 0;
	if (flags & (O_CREAT | O_TMPFILE)) {
		va_list ap;
		va_start(ap, flags);
		mode = (mode_t)va_arg(ap, unsigned int);
		va_end(ap);
	}
	return shim_openat_impl(dirfd, path, flags, mode);
}

__asm__(".symver maleoon_shim_open,open@@GLIBC_2.17");
__asm__(".symver maleoon_shim_open64,open64@@GLIBC_2.17");
__asm__(".symver maleoon_shim_openat,openat@@GLIBC_2.17");
__asm__(".symver maleoon_shim_openat64,openat64@@GLIBC_2.17");

/* Also prevent libhvgr.so Wsi::AllocDeviceHandle -> drmOpen() from opening /dev/dri/card0 */
__attribute__((visibility("default")))
int drmOpen(const char *name, const char *busid) {
	(void)name;
	(void)busid;
	errno = EACCES;
	return -1;
}

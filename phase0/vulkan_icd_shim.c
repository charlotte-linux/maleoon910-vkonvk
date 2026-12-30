#define _GNU_SOURCE
#include <dlfcn.h>
#include <libgen.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void *(*pfn_vkGetInstanceProcAddr)(void *, const char *);
typedef int (*pfn_vkNegotiate)(uint32_t *);

static void *g_hvgr = NULL;
static pfn_vkGetInstanceProcAddr g_gipa = NULL;
static pfn_vkGetInstanceProcAddr g_gpdpa = NULL;
static pfn_vkNegotiate g_neg = NULL;

static void ensure_loaded(void) {
	if (g_hvgr)
		return;
	char resolved[PATH_MAX];
	const char *path = getenv("MALEOON_PHASE0_HVGR_SO");
	if (!path || !path[0]) {
		Dl_info info;
		if (dladdr((void *)ensure_loaded, &info) && info.dli_fname) {
			char tmp[PATH_MAX];
			snprintf(tmp, sizeof(tmp), "%s", info.dli_fname);
			snprintf(resolved, sizeof(resolved), "%s/libhvgr.so", dirname(tmp));
			path = resolved;
		} else {
			path = "./libhvgr.so";
		}
	}
	g_hvgr = dlopen(path, RTLD_LOCAL | RTLD_DEEPBIND | RTLD_NOW);
	if (!g_hvgr) {
		fprintf(stderr, "[phase0_icd] dlopen(%s) failed: %s\n", path, dlerror());
		return;
	}
	g_gipa = (pfn_vkGetInstanceProcAddr)dlsym(g_hvgr, "vk_icdGetInstanceProcAddr");
	if (!g_gipa)
		g_gipa = (pfn_vkGetInstanceProcAddr)dlsym(g_hvgr, "vkGetInstanceProcAddr");
	g_gpdpa = (pfn_vkGetInstanceProcAddr)dlsym(g_hvgr, "vk_icdGetPhysicalDeviceProcAddr");
	g_neg = (pfn_vkNegotiate)dlsym(g_hvgr, "vk_icdNegotiateLoaderICDInterfaceVersion");
}

__attribute__((visibility("default")))
int vk_icdNegotiateLoaderICDInterfaceVersion(uint32_t *pSupportedVersion) {
	ensure_loaded();
	if (g_neg)
		return g_neg(pSupportedVersion);
	if (pSupportedVersion && *pSupportedVersion > 3)
		*pSupportedVersion = 3;
	return 0;
}

__attribute__((visibility("default")))
void *vk_icdGetInstanceProcAddr(void *instance, const char *pName) {
	ensure_loaded();
	return g_gipa ? g_gipa(instance, pName) : NULL;
}

__attribute__((visibility("default")))
void *vk_icdGetPhysicalDeviceProcAddr(void *instance, const char *pName) {
	ensure_loaded();
	return g_gpdpa ? g_gpdpa(instance, pName) : NULL;
}

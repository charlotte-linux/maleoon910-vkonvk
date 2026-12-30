#define _GNU_SOURCE
#include <dlfcn.h>
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* Minimal self-contained Vulkan 1.2 ABI definitions (no vulkan.h required) */
typedef uint32_t VkFlags;
typedef uint32_t VkBool32;
typedef uint64_t VkDeviceSize;
typedef int32_t VkResult;
typedef void *VkInstance;
typedef void *VkPhysicalDevice;
typedef void *VkDevice;
typedef void *VkQueue;
typedef void *VkCommandBuffer;
typedef uint64_t VkDeviceMemory;
typedef uint64_t VkBuffer;
typedef uint64_t VkImage;
typedef uint64_t VkImageView;
typedef uint64_t VkRenderPass;
typedef uint64_t VkFramebuffer;
typedef uint64_t VkShaderModule;
typedef uint64_t VkPipelineLayout;
typedef uint64_t VkPipeline;
typedef uint64_t VkPipelineCache;
typedef uint64_t VkCommandPool;
typedef uint64_t VkFence;
typedef uint64_t VkSemaphore;
typedef void *(*PFN_vkGetInstanceProcAddr)(VkInstance, const char *);
typedef void *(*PFN_vkGetDeviceProcAddr)(VkDevice, const char *);

#define VK_SUCCESS 0
#define VK_TRUE 1
#define VK_FALSE 0
#define VK_WHOLE_SIZE (~0ULL)

/* SPIR-V 1.0 builder */
typedef struct {
	uint32_t *w;
	size_t len, cap;
	uint32_t next_id;
} SpvBuf;

static void spv_init(SpvBuf *b) {
	b->cap = 4096;
	b->w = (uint32_t *)malloc(b->cap * sizeof(uint32_t));
	b->len = 0;
	b->next_id = 1;
	/* Reserve 5-word header */
	for (int i = 0; i < 5; i++) b->w[b->len++] = 0;
}

static void spv_free(SpvBuf *b) { free(b->w); b->w = NULL; b->len = b->cap = 0; }

static uint32_t spv_id(SpvBuf *b) { return b->next_id++; }

static void spv_push(SpvBuf *b, uint32_t val) {
	if (b->len >= b->cap) {
		b->cap *= 2;
		b->w = (uint32_t *)realloc(b->w, b->cap * sizeof(uint32_t));
	}
	b->w[b->len++] = val;
}

static void spv_op(SpvBuf *b, uint16_t op, uint16_t nwords) {
	spv_push(b, ((uint32_t)nwords << 16) | op);
}

static uint32_t f2u(float f) {
	uint32_t u;
	memcpy(&u, &f, 4);
	return u;
}

static void spv_finish(SpvBuf *b) {
	b->w[0] = 0x07230203u; /* Magic */
	b->w[1] = 0x00010000u; /* SPIR-V 1.0 */
	b->w[2] = 0x00000000u;
	b->w[3] = b->next_id;  /* Bound */
	b->w[4] = 0x00000000u;
}

/* Emit VS: fullscreen triangle from gl_VertexIndex (point_mode=0) or single center point (point_mode=1) */
static void build_vs(SpvBuf *b, int point_mode) {
	spv_init(b);
	uint32_t id_main = spv_id(b);
	uint32_t t_void = spv_id(b), t_fn = spv_id(b);
	uint32_t t_f32 = spv_id(b), t_v4f = spv_id(b);
	uint32_t t_i32 = spv_id(b), t_bool = spv_id(b);
	uint32_t t_pv = spv_id(b), t_ptr_out_pv = spv_id(b), t_ptr_out_v4 = spv_id(b);
	uint32_t t_ptr_in_i32 = spv_id(b);
	uint32_t v_out_pv = spv_id(b), v_vid = spv_id(b);
	uint32_t c_i0 = spv_id(b), c_i1 = spv_id(b), c_i2 = spv_id(b);
	uint32_t c_f0 = spv_id(b), c_f1 = spv_id(b), c_fm1 = spv_id(b), c_f3 = spv_id(b);
	uint32_t c_p0 = spv_id(b), c_p1 = spv_id(b), c_p2 = spv_id(b), c_pcenter = spv_id(b);

	spv_op(b, 17, 2); spv_push(b, 1); /* OpCapability Shader */
	spv_op(b, 14, 3); spv_push(b, 0); spv_push(b, 1); /* OpMemoryModel Logical GLSL450 */
	spv_op(b, 15, point_mode ? 6 : 7); /* OpEntryPoint Vertex */
	spv_push(b, 0); spv_push(b, id_main); spv_push(b, 0x6e69616du); spv_push(b, 0);
	spv_push(b, v_out_pv);
	if (!point_mode) spv_push(b, v_vid);

	/* Decorations */
	spv_op(b, 71, 3); spv_push(b, t_pv); spv_push(b, 2); /* Block */
	spv_op(b, 72, 5); spv_push(b, t_pv); spv_push(b, 0); spv_push(b, 11); spv_push(b, 0); /* BuiltIn Position */
	if (!point_mode) {
		spv_op(b, 71, 4); spv_push(b, v_vid); spv_push(b, 11); spv_push(b, 42); /* BuiltIn VertexIndex */
	}

	/* Types & constants */
	spv_op(b, 19, 2); spv_push(b, t_void);
	spv_op(b, 33, 3); spv_push(b, t_fn); spv_push(b, t_void);
	spv_op(b, 22, 3); spv_push(b, t_f32); spv_push(b, 32);
	spv_op(b, 23, 4); spv_push(b, t_v4f); spv_push(b, t_f32); spv_push(b, 4);
	spv_op(b, 21, 4); spv_push(b, t_i32); spv_push(b, 32); spv_push(b, 1);
	spv_op(b, 20, 2); spv_push(b, t_bool);
	spv_op(b, 30, 3); spv_push(b, t_pv); spv_push(b, t_v4f);
	spv_op(b, 32, 4); spv_push(b, t_ptr_out_pv); spv_push(b, 3); spv_push(b, t_pv);
	spv_op(b, 32, 4); spv_push(b, t_ptr_out_v4); spv_push(b, 3); spv_push(b, t_v4f);
	spv_op(b, 32, 4); spv_push(b, t_ptr_in_i32); spv_push(b, 1); spv_push(b, t_i32);

	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i0); spv_push(b, 0);
	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i1); spv_push(b, 1);
	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i2); spv_push(b, 2);
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_f0); spv_push(b, f2u(0.0f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_f1); spv_push(b, f2u(1.0f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_fm1); spv_push(b, f2u(-1.0f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_f3); spv_push(b, f2u(3.0f));

	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_p0); spv_push(b, c_fm1); spv_push(b, c_fm1); spv_push(b, c_f0); spv_push(b, c_f1);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_p1); spv_push(b, c_f3); spv_push(b, c_fm1); spv_push(b, c_f0); spv_push(b, c_f1);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_p2); spv_push(b, c_fm1); spv_push(b, c_f3); spv_push(b, c_f0); spv_push(b, c_f1);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_pcenter); spv_push(b, c_f0); spv_push(b, c_f0); spv_push(b, c_f0); spv_push(b, c_f1);

	spv_op(b, 59, 4); spv_push(b, t_ptr_out_pv); spv_push(b, v_out_pv); spv_push(b, 3);
	if (!point_mode) {
		spv_op(b, 59, 4); spv_push(b, t_ptr_in_i32); spv_push(b, v_vid); spv_push(b, 1);
	}

	/* Function main */
	spv_op(b, 54, 5); spv_push(b, t_void); spv_push(b, id_main); spv_push(b, 0); spv_push(b, t_fn);
	spv_op(b, 248, 2); spv_push(b, spv_id(b));

	uint32_t ptr_pos = spv_id(b);
	spv_op(b, 65, 5); spv_push(b, t_ptr_out_v4); spv_push(b, ptr_pos); spv_push(b, v_out_pv); spv_push(b, c_i0);

	if (point_mode) {
		spv_op(b, 62, 3); spv_push(b, ptr_pos); spv_push(b, c_pcenter);
	} else {
		uint32_t vid = spv_id(b), eq1 = spv_id(b), eq2 = spv_id(b);
		uint32_t sel1 = spv_id(b), sel2 = spv_id(b);
		spv_op(b, 61, 4); spv_push(b, t_i32); spv_push(b, vid); spv_push(b, v_vid);
		spv_op(b, 170, 5); spv_push(b, t_bool); spv_push(b, eq1); spv_push(b, vid); spv_push(b, c_i1);
		spv_op(b, 170, 5); spv_push(b, t_bool); spv_push(b, eq2); spv_push(b, vid); spv_push(b, c_i2);
		spv_op(b, 169, 6); spv_push(b, t_v4f); spv_push(b, sel1); spv_push(b, eq1); spv_push(b, c_p1); spv_push(b, c_p0);
		spv_op(b, 169, 6); spv_push(b, t_v4f); spv_push(b, sel2); spv_push(b, eq2); spv_push(b, c_p2); spv_push(b, sel1);
		spv_op(b, 62, 3); spv_push(b, ptr_pos); spv_push(b, sel2);
	}

	spv_op(b, 253, 1); /* OpReturn */
	spv_op(b, 56, 1);  /* OpFunctionEnd */
	spv_finish(b);
}

/* Emit GS:
 * point_to_quad=0: Triangles -> TriangleStrip (3 verts), passthrough gl_in[0..2].gl_Position, outColor=(0.75,0.25,0.5,1.0)
 * point_to_quad=1: InputPoints -> TriangleStrip (4 verts), expand gl_in[0].gl_Position into quad, outColor=(0.25,0.75,0.5,1.0)
 */
static void build_gs(SpvBuf *b, int point_to_quad) {
	spv_init(b);
	uint32_t id_main = spv_id(b);
	uint32_t t_void = spv_id(b), t_fn = spv_id(b);
	uint32_t t_f32 = spv_id(b), t_v4f = spv_id(b), t_i32 = spv_id(b), t_u32 = spv_id(b);
	uint32_t c_arrlen = spv_id(b);
	uint32_t t_pv = spv_id(b), t_arr_pv = spv_id(b);
	uint32_t t_ptr_in_arr = spv_id(b), t_ptr_in_v4 = spv_id(b);
	uint32_t t_ptr_out_pv = spv_id(b), t_ptr_out_v4 = spv_id(b);
	uint32_t v_in = spv_id(b), v_out = spv_id(b), v_col = spv_id(b);
	uint32_t c_i0 = spv_id(b), c_i1 = spv_id(b), c_i2 = spv_id(b);
	uint32_t c_r = spv_id(b), c_g = spv_id(b), c_bl = spv_id(b), c_a = spv_id(b), c_col = spv_id(b);
	uint32_t c_f0 = spv_id(b), c_f08 = spv_id(b), c_fm08 = spv_id(b);
	uint32_t c_o0 = spv_id(b), c_o1 = spv_id(b), c_o2 = spv_id(b), c_o3 = spv_id(b);

	spv_op(b, 17, 2); spv_push(b, 2); /* OpCapability Geometry (implies Shader) */
	spv_op(b, 14, 3); spv_push(b, 0); spv_push(b, 1); /* OpMemoryModel Logical GLSL450 */
	spv_op(b, 15, 8); /* OpEntryPoint Geometry */
	spv_push(b, 3); spv_push(b, id_main); spv_push(b, 0x6e69616du); spv_push(b, 0);
	spv_push(b, v_in); spv_push(b, v_out); spv_push(b, v_col);

	/* Execution modes */
	spv_op(b, 16, 3); spv_push(b, id_main); spv_push(b, point_to_quad ? 19 : 21); /* InputPoints / Triangles */
	spv_op(b, 16, 4); spv_push(b, id_main); spv_push(b, 0); spv_push(b, 1);      /* Invocations 1 */
	spv_op(b, 16, 3); spv_push(b, id_main); spv_push(b, 29);                     /* OutputTriangleStrip */
	spv_op(b, 16, 4); spv_push(b, id_main); spv_push(b, 26); spv_push(b, point_to_quad ? 4 : 3); /* OutputVertices */

	/* Decorations */
	spv_op(b, 71, 3); spv_push(b, t_pv); spv_push(b, 2); /* Block */
	spv_op(b, 72, 5); spv_push(b, t_pv); spv_push(b, 0); spv_push(b, 11); spv_push(b, 0); /* BuiltIn Position */
	spv_op(b, 71, 4); spv_push(b, v_col); spv_push(b, 30); spv_push(b, 0); /* Location 0 */

	/* Types & constants */
	spv_op(b, 19, 2); spv_push(b, t_void);
	spv_op(b, 33, 3); spv_push(b, t_fn); spv_push(b, t_void);
	spv_op(b, 22, 3); spv_push(b, t_f32); spv_push(b, 32);
	spv_op(b, 23, 4); spv_push(b, t_v4f); spv_push(b, t_f32); spv_push(b, 4);
	spv_op(b, 21, 4); spv_push(b, t_i32); spv_push(b, 32); spv_push(b, 1);
	spv_op(b, 21, 4); spv_push(b, t_u32); spv_push(b, 32); spv_push(b, 0);
	spv_op(b, 43, 4); spv_push(b, t_u32); spv_push(b, c_arrlen); spv_push(b, point_to_quad ? 1 : 3);
	spv_op(b, 30, 3); spv_push(b, t_pv); spv_push(b, t_v4f);
	spv_op(b, 28, 4); spv_push(b, t_arr_pv); spv_push(b, t_pv); spv_push(b, c_arrlen);
	spv_op(b, 32, 4); spv_push(b, t_ptr_in_arr); spv_push(b, 1); spv_push(b, t_arr_pv);
	spv_op(b, 32, 4); spv_push(b, t_ptr_in_v4); spv_push(b, 1); spv_push(b, t_v4f);
	spv_op(b, 32, 4); spv_push(b, t_ptr_out_pv); spv_push(b, 3); spv_push(b, t_pv);
	spv_op(b, 32, 4); spv_push(b, t_ptr_out_v4); spv_push(b, 3); spv_push(b, t_v4f);

	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i0); spv_push(b, 0);
	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i1); spv_push(b, 1);
	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i2); spv_push(b, 2);

	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_r); spv_push(b, f2u(point_to_quad ? 0.25f : 0.75f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_g); spv_push(b, f2u(point_to_quad ? 0.75f : 0.25f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_bl); spv_push(b, f2u(0.50f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_a); spv_push(b, f2u(1.0f));
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_col); spv_push(b, c_r); spv_push(b, c_g); spv_push(b, c_bl); spv_push(b, c_a);

	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_f0); spv_push(b, f2u(0.0f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_f08); spv_push(b, f2u(0.8f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_fm08); spv_push(b, f2u(-0.8f));
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_o0); spv_push(b, c_fm08); spv_push(b, c_fm08); spv_push(b, c_f0); spv_push(b, c_f0);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_o1); spv_push(b, c_f08); spv_push(b, c_fm08); spv_push(b, c_f0); spv_push(b, c_f0);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_o2); spv_push(b, c_fm08); spv_push(b, c_f08); spv_push(b, c_f0); spv_push(b, c_f0);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_o3); spv_push(b, c_f08); spv_push(b, c_f08); spv_push(b, c_f0); spv_push(b, c_f0);

	spv_op(b, 59, 4); spv_push(b, t_ptr_in_arr); spv_push(b, v_in); spv_push(b, 1);
	spv_op(b, 59, 4); spv_push(b, t_ptr_out_pv); spv_push(b, v_out); spv_push(b, 3);
	spv_op(b, 59, 4); spv_push(b, t_ptr_out_v4); spv_push(b, v_col); spv_push(b, 3);

	/* Function main */
	spv_op(b, 54, 5); spv_push(b, t_void); spv_push(b, id_main); spv_push(b, 0); spv_push(b, t_fn);
	spv_op(b, 248, 2); spv_push(b, spv_id(b));

	uint32_t ptr_out_pos = spv_id(b);
	spv_op(b, 65, 5); spv_push(b, t_ptr_out_v4); spv_push(b, ptr_out_pos); spv_push(b, v_out); spv_push(b, c_i0);

	if (!point_to_quad) {
		uint32_t idxs[3] = { c_i0, c_i1, c_i2 };
		for (int k = 0; k < 3; k++) {
			uint32_t pin = spv_id(b), val = spv_id(b);
			spv_op(b, 65, 6); spv_push(b, t_ptr_in_v4); spv_push(b, pin); spv_push(b, v_in); spv_push(b, idxs[k]); spv_push(b, c_i0);
			spv_op(b, 61, 4); spv_push(b, t_v4f); spv_push(b, val); spv_push(b, pin);
			spv_op(b, 62, 3); spv_push(b, ptr_out_pos); spv_push(b, val);
			spv_op(b, 62, 3); spv_push(b, v_col); spv_push(b, c_col);
			spv_op(b, 218, 1); /* OpEmitVertex */
		}
	} else {
		uint32_t pin = spv_id(b), base = spv_id(b);
		spv_op(b, 65, 6); spv_push(b, t_ptr_in_v4); spv_push(b, pin); spv_push(b, v_in); spv_push(b, c_i0); spv_push(b, c_i0);
		spv_op(b, 61, 4); spv_push(b, t_v4f); spv_push(b, base); spv_push(b, pin);
		uint32_t offs[4] = { c_o0, c_o1, c_o2, c_o3 };
		for (int k = 0; k < 4; k++) {
			uint32_t pos = spv_id(b);
			spv_op(b, 129, 5); spv_push(b, t_v4f); spv_push(b, pos); spv_push(b, base); spv_push(b, offs[k]);
			spv_op(b, 62, 3); spv_push(b, ptr_out_pos); spv_push(b, pos);
			spv_op(b, 62, 3); spv_push(b, v_col); spv_push(b, c_col);
			spv_op(b, 218, 1); /* OpEmitVertex */
		}
	}
	spv_op(b, 219, 1); /* OpEndPrimitive */
	spv_op(b, 253, 1); /* OpReturn */
	spv_op(b, 56, 1);  /* OpFunctionEnd */
	spv_finish(b);
}

/* Emit FS:
 * mode=0: reads Location 0 vec4 varying -> Location 0 vec4 output (used with GS)
 * mode=1: reads gl_FragCoord, runs `alu_iters` straight-line live vec4 ALU steps (scales SPIR-V size to 2k..80k+ words)
 * mode=2: reads gl_FragCoord, runs `cfg_blocks` sequential diamond if/else CFG blocks with OpPhi
 */
static void build_fs(SpvBuf *b, int mode, int count) {
	spv_init(b);
	uint32_t id_main = spv_id(b);
	uint32_t t_void = spv_id(b), t_fn = spv_id(b);
	uint32_t t_f32 = spv_id(b), t_v4f = spv_id(b), t_bool = spv_id(b);
	uint32_t t_ptr_in_v4 = spv_id(b), t_ptr_out_v4 = spv_id(b);
	uint32_t v_in = spv_id(b), v_out = spv_id(b);

	spv_op(b, 17, 2); spv_push(b, 1); /* OpCapability Shader */
	spv_op(b, 14, 3); spv_push(b, 0); spv_push(b, 1); /* Logical GLSL450 */
	spv_op(b, 15, 7); /* OpEntryPoint Fragment */
	spv_push(b, 4); spv_push(b, id_main); spv_push(b, 0x6e69616du); spv_push(b, 0);
	spv_push(b, v_in); spv_push(b, v_out);
	spv_op(b, 16, 3); spv_push(b, id_main); spv_push(b, 7); /* OriginUpperLeft */

	if (mode == 0) {
		spv_op(b, 71, 4); spv_push(b, v_in); spv_push(b, 30); spv_push(b, 0); /* Location 0 */
	} else {
		spv_op(b, 71, 4); spv_push(b, v_in); spv_push(b, 11); spv_push(b, 15); /* BuiltIn FragCoord */
	}
	spv_op(b, 71, 4); spv_push(b, v_out); spv_push(b, 30); spv_push(b, 0); /* Location 0 */

	spv_op(b, 19, 2); spv_push(b, t_void);
	spv_op(b, 33, 3); spv_push(b, t_fn); spv_push(b, t_void);
	spv_op(b, 22, 3); spv_push(b, t_f32); spv_push(b, 32);
	spv_op(b, 23, 4); spv_push(b, t_v4f); spv_push(b, t_f32); spv_push(b, 4);
	spv_op(b, 20, 2); spv_push(b, t_bool);
	spv_op(b, 32, 4); spv_push(b, t_ptr_in_v4); spv_push(b, 1); spv_push(b, t_v4f);
	spv_op(b, 32, 4); spv_push(b, t_ptr_out_v4); spv_push(b, 3); spv_push(b, t_v4f);

	uint32_t c_inv64 = spv_id(b), c_099 = spv_id(b), c_001 = spv_id(b), c_half = spv_id(b);
	uint32_t c_1 = spv_id(b), c_025 = spv_id(b), c_075 = spv_id(b), c_eps = spv_id(b);
	uint32_t c_vscale = spv_id(b), c_v099 = spv_id(b), c_v001 = spv_id(b), c_vbase = spv_id(b), c_veps = spv_id(b);
	uint32_t c_thresh[8];

	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_inv64); spv_push(b, f2u(1.0f / 64.0f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_099); spv_push(b, f2u(0.995f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_001); spv_push(b, f2u(0.005f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_half); spv_push(b, f2u(0.5f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_1); spv_push(b, f2u(1.0f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_025); spv_push(b, f2u(0.25f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_075); spv_push(b, f2u(0.75f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_eps); spv_push(b, f2u(0.0005f));

	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_vscale); spv_push(b, c_inv64); spv_push(b, c_inv64); spv_push(b, c_1); spv_push(b, c_1);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_v099); spv_push(b, c_099); spv_push(b, c_099); spv_push(b, c_099); spv_push(b, c_099);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_v001); spv_push(b, c_001); spv_push(b, c_001); spv_push(b, c_001); spv_push(b, c_001);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_vbase); spv_push(b, c_025); spv_push(b, c_075); spv_push(b, c_half); spv_push(b, c_1);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_veps); spv_push(b, c_eps); spv_push(b, c_eps); spv_push(b, c_eps); spv_push(b, c_eps);

	for (int k = 0; k < 8; k++) {
		c_thresh[k] = spv_id(b);
		spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_thresh[k]); spv_push(b, f2u(0.1f + 0.1f * k));
	}

	spv_op(b, 59, 4); spv_push(b, t_ptr_in_v4); spv_push(b, v_in); spv_push(b, 1);
	spv_op(b, 59, 4); spv_push(b, t_ptr_out_v4); spv_push(b, v_out); spv_push(b, 3);

	/* Function main */
	spv_op(b, 54, 5); spv_push(b, t_void); spv_push(b, id_main); spv_push(b, 0); spv_push(b, t_fn);
	uint32_t lbl_entry = spv_id(b);
	spv_op(b, 248, 2); spv_push(b, lbl_entry);

	uint32_t in_val = spv_id(b);
	spv_op(b, 61, 4); spv_push(b, t_v4f); spv_push(b, in_val); spv_push(b, v_in);

	if (mode == 0) {
		spv_op(b, 62, 3); spv_push(b, v_out); spv_push(b, in_val);
	} else if (mode == 1) {
		/* Normalize FragCoord into [0,1] then run `count` live ALU steps (each step = ~24 words) */
		uint32_t cur = spv_id(b), aux = c_vbase;
		spv_op(b, 133, 5); spv_push(b, t_v4f); spv_push(b, cur); spv_push(b, in_val); spv_push(b, c_vscale);
		for (int i = 0; i < count; i++) {
			uint32_t shuf = spv_id(b), m1 = spv_id(b), m2 = spv_id(b), nxt = spv_id(b);
			spv_op(b, 79, 9); spv_push(b, t_v4f); spv_push(b, shuf); spv_push(b, aux); spv_push(b, aux);
			spv_push(b, (i + 1) & 3); spv_push(b, (i + 2) & 3); spv_push(b, (i + 3) & 3); spv_push(b, i & 3);
			spv_op(b, 133, 5); spv_push(b, t_v4f); spv_push(b, m1); spv_push(b, cur); spv_push(b, c_v099);
			spv_op(b, 133, 5); spv_push(b, t_v4f); spv_push(b, m2); spv_push(b, shuf); spv_push(b, c_v001);
			spv_op(b, 129, 5); spv_push(b, t_v4f); spv_push(b, nxt); spv_push(b, m1); spv_push(b, m2);
			aux = cur;
			cur = nxt;
		}
		/* Force alpha = 1.0 */
		uint32_t r = spv_id(b), g = spv_id(b), bl = spv_id(b), outv = spv_id(b);
		spv_op(b, 81, 5); spv_push(b, t_f32); spv_push(b, r); spv_push(b, cur); spv_push(b, 0);
		spv_op(b, 81, 5); spv_push(b, t_f32); spv_push(b, g); spv_push(b, cur); spv_push(b, 1);
		spv_op(b, 81, 5); spv_push(b, t_f32); spv_push(b, bl); spv_push(b, cur); spv_push(b, 2);
		spv_op(b, 80, 7); spv_push(b, t_v4f); spv_push(b, outv); spv_push(b, r); spv_push(b, g); spv_push(b, bl); spv_push(b, c_1);
		spv_op(b, 62, 3); spv_push(b, v_out); spv_push(b, outv);
	} else {
		/* Sequential diamond CFG blocks with live OpPhi */
		uint32_t norm = spv_id(b), fx = spv_id(b);
		spv_op(b, 133, 5); spv_push(b, t_v4f); spv_push(b, norm); spv_push(b, in_val); spv_push(b, c_vscale);
		spv_op(b, 81, 5); spv_push(b, t_f32); spv_push(b, fx); spv_push(b, norm); spv_push(b, 0);
		uint32_t cur = c_vbase;
		for (int i = 0; i < count; i++) {
			uint32_t cond = spv_id(b);
			uint32_t l_then = spv_id(b), l_else = spv_id(b), l_merge = spv_id(b);
			uint32_t v_then = spv_id(b), v_else = spv_id(b), v_phi = spv_id(b);
			spv_op(b, 186, 5); spv_push(b, t_bool); spv_push(b, cond); spv_push(b, fx); spv_push(b, c_thresh[i & 7]);
			spv_op(b, 247, 3); spv_push(b, l_merge); spv_push(b, 0); /* OpSelectionMerge */
			spv_op(b, 250, 4); spv_push(b, cond); spv_push(b, l_then); spv_push(b, l_else);

			spv_op(b, 248, 2); spv_push(b, l_then);
			spv_op(b, 129, 5); spv_push(b, t_v4f); spv_push(b, v_then); spv_push(b, cur); spv_push(b, c_veps);
			spv_op(b, 249, 2); spv_push(b, l_merge);

			spv_op(b, 248, 2); spv_push(b, l_else);
			spv_op(b, 131, 5); spv_push(b, t_v4f); spv_push(b, v_else); spv_push(b, cur); spv_push(b, c_veps);
			spv_op(b, 249, 2); spv_push(b, l_merge);

			spv_op(b, 248, 2); spv_push(b, l_merge);
			spv_op(b, 245, 7); spv_push(b, t_v4f); spv_push(b, v_phi);
			spv_push(b, v_then); spv_push(b, l_then); spv_push(b, v_else); spv_push(b, l_else);
			cur = v_phi;
		}
		uint32_t r = spv_id(b), g = spv_id(b), bl = spv_id(b), outv = spv_id(b);
		spv_op(b, 81, 5); spv_push(b, t_f32); spv_push(b, r); spv_push(b, cur); spv_push(b, 0);
		spv_op(b, 81, 5); spv_push(b, t_f32); spv_push(b, g); spv_push(b, cur); spv_push(b, 1);
		spv_op(b, 81, 5); spv_push(b, t_f32); spv_push(b, bl); spv_push(b, cur); spv_push(b, 2);
		spv_op(b, 80, 7); spv_push(b, t_v4f); spv_push(b, outv); spv_push(b, r); spv_push(b, g); spv_push(b, bl); spv_push(b, c_1);
		spv_op(b, 62, 3); spv_push(b, v_out); spv_push(b, outv);
	}

	spv_op(b, 253, 1);
	spv_op(b, 56, 1);
	spv_finish(b);
}

/* Vulkan minimal structs matching 64-bit Vulkan 1.2 C ABI */
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; size_t codeSize; const uint32_t *pCode; } MyShaderModuleCI;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; uint32_t stage; VkShaderModule module; const char *pName; const void *pSpec; } MyStageCI;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; uint32_t bindCnt; const void *pBinds; uint32_t attrCnt; const void *pAttrs; } MyVertexInputCI;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; uint32_t topology; VkBool32 restart; } MyInputAsmCI;
typedef struct { float x, y, w, h, minD, maxD; } MyViewport;
typedef struct { int32_t x, y; uint32_t w, h; } MyRect2D;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; uint32_t vpCnt; const MyViewport *pVp; uint32_t scCnt; const MyRect2D *pSc; } MyViewportCI;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; VkBool32 depthClamp, rastDiscard; uint32_t polyMode, cullMode, frontFace; VkBool32 depthBias; float c, cl, sl, lineW; } MyRastCI;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; uint32_t samples; VkBool32 sShad; float minS; const uint32_t *pMask; VkBool32 a2c, a2o; } MyMsaaCI;
typedef struct { VkBool32 blendEn; uint32_t sc, dc, cop, sa, da, aop, wmask; } MyBlendAtt;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; VkBool32 logicEn; uint32_t logicOp, attCnt; const MyBlendAtt *pAtt; float bc[4]; } MyBlendCI;
typedef struct {
	uint32_t sType; const void *pNext; uint32_t flags;
	uint32_t stageCount; const MyStageCI *pStages;
	const MyVertexInputCI *pVI; const MyInputAsmCI *pIA;
	const void *pTess; const MyViewportCI *pVP;
	const MyRastCI *pRast; const MyMsaaCI *pMSAA;
	const void *pDS; const MyBlendCI *pCB; const void *pDyn;
	VkPipelineLayout layout; VkRenderPass rp; uint32_t subpass;
	VkPipeline basePipe; int32_t baseIdx;
} MyGraphicsPipeCI;

typedef struct { uint32_t propertyFlags; uint32_t heapIndex; } MyMemType;
typedef struct { VkDeviceSize size; uint32_t flags; } MyMemHeap;
typedef struct { uint32_t memTypeCount; MyMemType memTypes[32]; uint32_t memHeapCount; MyMemHeap memHeaps[16]; } MyMemProps;
typedef struct { VkDeviceSize size, alignment; uint32_t memoryTypeBits; } MyMemReq;

typedef struct {
	const char *name;
	int use_gs;
	int gs_point_to_quad;
	int fs_mode;
	int fs_count;
} CaseDef;

static int find_mem(const MyMemProps *mp, uint32_t bits, uint32_t req_flags) {
	for (uint32_t i = 0; i < mp->memTypeCount; i++) {
		if ((bits & (1u << i)) && ((mp->memTypes[i].propertyFlags & req_flags) == req_flags))
			return (int)i;
	}
	return -1;
}

static int run_single_case(const CaseDef *tc) {
	alarm(30); /* Guard against compiler hang */

	void *vk = dlopen("libvulkan.so.1", RTLD_NOW);
	if (!vk) { fprintf(stderr, "dlopen libvulkan failed\n"); return 10; }
	PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(vk, "vkGetInstanceProcAddr");

	struct { uint32_t sType; const void *pNext; const char *a; uint32_t av; const char *e; uint32_t ev; uint32_t api; }
		app = { 0, NULL, "gs_large", 1, "p0", 1, (1u << 22) | (2u << 12) };
	struct { uint32_t sType; const void *pNext; uint32_t flags; const void *pApp; uint32_t lc; const void *l; uint32_t ec; const void *e; }
		ici = { 1, NULL, 0, &app, 0, NULL, 0, NULL };
	VkResult (*pCreateInst)(const void *, const void *, VkInstance *) = gipa(NULL, "vkCreateInstance");
	VkInstance inst = NULL;
	VkResult r = pCreateInst(&ici, NULL, &inst);
	if (r != VK_SUCCESS) { printf("  %-22s FAIL vkCreateInstance=%d\n", tc->name, r); return 1; }

	VkResult (*pEnumPdev)(VkInstance, uint32_t *, VkPhysicalDevice *) = gipa(inst, "vkEnumeratePhysicalDevices");
	void (*pGetFeats)(VkPhysicalDevice, uint32_t *) = gipa(inst, "vkGetPhysicalDeviceFeatures");
	void (*pGetMemProps)(VkPhysicalDevice, MyMemProps *) = gipa(inst, "vkGetPhysicalDeviceMemoryProperties");
	VkResult (*pCreateDev)(VkPhysicalDevice, const void *, const void *, VkDevice *) = gipa(inst, "vkCreateDevice");
	PFN_vkGetDeviceProcAddr gdpa = gipa(inst, "vkGetDeviceProcAddr");

	uint32_t np = 4; VkPhysicalDevice pdevs[4];
	pEnumPdev(inst, &np, pdevs);
	if (np == 0) { printf("  %-22s FAIL no physical devices\n", tc->name); return 1; }
	VkPhysicalDevice pdev = pdevs[0];

	uint32_t avail_feats[55] = {0};
	pGetFeats(pdev, avail_feats);
	/* geometryShader is index 9 in VkPhysicalDeviceFeatures */
	if (tc->use_gs && !avail_feats[9]) {
		printf("  %-22s SKIP geometryShader feature not supported\n", tc->name);
		return 0;
	}
	uint32_t en_feats[55] = {0};
	if (tc->use_gs) en_feats[9] = VK_TRUE;

	MyMemProps mp;
	pGetMemProps(pdev, &mp);

	float prio = 1.0f;
	struct { uint32_t sType; const void *pNext; uint32_t flags, qfi, qcnt; const float *pP; } qci = { 2, NULL, 0, 0, 1, &prio };
	struct { uint32_t sType; const void *pNext; uint32_t flags, qc; const void *q; uint32_t lc; const void *l; uint32_t ec; const void *e; const void *f; }
		dci = { 3, NULL, 0, 1, &qci, 0, NULL, 0, NULL, tc->use_gs ? en_feats : NULL };
	VkDevice dev = NULL;
	r = pCreateDev(pdev, &dci, NULL, &dev);
	if (r != VK_SUCCESS) { printf("  %-22s FAIL vkCreateDevice=%d\n", tc->name, r); return 1; }

	void (*pGetQueue)(VkDevice, uint32_t, uint32_t, VkQueue *) = gdpa(dev, "vkGetDeviceQueue");
	VkResult (*pCreateImage)(VkDevice, const void *, const void *, VkImage *) = gdpa(dev, "vkCreateImage");
	void (*pGetImgMemReq)(VkDevice, VkImage, MyMemReq *) = gdpa(dev, "vkGetImageMemoryRequirements");
	VkResult (*pBindImgMem)(VkDevice, VkImage, VkDeviceMemory, VkDeviceSize) = gdpa(dev, "vkBindImageMemory");
	VkResult (*pCreateImgView)(VkDevice, const void *, const void *, VkImageView *) = gdpa(dev, "vkCreateImageView");
	VkResult (*pCreateBuffer)(VkDevice, const void *, const void *, VkBuffer *) = gdpa(dev, "vkCreateBuffer");
	void (*pGetBufMemReq)(VkDevice, VkBuffer, MyMemReq *) = gdpa(dev, "vkGetBufferMemoryRequirements");
	VkResult (*pBindBufMem)(VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize) = gdpa(dev, "vkBindBufferMemory");
	VkResult (*pAllocMem)(VkDevice, const void *, const void *, VkDeviceMemory *) = gdpa(dev, "vkAllocateMemory");
	VkResult (*pMapMem)(VkDevice, VkDeviceMemory, VkDeviceSize, VkDeviceSize, uint32_t, void **) = gdpa(dev, "vkMapMemory");
	VkResult (*pCreateRP)(VkDevice, const void *, const void *, VkRenderPass *) = gdpa(dev, "vkCreateRenderPass");
	VkResult (*pCreateFB)(VkDevice, const void *, const void *, VkFramebuffer *) = gdpa(dev, "vkCreateFramebuffer");
	VkResult (*pCreateSM)(VkDevice, const void *, const void *, VkShaderModule *) = gdpa(dev, "vkCreateShaderModule");
	VkResult (*pCreatePL)(VkDevice, const void *, const void *, VkPipelineLayout *) = gdpa(dev, "vkCreatePipelineLayout");
	VkResult (*pCreateGP)(VkDevice, VkPipelineCache, uint32_t, const void *, const void *, VkPipeline *) = gdpa(dev, "vkCreateGraphicsPipelines");
	VkResult (*pCreateCP)(VkDevice, const void *, const void *, VkCommandPool *) = gdpa(dev, "vkCreateCommandPool");
	VkResult (*pAllocCB)(VkDevice, const void *, VkCommandBuffer *) = gdpa(dev, "vkAllocateCommandBuffers");
	VkResult (*pBeginCB)(VkCommandBuffer, const void *) = gdpa(dev, "vkBeginCommandBuffer");
	VkResult (*pEndCB)(VkCommandBuffer) = gdpa(dev, "vkEndCommandBuffer");
	void (*pCmdBeginRP)(VkCommandBuffer, const void *, uint32_t) = gdpa(dev, "vkCmdBeginRenderPass");
	void (*pCmdEndRP)(VkCommandBuffer) = gdpa(dev, "vkCmdEndRenderPass");
	void (*pCmdBindPipe)(VkCommandBuffer, uint32_t, VkPipeline) = gdpa(dev, "vkCmdBindPipeline");
	void (*pCmdDraw)(VkCommandBuffer, uint32_t, uint32_t, uint32_t, uint32_t) = gdpa(dev, "vkCmdDraw");
	void (*pCmdCopyI2B)(VkCommandBuffer, VkImage, uint32_t, VkBuffer, uint32_t, const void *) = gdpa(dev, "vkCmdCopyImageToBuffer");
	void (*pCmdBarrier)(VkCommandBuffer, uint32_t, uint32_t, uint32_t, uint32_t, const void *, uint32_t, const void *, uint32_t, const void *) = gdpa(dev, "vkCmdPipelineBarrier");
	VkResult (*pSubmit)(VkQueue, uint32_t, const void *, VkFence) = gdpa(dev, "vkQueueSubmit");
	VkResult (*pWaitIdle)(VkQueue) = gdpa(dev, "vkQueueWaitIdle");

	VkQueue q = NULL; pGetQueue(dev, 0, 0, &q);

	/* 64x64 RGBA8_UNORM render target image (format=37) */
	struct {
		uint32_t sType; const void *pNext; uint32_t flags, type, fmt;
		uint32_t w, h, d, mips, layers, samples, tiling, usage, sharing, qfc;
		const uint32_t *qf; uint32_t initLayout;
	} img_ci = { 14, NULL, 0, 1, 37, 64, 64, 1, 1, 1, 1, 0, 0x11, 0, 0, NULL, 0 }; /* COLOR_ATTACHMENT | TRANSFER_SRC */
	VkImage img = 0; pCreateImage(dev, &img_ci, NULL, &img);
	MyMemReq imr; pGetImgMemReq(dev, img, &imr);
	int imt = find_mem(&mp, imr.memoryTypeBits, 1); /* DEVICE_LOCAL */
	if (imt < 0) imt = find_mem(&mp, imr.memoryTypeBits, 0);
	struct { uint32_t sType; const void *pNext; VkDeviceSize size; uint32_t mt; } mai = { 5, NULL, imr.size, (uint32_t)imt };
	VkDeviceMemory imem = 0; pAllocMem(dev, &mai, NULL, &imem);
	pBindImgMem(dev, img, imem, 0);

	struct { uint32_t sType; const void *pNext; uint32_t flags; VkImage img; uint32_t vt, fmt, c0, c1, c2, c3, asp, bm, lc, bl, lyr; }
		iv_ci = { 15, NULL, 0, img, 1, 37, 0, 0, 0, 0, 1, 0, 1, 0, 1 };
	VkImageView iv = 0; pCreateImgView(dev, &iv_ci, NULL, &iv);

	/* Readback staging buffer */
	struct { uint32_t sType; const void *pNext; uint32_t flags; VkDeviceSize size; uint32_t usage, sharing, qfc; const uint32_t *qf; }
		buf_ci = { 12, NULL, 0, 64 * 64 * 4, 0x2, 0, 0, NULL }; /* TRANSFER_DST */
	VkBuffer buf = 0; pCreateBuffer(dev, &buf_ci, NULL, &buf);
	MyMemReq bmr; pGetBufMemReq(dev, buf, &bmr);
	int bmt = find_mem(&mp, bmr.memoryTypeBits, 6); /* HOST_VISIBLE | HOST_COHERENT */
	if (bmt < 0) bmt = find_mem(&mp, bmr.memoryTypeBits, 2);
	mai.size = bmr.size; mai.mt = (uint32_t)bmt;
	VkDeviceMemory bmem = 0; pAllocMem(dev, &mai, NULL, &bmem);
	pBindBufMem(dev, buf, bmem, 0);

	/* Render pass */
	struct { uint32_t flags, fmt, samples, loadOp, storeOp, sLoad, sStore, initL, finalL; }
		att = { 0, 37, 1, 1, 0, 2, 1, 0, 6 }; /* CLEAR, STORE, UNDEFINED -> TRANSFER_SRC_OPTIMAL(6) */
	struct { uint32_t att, layout; } ref = { 0, 2 }; /* COLOR_ATTACHMENT_OPTIMAL */
	struct { uint32_t flags, bindPt, ic; const void *i; uint32_t cc; const void *c; const void *r; const void *d; uint32_t pc; const void *p; }
		sub = { 0, 0, 0, NULL, 1, &ref, NULL, NULL, 0, NULL };
	struct { uint32_t sType; const void *pNext; uint32_t flags, ac; const void *a; uint32_t sc; const void *s; uint32_t dc; const void *d; }
		rp_ci = { 38, NULL, 0, 1, &att, 1, &sub, 0, NULL };
	VkRenderPass rp = 0; pCreateRP(dev, &rp_ci, NULL, &rp);

	struct { uint32_t sType; const void *pNext; uint32_t flags; VkRenderPass rp; uint32_t ac; const VkImageView *a; uint32_t w, h, l; }
		fb_ci = { 37, NULL, 0, rp, 1, &iv, 64, 64, 1 };
	VkFramebuffer fb = 0; pCreateFB(dev, &fb_ci, NULL, &fb);

	/* Build SPIR-V shaders */
	SpvBuf vs_spv, gs_spv, fs_spv;
	build_vs(&vs_spv, tc->use_gs && tc->gs_point_to_quad);
	build_fs(&fs_spv, tc->fs_mode, tc->fs_count);
	if (tc->use_gs) build_gs(&gs_spv, tc->gs_point_to_quad);

	VkShaderModule sm_vs = 0, sm_gs = 0, sm_fs = 0;
	MyShaderModuleCI smci = { 16, NULL, 0, vs_spv.len * 4, vs_spv.w };
	r = pCreateSM(dev, &smci, NULL, &sm_vs);
	if (r != VK_SUCCESS) { printf("  %-22s FAIL createSM(VS)=%d\n", tc->name, r); return 2; }
	smci.codeSize = fs_spv.len * 4; smci.pCode = fs_spv.w;
	r = pCreateSM(dev, &smci, NULL, &sm_fs);
	if (r != VK_SUCCESS) { printf("  %-22s FAIL createSM(FS)=%d\n", tc->name, r); return 2; }
	if (tc->use_gs) {
		smci.codeSize = gs_spv.len * 4; smci.pCode = gs_spv.w;
		r = pCreateSM(dev, &smci, NULL, &sm_gs);
		if (r != VK_SUCCESS) { printf("  %-22s FAIL createSM(GS)=%d\n", tc->name, r); return 2; }
	}

	struct { uint32_t sType; const void *pNext; uint32_t flags, sc; const void *s; uint32_t pc; const void *p; }
		pl_ci = { 30, NULL, 0, 0, NULL, 0, NULL };
	VkPipelineLayout pl = 0; pCreatePL(dev, &pl_ci, NULL, &pl);

	MyStageCI stages[3];
	uint32_t nstages = 0;
	stages[nstages++] = (MyStageCI){ 18, NULL, 0, 0x01, sm_vs, "main", NULL };
	if (tc->use_gs)
		stages[nstages++] = (MyStageCI){ 18, NULL, 0, 0x08, sm_gs, "main", NULL }; /* GEOMETRY_BIT = 0x8 */
	stages[nstages++] = (MyStageCI){ 18, NULL, 0, 0x10, sm_fs, "main", NULL }; /* FRAGMENT_BIT = 0x10 */

	MyVertexInputCI vi = { 19, NULL, 0, 0, NULL, 0, NULL };
	/* POINT_LIST = 0, TRIANGLE_LIST = 3 */
	MyInputAsmCI ia = { 20, NULL, 0, (tc->use_gs && tc->gs_point_to_quad) ? 0u : 3u, VK_FALSE };
	MyViewport vp = { 0, 0, 64, 64, 0, 1 };
	MyRect2D sc = { 0, 0, 64, 64 };
	MyViewportCI vpci = { 22, NULL, 0, 1, &vp, 1, &sc };
	MyRastCI rast = { 23, NULL, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1.0f };
	MyMsaaCI msaa = { 24, NULL, 0, 1, 0, 0, NULL, 0, 0 };
	MyBlendAtt ba = { 0, 0, 0, 0, 0, 0, 0, 0xf };
	MyBlendCI cb = { 26, NULL, 0, 0, 0, 1, &ba, {0} };
	MyGraphicsPipeCI gpci = { 28, NULL, 0, nstages, stages, &vi, &ia, NULL, &vpci, &rast, &msaa, NULL, &cb, NULL, pl, rp, 0, 0, -1 };

	struct timespec t0, t1;
	clock_gettime(CLOCK_MONOTONIC, &t0);
	VkPipeline pipe = 0;
	r = pCreateGP(dev, 0, 1, &gpci, NULL, &pipe);
	clock_gettime(CLOCK_MONOTONIC, &t1);
	double ms = (t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_nsec - t0.tv_nsec) / 1e6;

	if (r != VK_SUCCESS || !pipe) {
		printf("  %-22s fs_words=%6zu  compile=%7.1fms  FAIL vkCreateGraphicsPipelines=%d\n",
			tc->name, fs_spv.len, ms, r);
		return 3;
	}

	/* Record & submit draw */
	struct { uint32_t sType; const void *pNext; uint32_t flags, qfi; } cp_ci = { 39, NULL, 0, 0 };
	VkCommandPool cp = 0; pCreateCP(dev, &cp_ci, NULL, &cp);
	struct { uint32_t sType; const void *pNext; VkCommandPool cp; uint32_t lvl, cnt; } cb_ai = { 40, NULL, cp, 0, 1 };
	VkCommandBuffer cmd = NULL; pAllocCB(dev, &cb_ai, &cmd);
	struct { uint32_t sType; const void *pNext; uint32_t flags; const void *inh; } cb_bi = { 42, NULL, 1, NULL };
	pBeginCB(cmd, &cb_bi);

	float clear_col[4] = { 0.05f, 0.1f, 0.2f, 1.0f };
	struct { uint32_t sType; const void *pNext; VkRenderPass rp; VkFramebuffer fb; MyRect2D area; uint32_t cc; const void *cv; }
		rp_bi = { 43, NULL, rp, fb, {0, 0, 64, 64}, 1, clear_col };
	pCmdBeginRP(cmd, &rp_bi, 0);
	pCmdBindPipe(cmd, 0, pipe);
	pCmdDraw(cmd, (tc->use_gs && tc->gs_point_to_quad) ? 1 : 3, 1, 0, 0);
	pCmdEndRP(cmd);

	struct { uint64_t boff; uint32_t rlen, imgh, asp, mip, bl, lyr; int32_t ox, oy, oz; uint32_t ew, eh, ed; }
		reg = { 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 64, 64, 1 };
	pCmdCopyI2B(cmd, img, 6, buf, 1, &reg);

	/* Ensure transfer writes are host visible */
	struct { uint32_t sType; const void *pNext; uint32_t srcA, dstA; } mb = { 46, NULL, 0x1000, 0x4000 };
	pCmdBarrier(cmd, 0x1000, 0x4000, 0, 1, &mb, 0, NULL, 0, NULL);
	pEndCB(cmd);

	struct { uint32_t sType; const void *pNext; uint32_t wc; const void *ws; const void *dm; uint32_t cbc; const VkCommandBuffer *cbs; uint32_t sc; const void *ss; }
		si = { 4, NULL, 0, NULL, NULL, 1, &cmd, 0, NULL };
	r = pSubmit(q, 1, &si, 0);
	if (r == VK_SUCCESS) r = pWaitIdle(q);

	unsigned char *mapped = NULL;
	pMapMem(dev, bmem, 0, VK_WHOLE_SIZE, 0, (void **)&mapped);
	unsigned char px[4] = {0};
	if (mapped) memcpy(px, mapped + (32 * 64 + 32) * 4, 4);

	int non_bg = !(px[0] == 13 && px[1] == 26 && px[2] == 51);
	printf("  %-22s fs_words=%6zu  compile=%7.1fms  px=(%3u,%3u,%3u,%3u)  %s\n",
		tc->name, fs_spv.len, ms, px[0], px[1], px[2], px[3],
		(r == VK_SUCCESS && non_bg) ? "PASS" : "FAIL");

	spv_free(&vs_spv); spv_free(&fs_spv);
	if (tc->use_gs) spv_free(&gs_spv);
	return (r == VK_SUCCESS && non_bg) ? 0 : 4;
}

int main(void) {
	static const CaseDef cases[] = {
		/* Geometry shader tests */
		{ "baseline_vs_fs",    0, 0, 1, 2 },
		{ "gs_tri_to_strip",   1, 0, 0, 0 },
		{ "gs_pts_to_quad",    1, 1, 0, 0 },
		/* Large straight-line ALU FS scaling (~24 words/iter) */
		{ "large_alu_2k",      0, 0, 1, 80 },
		{ "large_alu_5k",      0, 0, 1, 210 },
		{ "large_alu_15k",     0, 0, 1, 620 },
		{ "large_alu_30k",     0, 0, 1, 1250 },
		{ "large_alu_50k",     0, 0, 1, 2080 },
		{ "large_alu_80k",     0, 0, 1, 3330 },
		/* Large diamond CFG FS scaling (~35 words/block) */
		{ "large_cfg_20blk",   0, 0, 2, 20 },
		{ "large_cfg_50blk",   0, 0, 2, 50 },
		{ "large_cfg_100blk",  0, 0, 2, 100 },
		{ "large_cfg_250blk",  0, 0, 2, 250 },
		{ "large_cfg_500blk",  0, 0, 2, 500 },
	};

	int pass = 0, fail = 0, crash = 0;
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		fflush(stdout);
		pid_t pid = fork();
		if (pid == 0) {
			_exit(run_single_case(&cases[i]));
		}
		int st = 0;
		waitpid(pid, &st, 0);
		if (WIFEXITED(st)) {
			if (WEXITSTATUS(st) == 0) pass++;
			else fail++;
		} else if (WIFSIGNALED(st)) {
			int sig = WTERMSIG(st);
			printf("  %-22s CRASH signal=%d (%s)\n", cases[i].name, sig, strsignal(sig));
			crash++;
		}
	}
	printf("SUMMARY: total=%zu PASS=%d FAIL=%d CRASH=%d\n",
		sizeof(cases) / sizeof(cases[0]), pass, fail, crash);
	return (fail || crash) ? 2 : 0;
}

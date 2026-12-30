#define _GNU_SOURCE
#include <dlfcn.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* Phase 0.5 hardware capability probe for Maleoon 910 (libhvgr.so):
 *  1. tess_tri_subdiv : Full VS -> TCS -> TES -> FS tessellation pipeline
 *  2. vs_bda_load     : Vertex pulling via PhysicalStorageBuffer (BDA) in VS (no VBO, no Int64)
 *  3. vs_bda_store    : Memory store via PhysicalStorageBuffer (BDA) in VS (vertexPipelineStoresAndAtomics=FALSE)
 *  4. vs_ssbo_store   : Memory store via StorageBuffer descriptor in VS (vertexPipelineStoresAndAtomics=FALSE)
 */

typedef uint32_t VkFlags;
typedef uint32_t VkBool32;
typedef uint64_t VkDeviceSize;
typedef uint64_t VkDeviceAddress;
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
typedef uint64_t VkDescriptorSetLayout;
typedef uint64_t VkDescriptorPool;
typedef uint64_t VkDescriptorSet;
typedef uint64_t VkPipelineLayout;
typedef uint64_t VkPipeline;
typedef uint64_t VkPipelineCache;
typedef uint64_t VkCommandPool;
typedef uint64_t VkFence;
typedef void *(*PFN_vkGetInstanceProcAddr)(VkInstance, const char *);
typedef void *(*PFN_vkGetDeviceProcAddr)(VkDevice, const char *);

#define VK_SUCCESS 0
#define VK_TRUE 1
#define VK_FALSE 0
#define VK_WHOLE_SIZE (~0ULL)

typedef struct { uint32_t *w; size_t len, cap; uint32_t next_id; } SpvBuf;

static void spv_init(SpvBuf *b) {
	b->cap = 1024;
	b->w = (uint32_t *)malloc(b->cap * sizeof(uint32_t));
	b->len = 5;
	memset(b->w, 0, 5 * sizeof(uint32_t));
	b->next_id = 1;
}
static void spv_free(SpvBuf *b) { free(b->w); b->w = NULL; b->len = b->cap = 0; }
static uint32_t spv_id(SpvBuf *b) { return b->next_id++; }
static void spv_push(SpvBuf *b, uint32_t v) {
	if (b->len >= b->cap) { b->cap *= 2; b->w = (uint32_t *)realloc(b->w, b->cap * sizeof(uint32_t)); }
	b->w[b->len++] = v;
}
static void spv_op(SpvBuf *b, uint16_t op, uint16_t nw) { spv_push(b, ((uint32_t)nw << 16) | op); }
static uint32_t f2u(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static void spv_finish(SpvBuf *b, uint32_t version) {
	b->w[0] = 0x07230203u;
	b->w[1] = version;
	b->w[2] = 0;
	b->w[3] = b->next_id;
	b->w[4] = 0;
}

/* Simple fullscreen-triangle VS outputting gl_Position from gl_VertexIndex */
static void build_vs_fullscreen(SpvBuf *b) {
	spv_init(b);
	uint32_t id_main = spv_id(b), t_void = spv_id(b), t_fn = spv_id(b);
	uint32_t t_f32 = spv_id(b), t_v4f = spv_id(b), t_i32 = spv_id(b), t_bool = spv_id(b);
	uint32_t t_pv = spv_id(b), t_p_out_pv = spv_id(b), t_p_out_v4 = spv_id(b), t_p_in_i32 = spv_id(b);
	uint32_t v_pv = spv_id(b), v_vid = spv_id(b);
	uint32_t c_i0 = spv_id(b), c_i1 = spv_id(b), c_i2 = spv_id(b);
	uint32_t c_f0 = spv_id(b), c_f1 = spv_id(b), c_fm1 = spv_id(b), c_f3 = spv_id(b);
	uint32_t c_p0 = spv_id(b), c_p1 = spv_id(b), c_p2 = spv_id(b);

	spv_op(b, 17, 2); spv_push(b, 1); /* Shader */
	spv_op(b, 14, 3); spv_push(b, 0); spv_push(b, 1); /* Logical GLSL450 */
	spv_op(b, 15, 7); spv_push(b, 0); spv_push(b, id_main); spv_push(b, 0x6e69616du); spv_push(b, 0);
	spv_push(b, v_pv); spv_push(b, v_vid);

	spv_op(b, 71, 3); spv_push(b, t_pv); spv_push(b, 2); /* Block */
	spv_op(b, 72, 5); spv_push(b, t_pv); spv_push(b, 0); spv_push(b, 11); spv_push(b, 0); /* Position */
	spv_op(b, 71, 4); spv_push(b, v_vid); spv_push(b, 11); spv_push(b, 42); /* VertexIndex */

	spv_op(b, 19, 2); spv_push(b, t_void);
	spv_op(b, 33, 3); spv_push(b, t_fn); spv_push(b, t_void);
	spv_op(b, 22, 3); spv_push(b, t_f32); spv_push(b, 32);
	spv_op(b, 23, 4); spv_push(b, t_v4f); spv_push(b, t_f32); spv_push(b, 4);
	spv_op(b, 21, 4); spv_push(b, t_i32); spv_push(b, 32); spv_push(b, 1);
	spv_op(b, 20, 2); spv_push(b, t_bool);
	spv_op(b, 30, 3); spv_push(b, t_pv); spv_push(b, t_v4f);
	spv_op(b, 32, 4); spv_push(b, t_p_out_pv); spv_push(b, 3); spv_push(b, t_pv);
	spv_op(b, 32, 4); spv_push(b, t_p_out_v4); spv_push(b, 3); spv_push(b, t_v4f);
	spv_op(b, 32, 4); spv_push(b, t_p_in_i32); spv_push(b, 1); spv_push(b, t_i32);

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

	spv_op(b, 59, 4); spv_push(b, t_p_out_pv); spv_push(b, v_pv); spv_push(b, 3);
	spv_op(b, 59, 4); spv_push(b, t_p_in_i32); spv_push(b, v_vid); spv_push(b, 1);

	spv_op(b, 54, 5); spv_push(b, t_void); spv_push(b, id_main); spv_push(b, 0); spv_push(b, t_fn);
	spv_op(b, 248, 2); spv_push(b, spv_id(b));
	uint32_t ppos = spv_id(b), vid = spv_id(b), eq1 = spv_id(b), eq2 = spv_id(b), s1 = spv_id(b), s2 = spv_id(b);
	spv_op(b, 65, 5); spv_push(b, t_p_out_v4); spv_push(b, ppos); spv_push(b, v_pv); spv_push(b, c_i0);
	spv_op(b, 61, 4); spv_push(b, t_i32); spv_push(b, vid); spv_push(b, v_vid);
	spv_op(b, 170, 5); spv_push(b, t_bool); spv_push(b, eq1); spv_push(b, vid); spv_push(b, c_i1);
	spv_op(b, 170, 5); spv_push(b, t_bool); spv_push(b, eq2); spv_push(b, vid); spv_push(b, c_i2);
	spv_op(b, 169, 6); spv_push(b, t_v4f); spv_push(b, s1); spv_push(b, eq1); spv_push(b, c_p1); spv_push(b, c_p0);
	spv_op(b, 169, 6); spv_push(b, t_v4f); spv_push(b, s2); spv_push(b, eq2); spv_push(b, c_p2); spv_push(b, s1);
	spv_op(b, 62, 3); spv_push(b, ppos); spv_push(b, s2);
	spv_op(b, 253, 1); spv_op(b, 56, 1);
	spv_finish(b, 0x00010000u);
}

/* TCS: OutputVertices 3, copies gl_in[InvocationId].gl_Position -> gl_out[InvocationId].gl_Position,
 * sets gl_TessLevelOuter[0..2] = 4.0 and gl_TessLevelInner[0] = 4.0 */
static void build_tcs(SpvBuf *b) {
	spv_init(b);
	uint32_t id_main = spv_id(b), t_void = spv_id(b), t_fn = spv_id(b);
	uint32_t t_f32 = spv_id(b), t_v4f = spv_id(b), t_i32 = spv_id(b), t_u32 = spv_id(b);
	uint32_t c_u2 = spv_id(b), c_u3 = spv_id(b), c_u4 = spv_id(b);
	uint32_t t_pv = spv_id(b), t_arr_pv = spv_id(b), t_arr_f4 = spv_id(b), t_arr_f2 = spv_id(b);
	uint32_t t_p_in_arr = spv_id(b), t_p_in_v4 = spv_id(b), t_p_in_i32 = spv_id(b);
	uint32_t t_p_out_arr = spv_id(b), t_p_out_v4 = spv_id(b);
	uint32_t t_p_out_f4 = spv_id(b), t_p_out_f2 = spv_id(b), t_p_out_f = spv_id(b);
	uint32_t v_in = spv_id(b), v_out = spv_id(b), v_inv = spv_id(b), v_tlo = spv_id(b), v_tli = spv_id(b);
	uint32_t c_i0 = spv_id(b), c_i1 = spv_id(b), c_i2 = spv_id(b), c_f4 = spv_id(b);

	spv_op(b, 17, 2); spv_push(b, 3); /* Capability Tessellation */
	spv_op(b, 14, 3); spv_push(b, 0); spv_push(b, 1); /* Logical GLSL450 */
	spv_op(b, 15, 10); /* OpEntryPoint TessellationControl */
	spv_push(b, 1); spv_push(b, id_main); spv_push(b, 0x6e69616du); spv_push(b, 0);
	spv_push(b, v_in); spv_push(b, v_out); spv_push(b, v_inv); spv_push(b, v_tlo); spv_push(b, v_tli);
	spv_op(b, 16, 4); spv_push(b, id_main); spv_push(b, 26); spv_push(b, 3); /* OutputVertices 3 */

	spv_op(b, 71, 3); spv_push(b, t_pv); spv_push(b, 2); /* Block */
	spv_op(b, 72, 5); spv_push(b, t_pv); spv_push(b, 0); spv_push(b, 11); spv_push(b, 0); /* Position */
	spv_op(b, 71, 4); spv_push(b, v_inv); spv_push(b, 11); spv_push(b, 8); /* InvocationId */
	spv_op(b, 71, 3); spv_push(b, v_tlo); spv_push(b, 15); /* Patch */
	spv_op(b, 71, 4); spv_push(b, v_tlo); spv_push(b, 11); spv_push(b, 11); /* TessLevelOuter */
	spv_op(b, 71, 3); spv_push(b, v_tli); spv_push(b, 15); /* Patch */
	spv_op(b, 71, 4); spv_push(b, v_tli); spv_push(b, 11); spv_push(b, 12); /* TessLevelInner */

	spv_op(b, 19, 2); spv_push(b, t_void);
	spv_op(b, 33, 3); spv_push(b, t_fn); spv_push(b, t_void);
	spv_op(b, 22, 3); spv_push(b, t_f32); spv_push(b, 32);
	spv_op(b, 23, 4); spv_push(b, t_v4f); spv_push(b, t_f32); spv_push(b, 4);
	spv_op(b, 21, 4); spv_push(b, t_i32); spv_push(b, 32); spv_push(b, 1);
	spv_op(b, 21, 4); spv_push(b, t_u32); spv_push(b, 32); spv_push(b, 0);
	spv_op(b, 43, 4); spv_push(b, t_u32); spv_push(b, c_u2); spv_push(b, 2);
	spv_op(b, 43, 4); spv_push(b, t_u32); spv_push(b, c_u3); spv_push(b, 3);
	spv_op(b, 43, 4); spv_push(b, t_u32); spv_push(b, c_u4); spv_push(b, 4);
	spv_op(b, 30, 3); spv_push(b, t_pv); spv_push(b, t_v4f);
	spv_op(b, 28, 4); spv_push(b, t_arr_pv); spv_push(b, t_pv); spv_push(b, c_u3);
	spv_op(b, 28, 4); spv_push(b, t_arr_f4); spv_push(b, t_f32); spv_push(b, c_u4);
	spv_op(b, 28, 4); spv_push(b, t_arr_f2); spv_push(b, t_f32); spv_push(b, c_u2);

	spv_op(b, 32, 4); spv_push(b, t_p_in_arr); spv_push(b, 1); spv_push(b, t_arr_pv);
	spv_op(b, 32, 4); spv_push(b, t_p_in_v4); spv_push(b, 1); spv_push(b, t_v4f);
	spv_op(b, 32, 4); spv_push(b, t_p_in_i32); spv_push(b, 1); spv_push(b, t_i32);
	spv_op(b, 32, 4); spv_push(b, t_p_out_arr); spv_push(b, 3); spv_push(b, t_arr_pv);
	spv_op(b, 32, 4); spv_push(b, t_p_out_v4); spv_push(b, 3); spv_push(b, t_v4f);
	spv_op(b, 32, 4); spv_push(b, t_p_out_f4); spv_push(b, 3); spv_push(b, t_arr_f4);
	spv_op(b, 32, 4); spv_push(b, t_p_out_f2); spv_push(b, 3); spv_push(b, t_arr_f2);
	spv_op(b, 32, 4); spv_push(b, t_p_out_f); spv_push(b, 3); spv_push(b, t_f32);

	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i0); spv_push(b, 0);
	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i1); spv_push(b, 1);
	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i2); spv_push(b, 2);
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_f4); spv_push(b, f2u(4.0f));

	spv_op(b, 59, 4); spv_push(b, t_p_in_arr); spv_push(b, v_in); spv_push(b, 1);
	spv_op(b, 59, 4); spv_push(b, t_p_out_arr); spv_push(b, v_out); spv_push(b, 3);
	spv_op(b, 59, 4); spv_push(b, t_p_in_i32); spv_push(b, v_inv); spv_push(b, 1);
	spv_op(b, 59, 4); spv_push(b, t_p_out_f4); spv_push(b, v_tlo); spv_push(b, 3);
	spv_op(b, 59, 4); spv_push(b, t_p_out_f2); spv_push(b, v_tli); spv_push(b, 3);

	spv_op(b, 54, 5); spv_push(b, t_void); spv_push(b, id_main); spv_push(b, 0); spv_push(b, t_fn);
	spv_op(b, 248, 2); spv_push(b, spv_id(b));

	uint32_t inv = spv_id(b), pin = spv_id(b), val = spv_id(b), pout = spv_id(b);
	spv_op(b, 61, 4); spv_push(b, t_i32); spv_push(b, inv); spv_push(b, v_inv);
	spv_op(b, 65, 6); spv_push(b, t_p_in_v4); spv_push(b, pin); spv_push(b, v_in); spv_push(b, inv); spv_push(b, c_i0);
	spv_op(b, 61, 4); spv_push(b, t_v4f); spv_push(b, val); spv_push(b, pin);
	spv_op(b, 65, 6); spv_push(b, t_p_out_v4); spv_push(b, pout); spv_push(b, v_out); spv_push(b, inv); spv_push(b, c_i0);
	spv_op(b, 62, 3); spv_push(b, pout); spv_push(b, val);

	uint32_t idxs[3] = { c_i0, c_i1, c_i2 };
	for (int k = 0; k < 3; k++) {
		uint32_t po = spv_id(b);
		spv_op(b, 65, 5); spv_push(b, t_p_out_f); spv_push(b, po); spv_push(b, v_tlo); spv_push(b, idxs[k]);
		spv_op(b, 62, 3); spv_push(b, po); spv_push(b, c_f4);
	}
	uint32_t pi0 = spv_id(b);
	spv_op(b, 65, 5); spv_push(b, t_p_out_f); spv_push(b, pi0); spv_push(b, v_tli); spv_push(b, c_i0);
	spv_op(b, 62, 3); spv_push(b, pi0); spv_push(b, c_f4);

	spv_op(b, 253, 1); spv_op(b, 56, 1);
	spv_finish(b, 0x00010000u);
}

/* TES: Triangles, SpacingEqual, VertexOrderCcw.
 * Interpolates gl_Position using gl_TessCoord and outputs vec4(gl_TessCoord, 1.0) at Location 0 */
static void build_tes(SpvBuf *b) {
	spv_init(b);
	uint32_t id_main = spv_id(b), t_void = spv_id(b), t_fn = spv_id(b);
	uint32_t t_f32 = spv_id(b), t_v3f = spv_id(b), t_v4f = spv_id(b), t_i32 = spv_id(b), t_u32 = spv_id(b);
	uint32_t c_u3 = spv_id(b), t_pv = spv_id(b), t_arr_pv = spv_id(b);
	uint32_t t_p_in_arr = spv_id(b), t_p_in_v4 = spv_id(b), t_p_in_v3 = spv_id(b);
	uint32_t t_p_out_pv = spv_id(b), t_p_out_v4 = spv_id(b);
	uint32_t v_in = spv_id(b), v_out = spv_id(b), v_tc = spv_id(b), v_col = spv_id(b);
	uint32_t c_i0 = spv_id(b), c_i1 = spv_id(b), c_i2 = spv_id(b), c_f1 = spv_id(b);

	spv_op(b, 17, 2); spv_push(b, 3); /* Capability Tessellation */
	spv_op(b, 14, 3); spv_push(b, 0); spv_push(b, 1); /* Logical GLSL450 */
	spv_op(b, 15, 9); /* OpEntryPoint TessellationEvaluation */
	spv_push(b, 2); spv_push(b, id_main); spv_push(b, 0x6e69616du); spv_push(b, 0);
	spv_push(b, v_in); spv_push(b, v_out); spv_push(b, v_tc); spv_push(b, v_col);
	spv_op(b, 16, 3); spv_push(b, id_main); spv_push(b, 22); /* Triangles */
	spv_op(b, 16, 3); spv_push(b, id_main); spv_push(b, 1);  /* SpacingEqual */
	spv_op(b, 16, 3); spv_push(b, id_main); spv_push(b, 5);  /* VertexOrderCcw */

	spv_op(b, 71, 3); spv_push(b, t_pv); spv_push(b, 2); /* Block */
	spv_op(b, 72, 5); spv_push(b, t_pv); spv_push(b, 0); spv_push(b, 11); spv_push(b, 0); /* Position */
	spv_op(b, 71, 4); spv_push(b, v_tc); spv_push(b, 11); spv_push(b, 13); /* TessCoord */
	spv_op(b, 71, 4); spv_push(b, v_col); spv_push(b, 30); spv_push(b, 0); /* Location 0 */

	spv_op(b, 19, 2); spv_push(b, t_void);
	spv_op(b, 33, 3); spv_push(b, t_fn); spv_push(b, t_void);
	spv_op(b, 22, 3); spv_push(b, t_f32); spv_push(b, 32);
	spv_op(b, 23, 4); spv_push(b, t_v3f); spv_push(b, t_f32); spv_push(b, 3);
	spv_op(b, 23, 4); spv_push(b, t_v4f); spv_push(b, t_f32); spv_push(b, 4);
	spv_op(b, 21, 4); spv_push(b, t_i32); spv_push(b, 32); spv_push(b, 1);
	spv_op(b, 21, 4); spv_push(b, t_u32); spv_push(b, 32); spv_push(b, 0);
	spv_op(b, 43, 4); spv_push(b, t_u32); spv_push(b, c_u3); spv_push(b, 3);
	spv_op(b, 30, 3); spv_push(b, t_pv); spv_push(b, t_v4f);
	spv_op(b, 28, 4); spv_push(b, t_arr_pv); spv_push(b, t_pv); spv_push(b, c_u3);
	spv_op(b, 32, 4); spv_push(b, t_p_in_arr); spv_push(b, 1); spv_push(b, t_arr_pv);
	spv_op(b, 32, 4); spv_push(b, t_p_in_v4); spv_push(b, 1); spv_push(b, t_v4f);
	spv_op(b, 32, 4); spv_push(b, t_p_in_v3); spv_push(b, 1); spv_push(b, t_v3f);
	spv_op(b, 32, 4); spv_push(b, t_p_out_pv); spv_push(b, 3); spv_push(b, t_pv);
	spv_op(b, 32, 4); spv_push(b, t_p_out_v4); spv_push(b, 3); spv_push(b, t_v4f);

	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i0); spv_push(b, 0);
	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i1); spv_push(b, 1);
	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i2); spv_push(b, 2);
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_f1); spv_push(b, f2u(1.0f));

	spv_op(b, 59, 4); spv_push(b, t_p_in_arr); spv_push(b, v_in); spv_push(b, 1);
	spv_op(b, 59, 4); spv_push(b, t_p_out_pv); spv_push(b, v_out); spv_push(b, 3);
	spv_op(b, 59, 4); spv_push(b, t_p_in_v3); spv_push(b, v_tc); spv_push(b, 1);
	spv_op(b, 59, 4); spv_push(b, t_p_out_v4); spv_push(b, v_col); spv_push(b, 3);

	spv_op(b, 54, 5); spv_push(b, t_void); spv_push(b, id_main); spv_push(b, 0); spv_push(b, t_fn);
	spv_op(b, 248, 2); spv_push(b, spv_id(b));

	uint32_t tc = spv_id(b), bx = spv_id(b), by = spv_id(b), bz = spv_id(b);
	spv_op(b, 61, 4); spv_push(b, t_v3f); spv_push(b, tc); spv_push(b, v_tc);
	spv_op(b, 81, 5); spv_push(b, t_f32); spv_push(b, bx); spv_push(b, tc); spv_push(b, 0);
	spv_op(b, 81, 5); spv_push(b, t_f32); spv_push(b, by); spv_push(b, tc); spv_push(b, 1);
	spv_op(b, 81, 5); spv_push(b, t_f32); spv_push(b, bz); spv_push(b, tc); spv_push(b, 2);

	uint32_t idxs[3] = { c_i0, c_i1, c_i2 };
	uint32_t bw[3] = { bx, by, bz };
	uint32_t scaled[3];
	for (int k = 0; k < 3; k++) {
		uint32_t pi = spv_id(b), pv = spv_id(b), sc = spv_id(b);
		spv_op(b, 65, 6); spv_push(b, t_p_in_v4); spv_push(b, pi); spv_push(b, v_in); spv_push(b, idxs[k]); spv_push(b, c_i0);
		spv_op(b, 61, 4); spv_push(b, t_v4f); spv_push(b, pv); spv_push(b, pi);
		spv_op(b, 142, 5); spv_push(b, t_v4f); spv_push(b, sc); spv_push(b, pv); spv_push(b, bw[k]); /* OpVectorTimesScalar */
		scaled[k] = sc;
	}
	uint32_t sum01 = spv_id(b), pos = spv_id(b), pout = spv_id(b), col = spv_id(b);
	spv_op(b, 129, 5); spv_push(b, t_v4f); spv_push(b, sum01); spv_push(b, scaled[0]); spv_push(b, scaled[1]);
	spv_op(b, 129, 5); spv_push(b, t_v4f); spv_push(b, pos); spv_push(b, sum01); spv_push(b, scaled[2]);
	spv_op(b, 65, 5); spv_push(b, t_p_out_v4); spv_push(b, pout); spv_push(b, v_out); spv_push(b, c_i0);
	spv_op(b, 62, 3); spv_push(b, pout); spv_push(b, pos);

	spv_op(b, 80, 7); spv_push(b, t_v4f); spv_push(b, col); spv_push(b, bx); spv_push(b, by); spv_push(b, bz); spv_push(b, c_f1);
	spv_op(b, 62, 3); spv_push(b, v_col); spv_push(b, col);

	spv_op(b, 253, 1); spv_op(b, 56, 1);
	spv_finish(b, 0x00010000u);
}

/* VS with PhysicalStorageBuffer (BDA) passed via PushConstant (ZERO Int64 capability!):
 *  mode=0 (vs_bda_load) : reads vec4 color[gl_VertexIndex] from BDA buffer -> outputs to Location 0
 *  mode=1 (vs_bda_store): writes uint32(0x12340000 + gl_VertexIndex) to BDA buffer[gl_VertexIndex], outputs constant green
 */
static void build_vs_bda(SpvBuf *b, int is_store) {
	spv_init(b);
	uint32_t id_main = spv_id(b), t_void = spv_id(b), t_fn = spv_id(b);
	uint32_t t_f32 = spv_id(b), t_v4f = spv_id(b), t_i32 = spv_id(b), t_u32 = spv_id(b), t_bool = spv_id(b);
	uint32_t t_pv = spv_id(b), t_p_out_pv = spv_id(b), t_p_out_v4 = spv_id(b), t_p_in_i32 = spv_id(b);
	uint32_t t_rta = spv_id(b), t_buf = spv_id(b), t_psb_buf = spv_id(b), t_psb_elem = spv_id(b);
	uint32_t t_pc = spv_id(b), t_p_pc = spv_id(b), t_p_pc_ptr = spv_id(b);
	uint32_t v_pv = spv_id(b), v_col = spv_id(b), v_vid = spv_id(b), v_pc = spv_id(b);
	uint32_t c_i0 = spv_id(b), c_i1 = spv_id(b), c_i2 = spv_id(b), c_base = spv_id(b);
	uint32_t c_f0 = spv_id(b), c_f1 = spv_id(b), c_fm1 = spv_id(b), c_f3 = spv_id(b);
	uint32_t c_p0 = spv_id(b), c_p1 = spv_id(b), c_p2 = spv_id(b), c_green = spv_id(b);

	spv_op(b, 17, 2); spv_push(b, 1);    /* Shader */
	spv_op(b, 17, 2); spv_push(b, 5347); /* PhysicalStorageBufferAddresses */
	spv_op(b, 14, 3); spv_push(b, 5348); spv_push(b, 1); /* PhysicalStorageBuffer64 GLSL450 */
	spv_op(b, 15, 9); /* OpEntryPoint Vertex (SPIR-V 1.5 lists all global variables) */
	spv_push(b, 0); spv_push(b, id_main); spv_push(b, 0x6e69616du); spv_push(b, 0);
	spv_push(b, v_pv); spv_push(b, v_col); spv_push(b, v_vid); spv_push(b, v_pc);

	spv_op(b, 71, 3); spv_push(b, t_pv); spv_push(b, 2); /* Block */
	spv_op(b, 72, 5); spv_push(b, t_pv); spv_push(b, 0); spv_push(b, 11); spv_push(b, 0); /* Position */
	spv_op(b, 71, 4); spv_push(b, v_col); spv_push(b, 30); spv_push(b, 0); /* Location 0 */
	spv_op(b, 71, 4); spv_push(b, v_vid); spv_push(b, 11); spv_push(b, 42); /* VertexIndex */

	spv_op(b, 71, 4); spv_push(b, t_rta); spv_push(b, 6); spv_push(b, is_store ? 4 : 16); /* ArrayStride */
	spv_op(b, 71, 3); spv_push(b, t_buf); spv_push(b, 2); /* Block */
	spv_op(b, 72, 5); spv_push(b, t_buf); spv_push(b, 0); spv_push(b, 35); spv_push(b, 0); /* Offset 0 */
	spv_op(b, 71, 3); spv_push(b, t_pc); spv_push(b, 2); /* Block */
	spv_op(b, 72, 5); spv_push(b, t_pc); spv_push(b, 0); spv_push(b, 35); spv_push(b, 0); /* Offset 0 */

	spv_op(b, 19, 2); spv_push(b, t_void);
	spv_op(b, 33, 3); spv_push(b, t_fn); spv_push(b, t_void);
	spv_op(b, 22, 3); spv_push(b, t_f32); spv_push(b, 32);
	spv_op(b, 23, 4); spv_push(b, t_v4f); spv_push(b, t_f32); spv_push(b, 4);
	spv_op(b, 21, 4); spv_push(b, t_i32); spv_push(b, 32); spv_push(b, 1);
	spv_op(b, 21, 4); spv_push(b, t_u32); spv_push(b, 32); spv_push(b, 0);
	spv_op(b, 20, 2); spv_push(b, t_bool);
	spv_op(b, 30, 3); spv_push(b, t_pv); spv_push(b, t_v4f);
	spv_op(b, 32, 4); spv_push(b, t_p_out_pv); spv_push(b, 3); spv_push(b, t_pv);
	spv_op(b, 32, 4); spv_push(b, t_p_out_v4); spv_push(b, 3); spv_push(b, t_v4f);
	spv_op(b, 32, 4); spv_push(b, t_p_in_i32); spv_push(b, 1); spv_push(b, t_i32);

	uint32_t elem_t = is_store ? t_u32 : t_v4f;
	spv_op(b, 29, 3); spv_push(b, t_rta); spv_push(b, elem_t); /* OpTypeRuntimeArray */
	spv_op(b, 30, 3); spv_push(b, t_buf); spv_push(b, t_rta);
	spv_op(b, 32, 4); spv_push(b, t_psb_buf); spv_push(b, 5349); spv_push(b, t_buf);
	spv_op(b, 32, 4); spv_push(b, t_psb_elem); spv_push(b, 5349); spv_push(b, elem_t);
	spv_op(b, 30, 3); spv_push(b, t_pc); spv_push(b, t_psb_buf);
	spv_op(b, 32, 4); spv_push(b, t_p_pc); spv_push(b, 9); spv_push(b, t_pc);           /* PushConstant = 9 */
	spv_op(b, 32, 4); spv_push(b, t_p_pc_ptr); spv_push(b, 9); spv_push(b, t_psb_buf);

	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i0); spv_push(b, 0);
	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i1); spv_push(b, 1);
	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i2); spv_push(b, 2);
	spv_op(b, 43, 4); spv_push(b, t_u32); spv_push(b, c_base); spv_push(b, 0x12340000u);
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_f0); spv_push(b, f2u(0.0f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_f1); spv_push(b, f2u(1.0f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_fm1); spv_push(b, f2u(-1.0f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_f3); spv_push(b, f2u(3.0f));
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_p0); spv_push(b, c_fm1); spv_push(b, c_fm1); spv_push(b, c_f0); spv_push(b, c_f1);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_p1); spv_push(b, c_f3); spv_push(b, c_fm1); spv_push(b, c_f0); spv_push(b, c_f1);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_p2); spv_push(b, c_fm1); spv_push(b, c_f3); spv_push(b, c_f0); spv_push(b, c_f1);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_green); spv_push(b, c_f0); spv_push(b, c_f1); spv_push(b, c_f0); spv_push(b, c_f1);

	spv_op(b, 59, 4); spv_push(b, t_p_out_pv); spv_push(b, v_pv); spv_push(b, 3);
	spv_op(b, 59, 4); spv_push(b, t_p_out_v4); spv_push(b, v_col); spv_push(b, 3);
	spv_op(b, 59, 4); spv_push(b, t_p_in_i32); spv_push(b, v_vid); spv_push(b, 1);
	spv_op(b, 59, 4); spv_push(b, t_p_pc); spv_push(b, v_pc); spv_push(b, 9);

	spv_op(b, 54, 5); spv_push(b, t_void); spv_push(b, id_main); spv_push(b, 0); spv_push(b, t_fn);
	spv_op(b, 248, 2); spv_push(b, spv_id(b));

	uint32_t ppos = spv_id(b), vid = spv_id(b), eq1 = spv_id(b), eq2 = spv_id(b), s1 = spv_id(b), s2 = spv_id(b);
	spv_op(b, 65, 5); spv_push(b, t_p_out_v4); spv_push(b, ppos); spv_push(b, v_pv); spv_push(b, c_i0);
	spv_op(b, 61, 4); spv_push(b, t_i32); spv_push(b, vid); spv_push(b, v_vid);
	spv_op(b, 170, 5); spv_push(b, t_bool); spv_push(b, eq1); spv_push(b, vid); spv_push(b, c_i1);
	spv_op(b, 170, 5); spv_push(b, t_bool); spv_push(b, eq2); spv_push(b, vid); spv_push(b, c_i2);
	spv_op(b, 169, 6); spv_push(b, t_v4f); spv_push(b, s1); spv_push(b, eq1); spv_push(b, c_p1); spv_push(b, c_p0);
	spv_op(b, 169, 6); spv_push(b, t_v4f); spv_push(b, s2); spv_push(b, eq2); spv_push(b, c_p2); spv_push(b, s1);
	spv_op(b, 62, 3); spv_push(b, ppos); spv_push(b, s2);

	uint32_t pc_p = spv_id(b), bda_p = spv_id(b), elem_p = spv_id(b);
	spv_op(b, 65, 5); spv_push(b, t_p_pc_ptr); spv_push(b, pc_p); spv_push(b, v_pc); spv_push(b, c_i0);
	spv_op(b, 61, 4); spv_push(b, t_psb_buf); spv_push(b, bda_p); spv_push(b, pc_p);
	spv_op(b, 65, 6); spv_push(b, t_psb_elem); spv_push(b, elem_p); spv_push(b, bda_p); spv_push(b, c_i0); spv_push(b, vid);

	if (!is_store) {
		uint32_t col = spv_id(b);
		spv_op(b, 61, 6); spv_push(b, t_v4f); spv_push(b, col); spv_push(b, elem_p); spv_push(b, 2); spv_push(b, 16); /* Aligned 16 */
		spv_op(b, 62, 3); spv_push(b, v_col); spv_push(b, col);
	} else {
		uint32_t uvid = spv_id(b), outu = spv_id(b);
		spv_op(b, 124, 4); spv_push(b, t_u32); spv_push(b, uvid); spv_push(b, vid); /* OpBitcast i32->u32 */
		spv_op(b, 128, 5); spv_push(b, t_u32); spv_push(b, outu); spv_push(b, c_base); spv_push(b, uvid); /* OpIAdd */
		spv_op(b, 62, 5); spv_push(b, elem_p); spv_push(b, outu); spv_push(b, 2); spv_push(b, 4); /* OpStore Aligned 4 */
		spv_op(b, 62, 3); spv_push(b, v_col); spv_push(b, c_green);
	}

	spv_op(b, 253, 1); spv_op(b, 56, 1);
	spv_finish(b, 0x00010500u); /* SPIR-V 1.5 (core PhysicalStorageBuffer) */
}

/* VS writing uint32(0x56780000 + gl_VertexIndex) to classic StorageBuffer Set=0 Binding=0 */
static void build_vs_ssbo_store(SpvBuf *b) {
	spv_init(b);
	uint32_t id_main = spv_id(b), t_void = spv_id(b), t_fn = spv_id(b);
	uint32_t t_f32 = spv_id(b), t_v4f = spv_id(b), t_i32 = spv_id(b), t_u32 = spv_id(b), t_bool = spv_id(b);
	uint32_t t_pv = spv_id(b), t_p_out_pv = spv_id(b), t_p_out_v4 = spv_id(b), t_p_in_i32 = spv_id(b);
	uint32_t t_rta = spv_id(b), t_ssbo = spv_id(b), t_p_ssbo = spv_id(b), t_p_ssbo_u32 = spv_id(b);
	uint32_t v_pv = spv_id(b), v_col = spv_id(b), v_vid = spv_id(b), v_ssbo = spv_id(b);
	uint32_t c_i0 = spv_id(b), c_i1 = spv_id(b), c_i2 = spv_id(b), c_base = spv_id(b);
	uint32_t c_f0 = spv_id(b), c_f1 = spv_id(b), c_fm1 = spv_id(b), c_f3 = spv_id(b);
	uint32_t c_p0 = spv_id(b), c_p1 = spv_id(b), c_p2 = spv_id(b), c_blue = spv_id(b);

	spv_op(b, 17, 2); spv_push(b, 1); /* Shader */
	spv_op(b, 14, 3); spv_push(b, 0); spv_push(b, 1); /* Logical GLSL450 */
	spv_op(b, 15, 9);
	spv_push(b, 0); spv_push(b, id_main); spv_push(b, 0x6e69616du); spv_push(b, 0);
	spv_push(b, v_pv); spv_push(b, v_col); spv_push(b, v_vid); spv_push(b, v_ssbo);

	spv_op(b, 71, 3); spv_push(b, t_pv); spv_push(b, 2);
	spv_op(b, 72, 5); spv_push(b, t_pv); spv_push(b, 0); spv_push(b, 11); spv_push(b, 0);
	spv_op(b, 71, 4); spv_push(b, v_col); spv_push(b, 30); spv_push(b, 0);
	spv_op(b, 71, 4); spv_push(b, v_vid); spv_push(b, 11); spv_push(b, 42);
	spv_op(b, 71, 4); spv_push(b, t_rta); spv_push(b, 6); spv_push(b, 4);
	spv_op(b, 71, 3); spv_push(b, t_ssbo); spv_push(b, 2);
	spv_op(b, 72, 5); spv_push(b, t_ssbo); spv_push(b, 0); spv_push(b, 35); spv_push(b, 0);
	spv_op(b, 71, 4); spv_push(b, v_ssbo); spv_push(b, 34); spv_push(b, 0); /* DescriptorSet 0 */
	spv_op(b, 71, 4); spv_push(b, v_ssbo); spv_push(b, 33); spv_push(b, 0); /* Binding 0 */

	spv_op(b, 19, 2); spv_push(b, t_void);
	spv_op(b, 33, 3); spv_push(b, t_fn); spv_push(b, t_void);
	spv_op(b, 22, 3); spv_push(b, t_f32); spv_push(b, 32);
	spv_op(b, 23, 4); spv_push(b, t_v4f); spv_push(b, t_f32); spv_push(b, 4);
	spv_op(b, 21, 4); spv_push(b, t_i32); spv_push(b, 32); spv_push(b, 1);
	spv_op(b, 21, 4); spv_push(b, t_u32); spv_push(b, 32); spv_push(b, 0);
	spv_op(b, 20, 2); spv_push(b, t_bool);
	spv_op(b, 30, 3); spv_push(b, t_pv); spv_push(b, t_v4f);
	spv_op(b, 32, 4); spv_push(b, t_p_out_pv); spv_push(b, 3); spv_push(b, t_pv);
	spv_op(b, 32, 4); spv_push(b, t_p_out_v4); spv_push(b, 3); spv_push(b, t_v4f);
	spv_op(b, 32, 4); spv_push(b, t_p_in_i32); spv_push(b, 1); spv_push(b, t_i32);
	spv_op(b, 29, 3); spv_push(b, t_rta); spv_push(b, t_u32);
	spv_op(b, 30, 3); spv_push(b, t_ssbo); spv_push(b, t_rta);
	spv_op(b, 32, 4); spv_push(b, t_p_ssbo); spv_push(b, 12); spv_push(b, t_ssbo);     /* StorageBuffer = 12 */
	spv_op(b, 32, 4); spv_push(b, t_p_ssbo_u32); spv_push(b, 12); spv_push(b, t_u32);

	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i0); spv_push(b, 0);
	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i1); spv_push(b, 1);
	spv_op(b, 43, 4); spv_push(b, t_i32); spv_push(b, c_i2); spv_push(b, 2);
	spv_op(b, 43, 4); spv_push(b, t_u32); spv_push(b, c_base); spv_push(b, 0x56780000u);
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_f0); spv_push(b, f2u(0.0f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_f1); spv_push(b, f2u(1.0f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_fm1); spv_push(b, f2u(-1.0f));
	spv_op(b, 43, 4); spv_push(b, t_f32); spv_push(b, c_f3); spv_push(b, f2u(3.0f));
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_p0); spv_push(b, c_fm1); spv_push(b, c_fm1); spv_push(b, c_f0); spv_push(b, c_f1);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_p1); spv_push(b, c_f3); spv_push(b, c_fm1); spv_push(b, c_f0); spv_push(b, c_f1);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_p2); spv_push(b, c_fm1); spv_push(b, c_f3); spv_push(b, c_f0); spv_push(b, c_f1);
	spv_op(b, 44, 7); spv_push(b, t_v4f); spv_push(b, c_blue); spv_push(b, c_f0); spv_push(b, c_f0); spv_push(b, c_f1); spv_push(b, c_f1);

	spv_op(b, 59, 4); spv_push(b, t_p_out_pv); spv_push(b, v_pv); spv_push(b, 3);
	spv_op(b, 59, 4); spv_push(b, t_p_out_v4); spv_push(b, v_col); spv_push(b, 3);
	spv_op(b, 59, 4); spv_push(b, t_p_in_i32); spv_push(b, v_vid); spv_push(b, 1);
	spv_op(b, 59, 4); spv_push(b, t_p_ssbo); spv_push(b, v_ssbo); spv_push(b, 12);

	spv_op(b, 54, 5); spv_push(b, t_void); spv_push(b, id_main); spv_push(b, 0); spv_push(b, t_fn);
	spv_op(b, 248, 2); spv_push(b, spv_id(b));

	uint32_t ppos = spv_id(b), vid = spv_id(b), eq1 = spv_id(b), eq2 = spv_id(b), s1 = spv_id(b), s2 = spv_id(b);
	spv_op(b, 65, 5); spv_push(b, t_p_out_v4); spv_push(b, ppos); spv_push(b, v_pv); spv_push(b, c_i0);
	spv_op(b, 61, 4); spv_push(b, t_i32); spv_push(b, vid); spv_push(b, v_vid);
	spv_op(b, 170, 5); spv_push(b, t_bool); spv_push(b, eq1); spv_push(b, vid); spv_push(b, c_i1);
	spv_op(b, 170, 5); spv_push(b, t_bool); spv_push(b, eq2); spv_push(b, vid); spv_push(b, c_i2);
	spv_op(b, 169, 6); spv_push(b, t_v4f); spv_push(b, s1); spv_push(b, eq1); spv_push(b, c_p1); spv_push(b, c_p0);
	spv_op(b, 169, 6); spv_push(b, t_v4f); spv_push(b, s2); spv_push(b, eq2); spv_push(b, c_p2); spv_push(b, s1);
	spv_op(b, 62, 3); spv_push(b, ppos); spv_push(b, s2);

	uint32_t ep = spv_id(b), uvid = spv_id(b), outu = spv_id(b);
	spv_op(b, 65, 6); spv_push(b, t_p_ssbo_u32); spv_push(b, ep); spv_push(b, v_ssbo); spv_push(b, c_i0); spv_push(b, vid);
	spv_op(b, 124, 4); spv_push(b, t_u32); spv_push(b, uvid); spv_push(b, vid);
	spv_op(b, 128, 5); spv_push(b, t_u32); spv_push(b, outu); spv_push(b, c_base); spv_push(b, uvid);
	spv_op(b, 62, 3); spv_push(b, ep); spv_push(b, outu);
	spv_op(b, 62, 3); spv_push(b, v_col); spv_push(b, c_blue);

	spv_op(b, 253, 1); spv_op(b, 56, 1);
	spv_finish(b, 0x00010400u);
}

/* Simple FS: Location 0 vec4 input -> Location 0 vec4 output */
static void build_fs_passthrough(SpvBuf *b) {
	spv_init(b);
	uint32_t id_main = spv_id(b), t_void = spv_id(b), t_fn = spv_id(b);
	uint32_t t_f32 = spv_id(b), t_v4f = spv_id(b), t_p_in = spv_id(b), t_p_out = spv_id(b);
	uint32_t v_in = spv_id(b), v_out = spv_id(b);

	spv_op(b, 17, 2); spv_push(b, 1);
	spv_op(b, 14, 3); spv_push(b, 0); spv_push(b, 1);
	spv_op(b, 15, 7); spv_push(b, 4); spv_push(b, id_main); spv_push(b, 0x6e69616du); spv_push(b, 0);
	spv_push(b, v_in); spv_push(b, v_out);
	spv_op(b, 16, 3); spv_push(b, id_main); spv_push(b, 7); /* OriginUpperLeft */

	spv_op(b, 71, 4); spv_push(b, v_in); spv_push(b, 30); spv_push(b, 0);
	spv_op(b, 71, 4); spv_push(b, v_out); spv_push(b, 30); spv_push(b, 0);

	spv_op(b, 19, 2); spv_push(b, t_void);
	spv_op(b, 33, 3); spv_push(b, t_fn); spv_push(b, t_void);
	spv_op(b, 22, 3); spv_push(b, t_f32); spv_push(b, 32);
	spv_op(b, 23, 4); spv_push(b, t_v4f); spv_push(b, t_f32); spv_push(b, 4);
	spv_op(b, 32, 4); spv_push(b, t_p_in); spv_push(b, 1); spv_push(b, t_v4f);
	spv_op(b, 32, 4); spv_push(b, t_p_out); spv_push(b, 3); spv_push(b, t_v4f);
	spv_op(b, 59, 4); spv_push(b, t_p_in); spv_push(b, v_in); spv_push(b, 1);
	spv_op(b, 59, 4); spv_push(b, t_p_out); spv_push(b, v_out); spv_push(b, 3);

	spv_op(b, 54, 5); spv_push(b, t_void); spv_push(b, id_main); spv_push(b, 0); spv_push(b, t_fn);
	spv_op(b, 248, 2); spv_push(b, spv_id(b));
	uint32_t v = spv_id(b);
	spv_op(b, 61, 4); spv_push(b, t_v4f); spv_push(b, v); spv_push(b, v_in);
	spv_op(b, 62, 3); spv_push(b, v_out); spv_push(b, v);
	spv_op(b, 253, 1); spv_op(b, 56, 1);
	spv_finish(b, 0x00010000u);
}

/* Vulkan minimal structs */
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; size_t codeSize; const uint32_t *pCode; } MySMCI;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; uint32_t stage; VkShaderModule mod; const char *name; const void *spec; } MyStageCI;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; uint32_t bc; const void *b; uint32_t ac; const void *a; } MyVICI;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; uint32_t topo; VkBool32 restart; } MyIACI;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; uint32_t patchCP; } MyTessCI;
typedef struct { float x, y, w, h, minD, maxD; } MyVP;
typedef struct { int32_t x, y; uint32_t w, h; } MyRect;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; uint32_t vc; const MyVP *v; uint32_t sc; const MyRect *s; } MyVPCI;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; VkBool32 dc, rd; uint32_t pm, cm, ff; VkBool32 db; float c, cl, sl, lw; } MyRastCI;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; uint32_t smp; VkBool32 ss; float ms; const uint32_t *m; VkBool32 a2c, a2o; } MyMsaaCI;
typedef struct { VkBool32 en; uint32_t sc, dc, cop, sa, da, aop, wm; } MyBAtt;
typedef struct { uint32_t sType; const void *pNext; uint32_t flags; VkBool32 le; uint32_t lo, ac; const MyBAtt *a; float bc[4]; } MyBlendCI;
typedef struct {
	uint32_t sType; const void *pNext; uint32_t flags; uint32_t sc; const MyStageCI *st;
	const MyVICI *vi; const MyIACI *ia; const MyTessCI *ts; const MyVPCI *vp;
	const MyRastCI *ra; const MyMsaaCI *ms; const void *ds; const MyBlendCI *cb; const void *dyn;
	VkPipelineLayout pl; VkRenderPass rp; uint32_t sub; VkPipeline bp; int32_t bi;
} MyGPCI;
typedef struct { uint32_t flags, heap; } MyMT;
typedef struct { VkDeviceSize size; uint32_t flags; } MyMH;
typedef struct { uint32_t mtc; MyMT mt[32]; uint32_t mhc; MyMH mh[16]; } MyMP;
typedef struct { VkDeviceSize size, align; uint32_t bits; } MyMR;

static int find_mem(const MyMP *mp, uint32_t bits, uint32_t req) {
	for (uint32_t i = 0; i < mp->mtc; i++)
		if ((bits & (1u << i)) && ((mp->mt[i].flags & req) == req)) return (int)i;
	return -1;
}

enum CaseId { CASE_TESS = 0, CASE_BDA_LOAD = 1, CASE_BDA_STORE = 2, CASE_SSBO_STORE = 3 };

static int run_case(const char *name, enum CaseId cid) {
	alarm(20);
	void *vk = dlopen("libvulkan.so.1", RTLD_NOW);
	if (!vk) return 10;
	PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(vk, "vkGetInstanceProcAddr");

	struct { uint32_t sType; const void *pNext; const char *a; uint32_t av; const char *e; uint32_t ev; uint32_t api; }
		app = { 0, NULL, "p05", 1, "p05", 1, (1u << 22) | (2u << 12) };
	struct { uint32_t sType; const void *pNext; uint32_t fl; const void *pA; uint32_t lc; const void *l; uint32_t ec; const void *e; }
		ici = { 1, NULL, 0, &app, 0, NULL, 0, NULL };
	VkResult (*pCreateInst)(const void *, const void *, VkInstance *) = gipa(NULL, "vkCreateInstance");
	VkInstance inst = NULL;
	if (pCreateInst(&ici, NULL, &inst) != VK_SUCCESS) { printf("  %-18s FAIL createInst\n", name); return 1; }

	VkResult (*pEnumPdev)(VkInstance, uint32_t *, VkPhysicalDevice *) = gipa(inst, "vkEnumeratePhysicalDevices");
	void (*pGetFeats)(VkPhysicalDevice, uint32_t *) = gipa(inst, "vkGetPhysicalDeviceFeatures");
	void (*pGetMP)(VkPhysicalDevice, MyMP *) = gipa(inst, "vkGetPhysicalDeviceMemoryProperties");
	VkResult (*pCreateDev)(VkPhysicalDevice, const void *, const void *, VkDevice *) = gipa(inst, "vkCreateDevice");
	PFN_vkGetDeviceProcAddr gdpa = gipa(inst, "vkGetDeviceProcAddr");

	uint32_t np = 4; VkPhysicalDevice pdevs[4];
	pEnumPdev(inst, &np, pdevs);
	VkPhysicalDevice pdev = pdevs[0];

	uint32_t avail[55] = {0}, en[55] = {0};
	pGetFeats(pdev, avail);
	if (cid == CASE_TESS) {
		if (!avail[5]) { printf("  %-18s SKIP tessellationShader=FALSE\n", name); return 0; }
		en[5] = VK_TRUE; /* tessellationShader */
	}
	if (cid == CASE_SSBO_STORE && avail[25]) {
		/* Enable on Lavapipe only if supported; on Maleoon avail[25] is FALSE so we test raw behavior */
		en[25] = VK_TRUE;
	}

	/* Vulkan 1.2 features struct (47 VkBool32; bufferDeviceAddress is index 38) */
	struct { uint32_t sType; void *pNext; uint32_t f[47]; } f12 = { 51, NULL, {0} };
	if (cid == CASE_BDA_LOAD || cid == CASE_BDA_STORE) f12.f[38] = VK_TRUE;

	MyMP mp; pGetMP(pdev, &mp);
	float prio = 1.0f;
	struct { uint32_t sType; const void *pNext; uint32_t fl, qfi, qc; const float *pP; } qci = { 2, NULL, 0, 0, 1, &prio };
	struct { uint32_t sType; const void *pNext; uint32_t fl, qc; const void *q; uint32_t lc; const void *l; uint32_t ec; const void *e; const void *f; }
		dci = { 3, (cid == CASE_BDA_LOAD || cid == CASE_BDA_STORE) ? &f12 : NULL, 0, 1, &qci, 0, NULL, 0, NULL, en };
	VkDevice dev = NULL;
	VkResult r = pCreateDev(pdev, &dci, NULL, &dev);
	if (r != VK_SUCCESS) { printf("  %-18s FAIL createDev=%d\n", name, r); return 1; }

	void (*pGetQ)(VkDevice, uint32_t, uint32_t, VkQueue *) = gdpa(dev, "vkGetDeviceQueue");
	VkResult (*pCreateImg)(VkDevice, const void *, const void *, VkImage *) = gdpa(dev, "vkCreateImage");
	void (*pGetIMR)(VkDevice, VkImage, MyMR *) = gdpa(dev, "vkGetImageMemoryRequirements");
	VkResult (*pBindIM)(VkDevice, VkImage, VkDeviceMemory, VkDeviceSize) = gdpa(dev, "vkBindImageMemory");
	VkResult (*pCreateIV)(VkDevice, const void *, const void *, VkImageView *) = gdpa(dev, "vkCreateImageView");
	VkResult (*pCreateBuf)(VkDevice, const void *, const void *, VkBuffer *) = gdpa(dev, "vkCreateBuffer");
	void (*pGetBMR)(VkDevice, VkBuffer, MyMR *) = gdpa(dev, "vkGetBufferMemoryRequirements");
	VkResult (*pBindBM)(VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize) = gdpa(dev, "vkBindBufferMemory");
	VkDeviceAddress (*pGetBDA)(VkDevice, const void *) = gdpa(dev, "vkGetBufferDeviceAddress");
	VkResult (*pAllocM)(VkDevice, const void *, const void *, VkDeviceMemory *) = gdpa(dev, "vkAllocateMemory");
	VkResult (*pMapM)(VkDevice, VkDeviceMemory, VkDeviceSize, VkDeviceSize, uint32_t, void **) = gdpa(dev, "vkMapMemory");
	VkResult (*pCreateRP)(VkDevice, const void *, const void *, VkRenderPass *) = gdpa(dev, "vkCreateRenderPass");
	VkResult (*pCreateFB)(VkDevice, const void *, const void *, VkFramebuffer *) = gdpa(dev, "vkCreateFramebuffer");
	VkResult (*pCreateSM)(VkDevice, const void *, const void *, VkShaderModule *) = gdpa(dev, "vkCreateShaderModule");
	VkResult (*pCreateDSL)(VkDevice, const void *, const void *, VkDescriptorSetLayout *) = gdpa(dev, "vkCreateDescriptorSetLayout");
	VkResult (*pCreateDP)(VkDevice, const void *, const void *, VkDescriptorPool *) = gdpa(dev, "vkCreateDescriptorPool");
	VkResult (*pAllocDS)(VkDevice, const void *, VkDescriptorSet *) = gdpa(dev, "vkAllocateDescriptorSets");
	void (*pUpdateDS)(VkDevice, uint32_t, const void *, uint32_t, const void *) = gdpa(dev, "vkUpdateDescriptorSets");
	VkResult (*pCreatePL)(VkDevice, const void *, const void *, VkPipelineLayout *) = gdpa(dev, "vkCreatePipelineLayout");
	VkResult (*pCreateGP)(VkDevice, VkPipelineCache, uint32_t, const void *, const void *, VkPipeline *) = gdpa(dev, "vkCreateGraphicsPipelines");
	VkResult (*pCreateCP)(VkDevice, const void *, const void *, VkCommandPool *) = gdpa(dev, "vkCreateCommandPool");
	VkResult (*pAllocCB)(VkDevice, const void *, VkCommandBuffer *) = gdpa(dev, "vkAllocateCommandBuffers");
	VkResult (*pBeginCB)(VkCommandBuffer, const void *) = gdpa(dev, "vkBeginCommandBuffer");
	VkResult (*pEndCB)(VkCommandBuffer) = gdpa(dev, "vkEndCommandBuffer");
	void (*pCmdBeginRP)(VkCommandBuffer, const void *, uint32_t) = gdpa(dev, "vkCmdBeginRenderPass");
	void (*pCmdEndRP)(VkCommandBuffer) = gdpa(dev, "vkCmdEndRenderPass");
	void (*pCmdBindPipe)(VkCommandBuffer, uint32_t, VkPipeline) = gdpa(dev, "vkCmdBindPipeline");
	void (*pCmdBindDS)(VkCommandBuffer, uint32_t, VkPipelineLayout, uint32_t, uint32_t, const VkDescriptorSet *, uint32_t, const uint32_t *) = gdpa(dev, "vkCmdBindDescriptorSets");
	void (*pCmdPushC)(VkCommandBuffer, VkPipelineLayout, uint32_t, uint32_t, uint32_t, const void *) = gdpa(dev, "vkCmdPushConstants");
	void (*pCmdDraw)(VkCommandBuffer, uint32_t, uint32_t, uint32_t, uint32_t) = gdpa(dev, "vkCmdDraw");
	void (*pCmdCopyI2B)(VkCommandBuffer, VkImage, uint32_t, VkBuffer, uint32_t, const void *) = gdpa(dev, "vkCmdCopyImageToBuffer");
	void (*pCmdBarrier)(VkCommandBuffer, uint32_t, uint32_t, uint32_t, uint32_t, const void *, uint32_t, const void *, uint32_t, const void *) = gdpa(dev, "vkCmdPipelineBarrier");
	VkResult (*pSubmit)(VkQueue, uint32_t, const void *, VkFence) = gdpa(dev, "vkQueueSubmit");
	VkResult (*pWaitIdle)(VkQueue) = gdpa(dev, "vkQueueWaitIdle");

	VkQueue q = NULL; pGetQ(dev, 0, 0, &q);

	/* 64x64 RGBA8 render target + staging readback buffer */
	struct { uint32_t sType; const void *pNext; uint32_t fl, ty, fmt, w, h, d, m, ly, s, ti, u, sh, qc; const uint32_t *qf; uint32_t il; }
		img_ci = { 14, NULL, 0, 1, 37, 64, 64, 1, 1, 1, 1, 0, 0x11, 0, 0, NULL, 0 };
	VkImage img = 0; pCreateImg(dev, &img_ci, NULL, &img);
	MyMR imr; pGetIMR(dev, img, &imr);
	int imt = find_mem(&mp, imr.bits, 1); if (imt < 0) imt = find_mem(&mp, imr.bits, 0);
	struct { uint32_t sType; const void *pNext; VkDeviceSize sz; uint32_t mt; } mai = { 5, NULL, imr.size, (uint32_t)imt };
	VkDeviceMemory imem = 0; pAllocM(dev, &mai, NULL, &imem);
	pBindIM(dev, img, imem, 0);

	struct { uint32_t sType; const void *pNext; uint32_t fl; VkImage im; uint32_t vt, fmt, c0, c1, c2, c3, asp, bm, lc, bl, lyr; }
		iv_ci = { 15, NULL, 0, img, 1, 37, 0, 0, 0, 0, 1, 0, 1, 0, 1 };
	VkImageView iv = 0; pCreateIV(dev, &iv_ci, NULL, &iv);

	struct { uint32_t sType; const void *pNext; uint32_t fl; VkDeviceSize sz; uint32_t u, sh, qc; const uint32_t *qf; }
		rb_ci = { 12, NULL, 0, 64 * 64 * 4, 0x2, 0, 0, NULL };
	VkBuffer rbuf = 0; pCreateBuf(dev, &rb_ci, NULL, &rbuf);
	MyMR rmr; pGetBMR(dev, rbuf, &rmr);
	int hmt = find_mem(&mp, rmr.bits, 6); if (hmt < 0) hmt = find_mem(&mp, rmr.bits, 2);
	mai.sz = rmr.size; mai.mt = (uint32_t)hmt;
	VkDeviceMemory rmem = 0; pAllocM(dev, &mai, NULL, &rmem);
	pBindBM(dev, rbuf, rmem, 0);

	/* Data buffer for BDA / SSBO tests (HOST_VISIBLE | HOST_COHERENT) */
	VkBuffer dbuf = 0; VkDeviceMemory dmem = 0; void *dmap = NULL; VkDeviceAddress bda = 0;
	if (cid != CASE_TESS) {
		uint32_t usage = 0x20 /* STORAGE_BUFFER */ | ((cid == CASE_BDA_LOAD || cid == CASE_BDA_STORE) ? 0x20000u /* SHADER_DEVICE_ADDRESS */ : 0u);
		rb_ci.sz = 256; rb_ci.u = usage;
		pCreateBuf(dev, &rb_ci, NULL, &dbuf);
		MyMR dmr; pGetBMR(dev, dbuf, &dmr);
		int dmt = find_mem(&mp, dmr.bits, 6); if (dmt < 0) dmt = find_mem(&mp, dmr.bits, 2);
		struct { uint32_t sType; const void *pNext; uint32_t flags; uint32_t mask; } mafi = { 1000060000, NULL, 2 /* DEVICE_ADDRESS_BIT */, 0 };
		struct { uint32_t sType; const void *pNext; VkDeviceSize sz; uint32_t mt; } dmai = {
			5, (cid == CASE_BDA_LOAD || cid == CASE_BDA_STORE) ? &mafi : NULL, dmr.size, (uint32_t)dmt
		};
		r = pAllocM(dev, &dmai, NULL, &dmem);
		if (r != VK_SUCCESS) { printf("  %-18s FAIL allocData=%d\n", name, r); return 2; }
		pBindBM(dev, dbuf, dmem, 0);
		pMapM(dev, dmem, 0, VK_WHOLE_SIZE, 0, &dmap);
		if (cid == CASE_BDA_LOAD) {
			float cols[12] = { 1,0,0,1,  0,1,0,1,  0,0,1,1 };
			memcpy(dmap, cols, sizeof(cols));
		} else {
			uint32_t init[8];
			for (int i = 0; i < 8; i++) init[i] = 0xdeadbeefu;
			memcpy(dmap, init, sizeof(init));
		}
		if (cid == CASE_BDA_LOAD || cid == CASE_BDA_STORE) {
			struct { uint32_t sType; const void *pNext; VkBuffer buf; } bdai = { 1000244001, NULL, dbuf };
			bda = pGetBDA(dev, &bdai);
		}
	}

	/* Render pass + FB */
	struct { uint32_t fl, fmt, smp, lo, so, slo, sso, il, flay; } att = { 0, 37, 1, 1, 0, 2, 1, 0, 6 };
	struct { uint32_t a, l; } ref = { 0, 2 };
	struct { uint32_t fl, bp, ic; const void *i; uint32_t cc; const void *c; const void *r; const void *d; uint32_t pc; const void *p; }
		sub = { 0, 0, 0, NULL, 1, &ref, NULL, NULL, 0, NULL };
	struct { uint32_t sType; const void *pNext; uint32_t fl, ac; const void *a; uint32_t sc; const void *s; uint32_t dc; const void *d; }
		rp_ci = { 38, NULL, 0, 1, &att, 1, &sub, 0, NULL };
	VkRenderPass rp = 0; pCreateRP(dev, &rp_ci, NULL, &rp);
	struct { uint32_t sType; const void *pNext; uint32_t fl; VkRenderPass rp; uint32_t ac; const VkImageView *a; uint32_t w, h, l; }
		fb_ci = { 37, NULL, 0, rp, 1, &iv, 64, 64, 1 };
	VkFramebuffer fb = 0; pCreateFB(dev, &fb_ci, NULL, &fb);

	/* Descriptor set / Push constant layout */
	VkDescriptorSetLayout dsl = 0; VkDescriptorPool dp = 0; VkDescriptorSet ds = 0;
	if (cid == CASE_SSBO_STORE) {
		struct { uint32_t bind, dt, cnt, stages; const void *samp; } b0 = { 0, 7 /* STORAGE_BUFFER */, 1, 0x1 /* VERTEX */, NULL };
		struct { uint32_t sType; const void *pNext; uint32_t fl, bc; const void *b; } dsl_ci = { 32, NULL, 0, 1, &b0 };
		pCreateDSL(dev, &dsl_ci, NULL, &dsl);
		struct { uint32_t dt, cnt; } psz = { 7, 1 };
		struct { uint32_t sType; const void *pNext; uint32_t fl, ms, pc; const void *ps; } dp_ci = { 33, NULL, 0, 1, 1, &psz };
		pCreateDP(dev, &dp_ci, NULL, &dp);
		struct { uint32_t sType; const void *pNext; VkDescriptorPool dp; uint32_t sc; const VkDescriptorSetLayout *l; } ds_ai = { 34, NULL, dp, 1, &dsl };
		pAllocDS(dev, &ds_ai, &ds);
		struct { VkBuffer buf; VkDeviceSize off, range; } dbi = { dbuf, 0, 256 };
		struct { uint32_t sType; const void *pNext; VkDescriptorSet ds; uint32_t db, da, dc, dt; const void *ii; const void *bi; const void *bv; }
			wds = { 35, NULL, ds, 0, 0, 1, 7, NULL, &dbi, NULL };
		pUpdateDS(dev, 1, &wds, 0, NULL);
	}

	struct { uint32_t stages, off, sz; } pcr = { 0x1 /* VERTEX */, 0, 8 };
	struct { uint32_t sType; const void *pNext; uint32_t fl, sc; const VkDescriptorSetLayout *s; uint32_t pc; const void *p; }
		pl_ci = { 30, NULL, 0, dsl ? 1u : 0u, dsl ? &dsl : NULL, (cid == CASE_BDA_LOAD || cid == CASE_BDA_STORE) ? 1u : 0u, &pcr };
	VkPipelineLayout pl = 0; pCreatePL(dev, &pl_ci, NULL, &pl);

	/* Build shaders */
	SpvBuf s_vs = {0}, s_tcs = {0}, s_tes = {0}, s_fs = {0};
	build_fs_passthrough(&s_fs);
	if (cid == CASE_TESS) { build_vs_fullscreen(&s_vs); build_tcs(&s_tcs); build_tes(&s_tes); }
	else if (cid == CASE_BDA_LOAD) build_vs_bda(&s_vs, 0);
	else if (cid == CASE_BDA_STORE) build_vs_bda(&s_vs, 1);
	else build_vs_ssbo_store(&s_vs);

	VkShaderModule sm_vs = 0, sm_tcs = 0, sm_tes = 0, sm_fs = 0;
	MySMCI smci = { 16, NULL, 0, s_vs.len * 4, s_vs.w };
	if ((r = pCreateSM(dev, &smci, NULL, &sm_vs)) != VK_SUCCESS) { printf("  %-18s FAIL createSM(VS)=%d\n", name, r); return 3; }
	smci.codeSize = s_fs.len * 4; smci.pCode = s_fs.w;
	if ((r = pCreateSM(dev, &smci, NULL, &sm_fs)) != VK_SUCCESS) { printf("  %-18s FAIL createSM(FS)=%d\n", name, r); return 3; }
	if (cid == CASE_TESS) {
		smci.codeSize = s_tcs.len * 4; smci.pCode = s_tcs.w;
		if ((r = pCreateSM(dev, &smci, NULL, &sm_tcs)) != VK_SUCCESS) { printf("  %-18s FAIL createSM(TCS)=%d\n", name, r); return 3; }
		smci.codeSize = s_tes.len * 4; smci.pCode = s_tes.w;
		if ((r = pCreateSM(dev, &smci, NULL, &sm_tes)) != VK_SUCCESS) { printf("  %-18s FAIL createSM(TES)=%d\n", name, r); return 3; }
	}

	MyStageCI stages[4]; uint32_t ns = 0;
	stages[ns++] = (MyStageCI){ 18, NULL, 0, 0x01, sm_vs, "main", NULL };
	if (cid == CASE_TESS) {
		stages[ns++] = (MyStageCI){ 18, NULL, 0, 0x02, sm_tcs, "main", NULL };
		stages[ns++] = (MyStageCI){ 18, NULL, 0, 0x04, sm_tes, "main", NULL };
	}
	stages[ns++] = (MyStageCI){ 18, NULL, 0, 0x10, sm_fs, "main", NULL };

	MyVICI vi = { 19, NULL, 0, 0, NULL, 0, NULL };
	MyIACI ia = { 20, NULL, 0, (cid == CASE_TESS) ? 10u /* PATCH_LIST */ : 3u /* TRIANGLE_LIST */, VK_FALSE };
	MyTessCI ts = { 21, NULL, 0, 3 };
	MyVP vp = { 0, 0, 64, 64, 0, 1 }; MyRect sc = { 0, 0, 64, 64 };
	MyVPCI vpci = { 22, NULL, 0, 1, &vp, 1, &sc };
	MyRastCI rast = { 23, NULL, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1.0f };
	MyMsaaCI msaa = { 24, NULL, 0, 1, 0, 0, NULL, 0, 0 };
	MyBAtt ba = { 0, 0, 0, 0, 0, 0, 0, 0xf };
	MyBlendCI cb = { 26, NULL, 0, 0, 0, 1, &ba, {0} };
	MyGPCI gpci = { 28, NULL, 0, ns, stages, &vi, &ia, (cid == CASE_TESS) ? &ts : NULL, &vpci, &rast, &msaa, NULL, &cb, NULL, pl, rp, 0, 0, -1 };

	struct timespec t0, t1;
	clock_gettime(CLOCK_MONOTONIC, &t0);
	VkPipeline pipe = 0;
	r = pCreateGP(dev, 0, 1, &gpci, NULL, &pipe);
	clock_gettime(CLOCK_MONOTONIC, &t1);
	double ms = (t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
	if (r != VK_SUCCESS || !pipe) {
		printf("  %-18s compile=%6.1fms  FAIL createGP=%d\n", name, ms, r);
		return 4;
	}

	/* Record & submit */
	struct { uint32_t sType; const void *pNext; uint32_t fl, qfi; } cp_ci = { 39, NULL, 0, 0 };
	VkCommandPool cp = 0; pCreateCP(dev, &cp_ci, NULL, &cp);
	struct { uint32_t sType; const void *pNext; VkCommandPool cp; uint32_t lv, cnt; } cb_ai = { 40, NULL, cp, 0, 1 };
	VkCommandBuffer cmd = NULL; pAllocCB(dev, &cb_ai, &cmd);
	struct { uint32_t sType; const void *pNext; uint32_t fl; const void *inh; } cb_bi = { 42, NULL, 1, NULL };
	pBeginCB(cmd, &cb_bi);

	float clear_c[4] = { 0.05f, 0.1f, 0.2f, 1.0f };
	struct { uint32_t sType; const void *pNext; VkRenderPass rp; VkFramebuffer fb; MyRect a; uint32_t cc; const void *cv; }
		rp_bi = { 43, NULL, rp, fb, {0, 0, 64, 64}, 1, clear_c };
	pCmdBeginRP(cmd, &rp_bi, 0);
	pCmdBindPipe(cmd, 0, pipe);
	if (ds) pCmdBindDS(cmd, 0, pl, 0, 1, &ds, 0, NULL);
	if (cid == CASE_BDA_LOAD || cid == CASE_BDA_STORE) pCmdPushC(cmd, pl, 0x1, 0, 8, &bda);
	pCmdDraw(cmd, 3, 1, 0, 0);
	pCmdEndRP(cmd);

	struct { uint64_t bo; uint32_t rl, ih, asp, mip, bl, ly; int32_t ox, oy, oz; uint32_t ew, eh, ed; }
		reg = { 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 64, 64, 1 };
	pCmdCopyI2B(cmd, img, 6, rbuf, 1, &reg);

	/* Full memory barrier -> HOST_READ */
	struct { uint32_t sType; const void *pNext; uint32_t sa, da; } mb = { 46, NULL, 0x1040 /* SHADER_WRITE|TRANSFER_WRITE */, 0x4000 /* HOST_READ */ };
	pCmdBarrier(cmd, 0x1008 /* VERTEX_SHADER|TRANSFER */, 0x4000 /* HOST */, 0, 1, &mb, 0, NULL, 0, NULL);
	pEndCB(cmd);

	struct { uint32_t sType; const void *pNext; uint32_t wc; const void *ws; const void *dm; uint32_t cbc; const VkCommandBuffer *cbs; uint32_t sc; const void *ss; }
		si = { 4, NULL, 0, NULL, NULL, 1, &cmd, 0, NULL };
	r = pSubmit(q, 1, &si, 0);
	if (r == VK_SUCCESS) r = pWaitIdle(q);

	unsigned char *rmap = NULL; pMapM(dev, rmem, 0, VK_WHOLE_SIZE, 0, (void **)&rmap);
	unsigned char px[4] = {0};
	if (rmap) memcpy(px, rmap + (32 * 64 + 32) * 4, 4);

	int ok = 0;
	if (cid == CASE_TESS) {
		ok = (r == VK_SUCCESS && px[0] > 30 && px[1] > 30 && px[2] > 30);
		printf("  %-18s compile=%6.1fms  px=(%3u,%3u,%3u,%3u)  %s\n",
			name, ms, px[0], px[1], px[2], px[3], ok ? "PASS" : "FAIL");
	} else if (cid == CASE_BDA_LOAD) {
		ok = (r == VK_SUCCESS && px[0] > 30 && px[1] > 30 && px[2] > 30);
		printf("  %-18s compile=%6.1fms  bda=0x%012lx  px=(%3u,%3u,%3u,%3u)  %s\n",
			name, ms, (unsigned long)bda, px[0], px[1], px[2], px[3], ok ? "PASS" : "FAIL");
	} else {
		uint32_t out[3] = {0};
		if (dmap) memcpy(out, dmap, sizeof(out));
		uint32_t base = (cid == CASE_BDA_STORE) ? 0x12340000u : 0x56780000u;
		ok = (r == VK_SUCCESS && out[0] == base && out[1] == base + 1 && out[2] == base + 2);
		printf("  %-18s compile=%6.1fms  px=(%3u,%3u,%3u,%3u)  buf=[0x%08x, 0x%08x, 0x%08x]  %s\n",
			name, ms, px[0], px[1], px[2], px[3], out[0], out[1], out[2], ok ? "PASS" : "FAIL/IGNORED");
	}

	spv_free(&s_vs); spv_free(&s_fs); spv_free(&s_tcs); spv_free(&s_tes);
	return ok ? 0 : 5;
}

int main(void) {
	static const struct { const char *name; enum CaseId cid; } tests[] = {
		{ "tess_tri_subdiv", CASE_TESS },
		{ "vs_bda_load",     CASE_BDA_LOAD },
		{ "vs_bda_store",    CASE_BDA_STORE },
		{ "vs_ssbo_store",   CASE_SSBO_STORE },
	};
	for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
		fflush(stdout);
		pid_t pid = fork();
		if (pid == 0) _exit(run_case(tests[i].name, tests[i].cid));
		int st = 0;
		waitpid(pid, &st, 0);
		if (WIFSIGNALED(st)) {
			printf("  %-18s CRASH signal=%d (%s)\n", tests[i].name, WTERMSIG(st), strsignal(WTERMSIG(st)));
		}
	}
	return 0;
}

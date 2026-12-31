/*
 * Vulkan 1.4 Core Conformance Suite for maleoon910-vkonvk
 * Exercises all promoted Vulkan 1.4 features on real Maleoon 910 hardware:
 *  1. Instance & PhysicalDevice API version >= 1.4.0
 *  2. VkPhysicalDeviceVulkan14Features / Properties + Subgroup Rotate bits
 *  3. vkMapMemory2 / vkUnmapMemory2
 *  4. vkGetDeviceImageSubresourceLayout
 *  5. VK_ATTACHMENT_LOAD_OP_NONE / STORE_OP_NONE (RenderPass + DynamicRendering)
 *  6. VK_INDEX_TYPE_UINT8 indexed draw
 *  7. vkCmdPushDescriptorSet (cumulative partial pushes), vkCmdPushDescriptorSet2,
 *     vkCmdPushConstants2, vkCmdBindDescriptorSets2
 *  8. vkCmdPushDescriptorSetWithTemplate & vkCmdPushDescriptorSetWithTemplate2
 *  9. SPIR-V VK_KHR_shader_expect_assume + VK_KHR_shader_float_controls2
 * 10. SPIR-V VK_KHR_shader_subgroup_rotate (unclustered, clustered, negative delta)
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <vulkan/vulkan.h>

#define CHECK(cond, msg, ...) do { \
   if (!(cond)) { \
      fprintf(stderr, "[FAIL] " msg "\n", ##__VA_ARGS__); \
      return 1; \
   } \
} while (0)

#define VK_CHECK(expr) do { \
   VkResult _r = (expr); \
   if (_r != VK_SUCCESS) { \
      fprintf(stderr, "[FAIL] %s returned %d (line %d)\n", #expr, _r, __LINE__); \
      return 1; \
   } \
} while (0)

struct spv_builder {
   uint32_t w[2048];
   uint32_t n;
};

static void spv_init(struct spv_builder *b, uint32_t ver, uint32_t bound)
{
   b->n = 0;
   b->w[b->n++] = 0x07230203u;
   b->w[b->n++] = ver;
   b->w[b->n++] = 0;
   b->w[b->n++] = bound;
   b->w[b->n++] = 0;
}

static void spv_op1(struct spv_builder *b, uint16_t op) { b->w[b->n++] = (1u << 16) | op; }
static void spv_op2(struct spv_builder *b, uint16_t op, uint32_t a) {
   b->w[b->n++] = (2u << 16) | op; b->w[b->n++] = a;
}
static void spv_op3(struct spv_builder *b, uint16_t op, uint32_t a, uint32_t c) {
   b->w[b->n++] = (3u << 16) | op; b->w[b->n++] = a; b->w[b->n++] = c;
}
static void spv_op4(struct spv_builder *b, uint16_t op, uint32_t a, uint32_t c, uint32_t d) {
   b->w[b->n++] = (4u << 16) | op; b->w[b->n++] = a; b->w[b->n++] = c; b->w[b->n++] = d;
}
static void spv_op5(struct spv_builder *b, uint16_t op, uint32_t a, uint32_t c, uint32_t d, uint32_t e) {
   b->w[b->n++] = (5u << 16) | op; b->w[b->n++] = a; b->w[b->n++] = c; b->w[b->n++] = d; b->w[b->n++] = e;
}
static void spv_op6(struct spv_builder *b, uint16_t op, uint32_t a, uint32_t c, uint32_t d, uint32_t e, uint32_t f) {
   b->w[b->n++] = (6u << 16) | op; b->w[b->n++] = a; b->w[b->n++] = c; b->w[b->n++] = d; b->w[b->n++] = e; b->w[b->n++] = f;
}
static void spv_op7(struct spv_builder *b, uint16_t op, uint32_t a, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g) {
   b->w[b->n++] = (7u << 16) | op; b->w[b->n++] = a; b->w[b->n++] = c; b->w[b->n++] = d; b->w[b->n++] = e; b->w[b->n++] = f; b->w[b->n++] = g;
}

static void spv_ext(struct spv_builder *b, const char *s)
{
   size_t len = strlen(s) + 1;
   size_t sw = (len + 3) / 4;
   b->w[b->n++] = ((uint32_t)(1 + sw) << 16) | 10 /* OpExtension */;
   uint8_t *dst = (uint8_t *)&b->w[b->n];
   memset(dst, 0, sw * 4);
   memcpy(dst, s, len);
   b->n += (uint32_t)sw;
}

static void spv_entry(struct spv_builder *b, uint32_t model, uint32_t fn,
                      const uint32_t *ifaces, uint32_t n_ifaces)
{
   /* "main\0" = 2 words */
   b->w[b->n++] = ((uint32_t)(5 + n_ifaces) << 16) | 15 /* OpEntryPoint */;
   b->w[b->n++] = model;
   b->w[b->n++] = fn;
   b->w[b->n++] = 0x6e69616du; /* "main" */
   b->w[b->n++] = 0x00000000u;
   for (uint32_t i = 0; i < n_ifaces; i++)
      b->w[b->n++] = ifaces[i];
}

static uint32_t find_mem_type(const VkPhysicalDeviceMemoryProperties *mp,
                              uint32_t bits, VkMemoryPropertyFlags req)
{
   for (uint32_t i = 0; i < mp->memoryTypeCount; i++)
      if ((bits & (1u << i)) && (mp->memoryTypes[i].propertyFlags & req) == req)
         return i;
   return 0;
}

static VkResult create_buf(VkDevice dev, const VkPhysicalDeviceMemoryProperties *mp,
                           VkDeviceSize sz, VkBufferUsageFlags usage,
                           VkBuffer *buf, VkDeviceMemory *mem)
{
   VkBufferCreateInfo bci = {
      .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
      .size = sz,
      .usage = usage,
   };
   VkResult r = vkCreateBuffer(dev, &bci, NULL, buf);
   if (r != VK_SUCCESS) return r;
   VkMemoryRequirements mr = {0};
   vkGetBufferMemoryRequirements(dev, *buf, &mr);
   VkMemoryAllocateInfo mai = {
      .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize = mr.size,
      .memoryTypeIndex = find_mem_type(mp, mr.memoryTypeBits,
         VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT),
   };
   r = vkAllocateMemory(dev, &mai, NULL, mem);
   if (r != VK_SUCCESS) return r;
   return vkBindBufferMemory(dev, *buf, *mem, 0);
}

/* Compute shader: out[gid] = in[gid] + pc.add_val
 * Set 0, Binding 0: SSBO inBuf (u32[])
 * Set 0, Binding 1: SSBO outBuf (u32[])
 * PushConstant: u32 add_val
 */
static void build_spv_add_pc(struct spv_builder *b)
{
   spv_init(b, 0x00010500u, 64);
   spv_op2(b, 17, 1); /* Cap Shader */
   spv_op3(b, 14, 0, 1); /* MemoryModel Logical GLSL450 */
   uint32_t ifaces[] = { 21, 22, 23, 24 };
   spv_entry(b, 5 /* GLCompute */, 2, ifaces, 4);
   spv_op6(b, 16, 2, 17 /* LocalSize */, 64, 1, 1);

   /* Decorations */
   spv_op4(b, 71, 21, 11 /* BuiltIn */, 28 /* GlobalInvocationId */);
   spv_op4(b, 71, 12, 6 /* ArrayStride */, 4);
   spv_op3(b, 71, 13, 2 /* Block */);
   spv_op5(b, 72, 13, 0, 35 /* Offset */, 0);
   spv_op4(b, 71, 22, 34 /* DescriptorSet */, 0);
   spv_op4(b, 71, 22, 33 /* Binding */, 0);
   spv_op4(b, 71, 23, 34 /* DescriptorSet */, 0);
   spv_op4(b, 71, 23, 33 /* Binding */, 1);
   spv_op3(b, 71, 15, 2 /* Block */);
   spv_op5(b, 72, 15, 0, 35 /* Offset */, 0);

   /* Types */
   spv_op2(b, 19, 1);           /* %1 = void */
   spv_op3(b, 33, 3, 1);        /* %3 = fn()->void */
   spv_op4(b, 21, 4, 32, 0);    /* %4 = u32 */
   spv_op4(b, 23, 5, 4, 3);     /* %5 = uvec3 */
   spv_op4(b, 32, 6, 1, 5);     /* %6 = ptr<Input, uvec3> */
   spv_op4(b, 32, 7, 1, 4);     /* %7 = ptr<Input, u32> */
   spv_op3(b, 29, 12, 4);       /* %12 = runtime_array<u32> */
   spv_op3(b, 30, 13, 12);      /* %13 = struct { u32[] } */
   spv_op4(b, 32, 14, 12 /* StorageBuffer */, 13);
   spv_op4(b, 32, 17, 12 /* StorageBuffer */, 4);
   spv_op3(b, 30, 15, 4);       /* %15 = struct { u32 } (PC) */
   spv_op4(b, 32, 16, 9 /* PushConstant */, 15);
   spv_op4(b, 32, 18, 9 /* PushConstant */, 4);
   spv_op4(b, 43, 4, 20, 0);    /* %20 = const u32 0 */

   /* Vars */
   spv_op4(b, 59, 6, 21, 1);    /* %21 = gl_GlobalInvocationID */
   spv_op4(b, 59, 14, 22, 12);  /* %22 = inBuf */
   spv_op4(b, 59, 14, 23, 12);  /* %23 = outBuf */
   spv_op4(b, 59, 16, 24, 9);   /* %24 = pc */

   /* main */
   spv_op5(b, 54, 1, 2, 0, 3);
   spv_op2(b, 248, 30);
   spv_op5(b, 65, 7, 31, 21, 20);      /* &gid.x */
   spv_op4(b, 61, 4, 32, 31);          /* gid */
   spv_op6(b, 65, 17, 33, 22, 20, 32); /* &in[gid] */
   spv_op4(b, 61, 4, 34, 33);          /* in_v */
   spv_op5(b, 65, 18, 35, 24, 20);     /* &pc.add_val */
   spv_op4(b, 61, 4, 36, 35);          /* add_v */
   spv_op5(b, 128 /* IAdd */, 4, 37, 34, 36);
   spv_op6(b, 65, 17, 38, 23, 20, 32); /* &out[gid] */
   spv_op3(b, 62, 38, 37);
   spv_op1(b, 253);
   spv_op1(b, 56);
}

/* Compute shader using VK_KHR_shader_expect_assume + VK_KHR_shader_float_controls2:
 *  - Capability ExpectAssumeKHR (5629), FloatControls2 (6029)
 *  - Extensions SPV_KHR_expect_assume, SPV_KHR_float_controls2
 *  - ExecutionMode FPFastMathDefault (6028) %f32 0x1
 *  - Decorate %fmul FPFastMathMode (40) 0x1
 *  - OpAssumeTrueKHR (gid < 64)
 *  - %e = OpExpectKHR %u32 %in_u %c42
 *  - out[gid] = float(e) * 2.5f + 1.0f
 */
static void build_spv_expect_fc2(struct spv_builder *b)
{
   spv_init(b, 0x00010600u, 80);
   spv_op2(b, 17, 1);    /* Cap Shader */
   spv_op2(b, 17, 5629); /* Cap ExpectAssumeKHR */
   spv_op2(b, 17, 6029); /* Cap FloatControls2 */
   spv_ext(b, "SPV_KHR_expect_assume");
   spv_ext(b, "SPV_KHR_float_controls2");
   spv_op3(b, 14, 0, 1);
   uint32_t ifaces[] = { 21, 22, 23 };
   spv_entry(b, 5, 2, ifaces, 3);
   spv_op6(b, 16, 2, 17 /* LocalSize */, 64, 1, 1);
   spv_op5(b, 16, 2, 6028 /* FPFastMathDefault */, 8 /* f32 */, 0x1 /* NotNaN */);

   spv_op4(b, 71, 21, 11, 28);
   spv_op4(b, 71, 12, 6, 4);
   spv_op3(b, 71, 13, 2);
   spv_op5(b, 72, 13, 0, 35, 0);
   spv_op4(b, 71, 15, 6, 4);
   spv_op3(b, 71, 16, 2);
   spv_op5(b, 72, 16, 0, 35, 0);
   spv_op4(b, 71, 22, 34, 0);
   spv_op4(b, 71, 22, 33, 0);
   spv_op4(b, 71, 23, 34, 0);
   spv_op4(b, 71, 23, 33, 1);
   spv_op4(b, 71, 41, 40 /* FPFastMathMode */, 0x1);

   spv_op2(b, 19, 1);        /* void */
   spv_op3(b, 33, 3, 1);     /* fn() */
   spv_op4(b, 21, 4, 32, 0); /* u32 */
   spv_op2(b, 20, 9);        /* bool */
   spv_op3(b, 22, 8, 32);    /* f32 */
   spv_op4(b, 23, 5, 4, 3);  /* uvec3 */
   spv_op4(b, 32, 6, 1, 5);
   spv_op4(b, 32, 7, 1, 4);
   spv_op3(b, 29, 12, 4);    /* u32[] */
   spv_op3(b, 30, 13, 12);
   spv_op4(b, 32, 14, 12, 13);
   spv_op4(b, 32, 17, 12, 4);
   spv_op3(b, 29, 15, 8);    /* f32[] */
   spv_op3(b, 30, 16, 15);
   spv_op4(b, 32, 18, 12, 16);
   spv_op4(b, 32, 19, 12, 8);

   spv_op4(b, 43, 4, 20, 0);
   spv_op4(b, 43, 4, 25, 64);
   spv_op4(b, 43, 4, 26, 42);
   uint32_t f25_bits, f10_bits;
   float f25 = 2.5f, f10 = 1.0f;
   memcpy(&f25_bits, &f25, 4);
   memcpy(&f10_bits, &f10, 4);
   spv_op4(b, 43, 8, 27, f25_bits);
   spv_op4(b, 43, 8, 28, f10_bits);

   spv_op4(b, 59, 6, 21, 1);
   spv_op4(b, 59, 14, 22, 12);
   spv_op4(b, 59, 18, 23, 12);

   spv_op5(b, 54, 1, 2, 0, 3);
   spv_op2(b, 248, 30);
   spv_op5(b, 65, 7, 31, 21, 20);
   spv_op4(b, 61, 4, 32, 31);          /* gid */
   spv_op5(b, 176 /* ULessThan */, 9, 33, 32, 25);
   spv_op2(b, 5630 /* OpAssumeTrueKHR */, 33);
   spv_op6(b, 65, 17, 34, 22, 20, 32);
   spv_op4(b, 61, 4, 35, 34);          /* in_u */
   spv_op5(b, 5631 /* OpExpectKHR */, 4, 36, 35, 26);
   spv_op4(b, 112 /* ConvertUToF */, 8, 40, 36);
   spv_op5(b, 133 /* FMul */, 8, 41, 40, 27);
   spv_op5(b, 129 /* FAdd */, 8, 42, 41, 28);
   spv_op6(b, 65, 19, 43, 23, 20, 32);
   spv_op3(b, 62, 43, 42);
   spv_op1(b, 253);
   spv_op1(b, 56);
}

/* Compute shader using VK_KHR_shader_subgroup_rotate:
 *  Outputs 4 u32s per invocation at out[gid*4 + 0..3]:
 *   [0] = SubgroupSize
 *   [1] = OpGroupNonUniformRotateKHR(Subgroup, lid, delta=1)             (unclustered)
 *   [2] = OpGroupNonUniformRotateKHR(Subgroup, lid, delta=1, cluster=4)  (clustered)
 *   [3] = OpGroupNonUniformRotateKHR(Subgroup, lid, delta=-1, cluster=4) (neg delta)
 */
static void build_spv_subgroup_rotate(struct spv_builder *b)
{
   spv_init(b, 0x00010600u, 80);
   spv_op2(b, 17, 1);    /* Cap Shader */
   spv_op2(b, 17, 61);   /* Cap GroupNonUniform */
   spv_op2(b, 17, 6026); /* Cap GroupNonUniformRotateKHR */
   spv_ext(b, "SPV_KHR_group_non_uniform_rotate");
   spv_op3(b, 14, 0, 1);
   uint32_t ifaces[] = { 21, 22, 23, 24 };
   spv_entry(b, 5, 2, ifaces, 4);
   spv_op6(b, 16, 2, 17 /* LocalSize */, 64, 1, 1);

   spv_op4(b, 71, 21, 11, 28 /* GlobalInvocationId */);
   spv_op4(b, 71, 22, 11, 41 /* SubgroupLocalInvocationId */);
   spv_op4(b, 71, 23, 11, 36 /* SubgroupSize */);
   spv_op4(b, 71, 12, 6, 4);
   spv_op3(b, 71, 13, 2);
   spv_op5(b, 72, 13, 0, 35, 0);
   spv_op4(b, 71, 24, 34, 0);
   spv_op4(b, 71, 24, 33, 0);

   spv_op2(b, 19, 1);
   spv_op3(b, 33, 3, 1);
   spv_op4(b, 21, 4, 32, 0); /* u32 */
   spv_op4(b, 23, 5, 4, 3);  /* uvec3 */
   spv_op4(b, 32, 6, 1, 5);
   spv_op4(b, 32, 7, 1, 4);
   spv_op3(b, 29, 12, 4);
   spv_op3(b, 30, 13, 12);
   spv_op4(b, 32, 14, 12, 13);
   spv_op4(b, 32, 17, 12, 4);

   spv_op4(b, 43, 4, 20, 0);           /* c0 */
   spv_op4(b, 43, 4, 25, 1);           /* c1 */
   spv_op4(b, 43, 4, 26, 2);           /* c2 */
   spv_op4(b, 43, 4, 27, 3);           /* c3 (Scope Subgroup = 3) */
   spv_op4(b, 43, 4, 28, 4);           /* c4 (clusterSize = 4) */
   spv_op4(b, 43, 4, 29, 0xffffffffu); /* c_neg1 (-1) */

   spv_op4(b, 59, 6, 21, 1);  /* gid */
   spv_op4(b, 59, 7, 22, 1);  /* lid */
   spv_op4(b, 59, 7, 23, 1);  /* sg_size */
   spv_op4(b, 59, 14, 24, 12);/* outBuf */

   spv_op5(b, 54, 1, 2, 0, 3);
   spv_op2(b, 248, 30);
   spv_op5(b, 65, 7, 31, 21, 20);
   spv_op4(b, 61, 4, 32, 31);          /* gid */
   spv_op4(b, 61, 4, 33, 22);          /* lid */
   spv_op4(b, 61, 4, 34, 23);          /* sg_size */

   spv_op6(b, 4431 /* RotateKHR */, 4, 35, 27, 33, 25);      /* unclustered delta=1 */
   spv_op7(b, 4431 /* RotateKHR */, 4, 36, 27, 33, 25, 28);  /* clustered=4 delta=1 */
   spv_op7(b, 4431 /* RotateKHR */, 4, 37, 27, 33, 29, 28);  /* clustered=4 delta=-1 */

   spv_op5(b, 132 /* IMul */, 4, 40, 32, 28); /* base = gid * 4 */
   spv_op6(b, 65, 17, 41, 24, 20, 40);
   spv_op3(b, 62, 41, 34); /* out[base+0] = sg_size */

   spv_op5(b, 128, 4, 42, 40, 25);
   spv_op6(b, 65, 17, 43, 24, 20, 42);
   spv_op3(b, 62, 43, 35); /* out[base+1] = uncl */

   spv_op5(b, 128, 4, 44, 40, 26);
   spv_op6(b, 65, 17, 45, 24, 20, 44);
   spv_op3(b, 62, 45, 36); /* out[base+2] = cl1 */

   spv_op5(b, 128, 4, 46, 40, 27);
   spv_op6(b, 65, 17, 47, 24, 20, 46);
   spv_op3(b, 62, 47, 37); /* out[base+3] = cl_neg1 */

   spv_op1(b, 253);
   spv_op1(b, 56);
}

/* Simple fullscreen-triangle VS (vec2 pos @ loc 0 -> gl_Position) */
static void build_spv_tri_vs(struct spv_builder *b)
{
   spv_init(b, 0x00010500u, 40);
   spv_op2(b, 17, 1);
   spv_op3(b, 14, 0, 1);
   uint32_t ifaces[] = { 12, 13 };
   spv_entry(b, 0 /* Vertex */, 2, ifaces, 2);

   spv_op4(b, 71, 12, 30 /* Location */, 0);
   spv_op4(b, 71, 13, 11 /* BuiltIn */, 0 /* Position */);

   spv_op2(b, 19, 1);
   spv_op3(b, 33, 3, 1);
   spv_op3(b, 22, 4, 32);    /* f32 */
   spv_op4(b, 23, 5, 4, 2);  /* vec2 */
   spv_op4(b, 23, 6, 4, 4);  /* vec4 */
   spv_op4(b, 32, 7, 1, 5);  /* ptr<Input, vec2> */
   spv_op4(b, 32, 8, 3, 6);  /* ptr<Output, vec4> */
   uint32_t f0_bits = 0, f1_bits = 0x3f800000u;
   spv_op4(b, 43, 4, 10, f0_bits);
   spv_op4(b, 43, 4, 11, f1_bits);

   spv_op4(b, 59, 7, 12, 1);
   spv_op4(b, 59, 8, 13, 3);

   spv_op5(b, 54, 1, 2, 0, 3);
   spv_op2(b, 248, 20);
   spv_op4(b, 61, 5, 21, 12);
   spv_op5(b, 81, 4, 22, 21, 0);
   spv_op5(b, 81, 4, 23, 21, 1);
   spv_op7(b, 80, 6, 24, 22, 23, 10, 11);
   spv_op3(b, 62, 13, 24);
   spv_op1(b, 253);
   spv_op1(b, 56);
}

/* Constant green FS (outColor = vec4(0, 1, 0, 1)) */
static void build_spv_green_fs(struct spv_builder *b)
{
   spv_init(b, 0x00010500u, 32);
   spv_op2(b, 17, 1);
   spv_op3(b, 14, 0, 1);
   uint32_t ifaces[] = { 12 };
   spv_entry(b, 4 /* Fragment */, 2, ifaces, 1);
   spv_op3(b, 16, 2, 7 /* OriginUpperLeft */);
   spv_op4(b, 71, 12, 30, 0);

   spv_op2(b, 19, 1);
   spv_op3(b, 33, 3, 1);
   spv_op3(b, 22, 4, 32);
   spv_op4(b, 23, 6, 4, 4);
   spv_op4(b, 32, 8, 3, 6);
   spv_op4(b, 43, 4, 10, 0);
   spv_op4(b, 43, 4, 11, 0x3f800000u);
   spv_op7(b, 44, 6, 13, 10, 11, 10, 11); /* vec4(0,1,0,1) */
   spv_op4(b, 59, 8, 12, 3);

   spv_op5(b, 54, 1, 2, 0, 3);
   spv_op2(b, 248, 20);
   spv_op3(b, 62, 12, 13);
   spv_op1(b, 253);
   spv_op1(b, 56);
}

static VkResult run_cb_sync(VkDevice dev, VkQueue q, VkCommandBuffer cb)
{
   (void)dev;
   VkSubmitInfo si = {
      .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
      .commandBufferCount = 1,
      .pCommandBuffers = &cb,
   };
   VkResult r = vkQueueSubmit(q, 1, &si, VK_NULL_HANDLE);
   if (r != VK_SUCCESS) return r;
   return vkQueueWaitIdle(q);
}

int main(void)
{
   /* 1. Instance version check */
   uint32_t inst_ver = 0;
   VK_CHECK(vkEnumerateInstanceVersion(&inst_ver));
   printf("[1/10] Instance version: %u.%u.%u\n",
          VK_API_VERSION_MAJOR(inst_ver), VK_API_VERSION_MINOR(inst_ver),
          VK_API_VERSION_PATCH(inst_ver));
   CHECK(inst_ver >= VK_API_VERSION_1_4, "Instance version < 1.4.0");

   VkApplicationInfo app = {
      .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
      .pApplicationName = "test_vk14_features",
      .apiVersion = VK_API_VERSION_1_4,
   };
   VkInstanceCreateInfo ici = {
      .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
      .pApplicationInfo = &app,
   };
   VkInstance inst = VK_NULL_HANDLE;
   VK_CHECK(vkCreateInstance(&ici, NULL, &inst));

   uint32_t pdev_cnt = 1;
   VkPhysicalDevice pdev = VK_NULL_HANDLE;
   VK_CHECK(vkEnumeratePhysicalDevices(inst, &pdev_cnt, &pdev));
   CHECK(pdev_cnt >= 1, "No physical device found");

   /* 2. PhysicalDevice 1.4 properties & features */
   VkPhysicalDeviceSubgroupProperties sg_props = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES,
   };
   VkPhysicalDeviceVulkan11Properties p11 = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_PROPERTIES,
      .pNext = &sg_props,
   };
   VkPhysicalDeviceVulkan14Properties p14 = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_PROPERTIES,
      .pNext = &p11,
   };
   VkPhysicalDeviceProperties2 props2 = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
      .pNext = &p14,
   };
   vkGetPhysicalDeviceProperties2(pdev, &props2);
   printf("[2/10] Device: %s, api=%u.%u.%u, maxPushDesc=%u, sgOps=0x%x\n",
          props2.properties.deviceName,
          VK_API_VERSION_MAJOR(props2.properties.apiVersion),
          VK_API_VERSION_MINOR(props2.properties.apiVersion),
          VK_API_VERSION_PATCH(props2.properties.apiVersion),
          p14.maxPushDescriptors, sg_props.supportedOperations);
   CHECK(props2.properties.apiVersion >= VK_API_VERSION_1_4, "Device apiVersion < 1.4.0");
   CHECK(p14.maxPushDescriptors >= 32, "maxPushDescriptors < 32");
   CHECK((sg_props.supportedOperations & VK_SUBGROUP_FEATURE_ROTATE_BIT) &&
         (sg_props.supportedOperations & VK_SUBGROUP_FEATURE_ROTATE_CLUSTERED_BIT),
         "SubgroupProperties missing ROTATE bits");
   CHECK((p11.subgroupSupportedOperations & VK_SUBGROUP_FEATURE_ROTATE_BIT) &&
         (p11.subgroupSupportedOperations & VK_SUBGROUP_FEATURE_ROTATE_CLUSTERED_BIT),
         "Vulkan11Properties missing ROTATE bits");

   VkPhysicalDeviceVulkan14Features f14 = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES,
   };
   VkPhysicalDeviceVulkan13Features f13 = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
      .pNext = &f14,
   };
   VkPhysicalDeviceFeatures2 feats2 = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
      .pNext = &f13,
   };
   vkGetPhysicalDeviceFeatures2(pdev, &feats2);
   CHECK(f14.pushDescriptor && f14.maintenance5 && f14.maintenance6 &&
         f14.indexTypeUint8 && f14.dynamicRenderingLocalRead &&
         f14.shaderExpectAssume && f14.shaderFloatControls2 &&
         f14.shaderSubgroupRotate && f14.shaderSubgroupRotateClustered &&
         f14.globalPriorityQuery && f14.vertexAttributeInstanceRateDivisor &&
         f14.bresenhamLines,
         "Mandatory Vulkan 1.4 features missing!");

   /* Create Vulkan 1.4 logical device */
   float prio = 1.0f;
   VkDeviceQueueCreateInfo qci = {
      .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
      .queueFamilyIndex = 0,
      .queueCount = 1,
      .pQueuePriorities = &prio,
   };
   VkDeviceCreateInfo dci = {
      .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
      .pNext = &f13,
      .queueCreateInfoCount = 1,
      .pQueueCreateInfos = &qci,
   };
   VkDevice dev = VK_NULL_HANDLE;
   VK_CHECK(vkCreateDevice(pdev, &dci, NULL, &dev));

   VkQueue q = VK_NULL_HANDLE;
   vkGetDeviceQueue(dev, 0, 0, &q);
   VkPhysicalDeviceMemoryProperties mp = {0};
   vkGetPhysicalDeviceMemoryProperties(pdev, &mp);

   /* Resolve Vulkan 1.4 core entrypoints directly via vkGetDeviceProcAddr */
   PFN_vkMapMemory2 pMapMemory2 = (PFN_vkMapMemory2)vkGetDeviceProcAddr(dev, "vkMapMemory2");
   PFN_vkUnmapMemory2 pUnmapMemory2 = (PFN_vkUnmapMemory2)vkGetDeviceProcAddr(dev, "vkUnmapMemory2");
   PFN_vkGetDeviceImageSubresourceLayout pGetDevImgLayout =
      (PFN_vkGetDeviceImageSubresourceLayout)vkGetDeviceProcAddr(dev, "vkGetDeviceImageSubresourceLayout");
   PFN_vkCmdPushDescriptorSet pCmdPushDS =
      (PFN_vkCmdPushDescriptorSet)vkGetDeviceProcAddr(dev, "vkCmdPushDescriptorSet");
   PFN_vkCmdPushDescriptorSet2 pCmdPushDS2 =
      (PFN_vkCmdPushDescriptorSet2)vkGetDeviceProcAddr(dev, "vkCmdPushDescriptorSet2");
   PFN_vkCmdPushDescriptorSetWithTemplate pCmdPushDSTmpl =
      (PFN_vkCmdPushDescriptorSetWithTemplate)vkGetDeviceProcAddr(dev, "vkCmdPushDescriptorSetWithTemplate");
   PFN_vkCmdPushDescriptorSetWithTemplate2 pCmdPushDSTmpl2 =
      (PFN_vkCmdPushDescriptorSetWithTemplate2)vkGetDeviceProcAddr(dev, "vkCmdPushDescriptorSetWithTemplate2");
   PFN_vkCmdBindDescriptorSets2 pCmdBindDS2 =
      (PFN_vkCmdBindDescriptorSets2)vkGetDeviceProcAddr(dev, "vkCmdBindDescriptorSets2");
   PFN_vkCmdPushConstants2 pCmdPushConst2 =
      (PFN_vkCmdPushConstants2)vkGetDeviceProcAddr(dev, "vkCmdPushConstants2");
   PFN_vkCmdBeginRendering pCmdBeginRendering =
      (PFN_vkCmdBeginRendering)vkGetDeviceProcAddr(dev, "vkCmdBeginRendering");
   PFN_vkCmdEndRendering pCmdEndRendering =
      (PFN_vkCmdEndRendering)vkGetDeviceProcAddr(dev, "vkCmdEndRendering");
   CHECK(pMapMemory2 && pUnmapMemory2 && pGetDevImgLayout &&
         pCmdPushDS && pCmdPushDS2 && pCmdPushDSTmpl && pCmdPushDSTmpl2 &&
         pCmdBindDS2 && pCmdPushConst2 && pCmdBeginRendering && pCmdEndRendering,
         "Failed to resolve one or more Vulkan 1.4 core entrypoints");

   VkCommandPoolCreateInfo cpci = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
      .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
      .queueFamilyIndex = 0,
   };
   VkCommandPool cpool = VK_NULL_HANDLE;
   VK_CHECK(vkCreateCommandPool(dev, &cpci, NULL, &cpool));
   VkCommandBufferAllocateInfo cbai = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool = cpool,
      .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1,
   };
   VkCommandBuffer cb = VK_NULL_HANDLE;
   VK_CHECK(vkAllocateCommandBuffers(dev, &cbai, &cb));

   /* 3. vkMapMemory2 / vkUnmapMemory2 */
   {
      VkBuffer buf = VK_NULL_HANDLE;
      VkDeviceMemory mem = VK_NULL_HANDLE;
      VK_CHECK(create_buf(dev, &mp, 4096, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &buf, &mem));
      void *ptr = NULL;
      VkMemoryMapInfo mi = {
         .sType = VK_STRUCTURE_TYPE_MEMORY_MAP_INFO,
         .memory = mem,
         .offset = 0,
         .size = 4096,
      };
      VK_CHECK(pMapMemory2(dev, &mi, &ptr));
      CHECK(ptr != NULL, "vkMapMemory2 returned NULL");
      ((uint32_t *)ptr)[0] = 0x14c0ffeeu;
      ((uint32_t *)ptr)[1] = 0xdeadbeefu;
      VkMemoryUnmapInfo umi = {
         .sType = VK_STRUCTURE_TYPE_MEMORY_UNMAP_INFO,
         .memory = mem,
      };
      VK_CHECK(pUnmapMemory2(dev, &umi));
      ptr = NULL;
      VK_CHECK(pMapMemory2(dev, &mi, &ptr));
      CHECK(((uint32_t *)ptr)[0] == 0x14c0ffeeu && ((uint32_t *)ptr)[1] == 0xdeadbeefu,
            "vkMapMemory2 data mismatch");
      VK_CHECK(pUnmapMemory2(dev, &umi));
      vkDestroyBuffer(dev, buf, NULL);
      vkFreeMemory(dev, mem, NULL);
      printf("[3/10] vkMapMemory2 / vkUnmapMemory2 PASS\n");
   }

   /* 4. vkGetDeviceImageSubresourceLayout */
   {
      VkImageCreateInfo img_ci = {
         .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
         .imageType = VK_IMAGE_TYPE_2D,
         .format = VK_FORMAT_R8G8B8A8_UNORM,
         .extent = { 64, 32, 1 },
         .mipLevels = 1,
         .arrayLayers = 1,
         .samples = VK_SAMPLE_COUNT_1_BIT,
         .tiling = VK_IMAGE_TILING_LINEAR,
         .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
      };
      VkImageSubresource2 sub2 = {
         .sType = VK_STRUCTURE_TYPE_IMAGE_SUBRESOURCE_2,
         .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0 },
      };
      VkDeviceImageSubresourceInfo dsi = {
         .sType = VK_STRUCTURE_TYPE_DEVICE_IMAGE_SUBRESOURCE_INFO,
         .pCreateInfo = &img_ci,
         .pSubresource = &sub2,
      };
      VkSubresourceLayout2 lay2 = {
         .sType = VK_STRUCTURE_TYPE_SUBRESOURCE_LAYOUT_2,
      };
      pGetDevImgLayout(dev, &dsi, &lay2);
      printf("[4/10] vkGetDeviceImageSubresourceLayout: rowPitch=%llu size=%llu PASS\n",
             (unsigned long long)lay2.subresourceLayout.rowPitch,
             (unsigned long long)lay2.subresourceLayout.size);
      CHECK(lay2.subresourceLayout.rowPitch >= 256 && lay2.subresourceLayout.size >= 64 * 32 * 4,
            "vkGetDeviceImageSubresourceLayout returned invalid layout");
   }

   /* 5 & 6. LOAD_OP_NONE / STORE_OP_NONE + VK_INDEX_TYPE_UINT8 indexed draw */
   {
      const uint32_t W = 32, H = 32;
      VkImageCreateInfo img_ci = {
         .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
         .imageType = VK_IMAGE_TYPE_2D,
         .format = VK_FORMAT_R8G8B8A8_UNORM,
         .extent = { W, H, 1 },
         .mipLevels = 1,
         .arrayLayers = 1,
         .samples = VK_SAMPLE_COUNT_1_BIT,
         .tiling = VK_IMAGE_TILING_OPTIMAL,
         .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                  VK_IMAGE_USAGE_TRANSFER_DST_BIT,
      };
      VkImage img = VK_NULL_HANDLE;
      VK_CHECK(vkCreateImage(dev, &img_ci, NULL, &img));
      VkMemoryRequirements mr = {0};
      vkGetImageMemoryRequirements(dev, img, &mr);
      VkMemoryAllocateInfo mai = {
         .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
         .allocationSize = mr.size,
         .memoryTypeIndex = find_mem_type(&mp, mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT),
      };
      VkDeviceMemory img_mem = VK_NULL_HANDLE;
      VK_CHECK(vkAllocateMemory(dev, &mai, NULL, &img_mem));
      VK_CHECK(vkBindImageMemory(dev, img, img_mem, 0));

      VkImageViewCreateInfo ivci = {
         .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
         .image = img,
         .viewType = VK_IMAGE_VIEW_TYPE_2D,
         .format = VK_FORMAT_R8G8B8A8_UNORM,
         .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 },
      };
      VkImageView view = VK_NULL_HANDLE;
      VK_CHECK(vkCreateImageView(dev, &ivci, NULL, &view));

      /* Classic RenderPass with LOAD_OP_NONE / STORE_OP_NONE */
      VkAttachmentDescription att = {
         .format = VK_FORMAT_R8G8B8A8_UNORM,
         .samples = VK_SAMPLE_COUNT_1_BIT,
         .loadOp = VK_ATTACHMENT_LOAD_OP_NONE,
         .storeOp = VK_ATTACHMENT_STORE_OP_NONE,
         .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_NONE,
         .stencilStoreOp = VK_ATTACHMENT_STORE_OP_NONE,
         .initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
         .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
      };
      VkAttachmentReference cref = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
      VkSubpassDescription sp = {
         .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
         .colorAttachmentCount = 1,
         .pColorAttachments = &cref,
      };
      VkRenderPassCreateInfo rpci = {
         .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
         .attachmentCount = 1,
         .pAttachments = &att,
         .subpassCount = 1,
         .pSubpasses = &sp,
      };
      VkRenderPass rp_none = VK_NULL_HANDLE;
      VK_CHECK(vkCreateRenderPass(dev, &rpci, NULL, &rp_none));
      VkFramebufferCreateInfo fbci = {
         .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
         .renderPass = rp_none,
         .attachmentCount = 1,
         .pAttachments = &view,
         .width = W, .height = H, .layers = 1,
      };
      VkFramebuffer fb_none = VK_NULL_HANDLE;
      VK_CHECK(vkCreateFramebuffer(dev, &fbci, NULL, &fb_none));

      /* Readback buffer */
      VkBuffer rb_buf = VK_NULL_HANDLE;
      VkDeviceMemory rb_mem = VK_NULL_HANDLE;
      VK_CHECK(create_buf(dev, &mp, W * H * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, &rb_buf, &rb_mem));

      /* Clear image to (0x11, 0x22, 0x33, 0x44), then run BOTH classic RP & DynamicRendering with LOAD/STORE_OP_NONE */
      VkCommandBufferBeginInfo bi = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
      VK_CHECK(vkBeginCommandBuffer(cb, &bi));
      VkImageMemoryBarrier imb = {
         .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
         .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
         .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
         .image = img,
         .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 },
         .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
      };
      vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                           0, 0, NULL, 0, NULL, 1, &imb);
      VkClearColorValue cc = { .float32 = { 0x11 / 255.0f, 0x22 / 255.0f, 0x33 / 255.0f, 0x44 / 255.0f } };
      VkImageSubresourceRange rng = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
      vkCmdClearColorImage(cb, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &cc, 1, &rng);

      imb.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
      imb.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
      imb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
      imb.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
      vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                           0, 0, NULL, 0, NULL, 1, &imb);

      VkRenderPassBeginInfo rpbi = {
         .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
         .renderPass = rp_none,
         .framebuffer = fb_none,
         .renderArea = { {0, 0}, {W, H} },
      };
      vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
      vkCmdEndRenderPass(cb);

      VkRenderingAttachmentInfo dyn_att = {
         .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
         .imageView = view,
         .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
         .loadOp = VK_ATTACHMENT_LOAD_OP_NONE,
         .storeOp = VK_ATTACHMENT_STORE_OP_NONE,
      };
      VkRenderingInfo ri = {
         .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
         .renderArea = { {0, 0}, {W, H} },
         .layerCount = 1,
         .colorAttachmentCount = 1,
         .pColorAttachments = &dyn_att,
      };
      pCmdBeginRendering(cb, &ri);
      pCmdEndRendering(cb);

      imb.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
      imb.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
      imb.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
      imb.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
      vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                           0, 0, NULL, 0, NULL, 1, &imb);
      VkBufferImageCopy bic = {
         .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
         .imageExtent = { W, H, 1 },
      };
      vkCmdCopyImageToBuffer(cb, img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb_buf, 1, &bic);
      VK_CHECK(vkEndCommandBuffer(cb));
      VK_CHECK(run_cb_sync(dev, q, cb));

      uint8_t *px = NULL;
      VK_CHECK(vkMapMemory(dev, rb_mem, 0, W * H * 4, 0, (void **)&px));
      CHECK(abs((int)px[0] - 0x11) <= 1 && abs((int)px[1] - 0x22) <= 1 &&
            abs((int)px[2] - 0x33) <= 1 && abs((int)px[3] - 0x44) <= 1,
            "LOAD_OP_NONE/STORE_OP_NONE corrupted pixel: (%02x,%02x,%02x,%02x)",
            px[0], px[1], px[2], px[3]);
      vkUnmapMemory(dev, rb_mem);
      printf("[5/10] VK_ATTACHMENT_LOAD_OP_NONE / STORE_OP_NONE (RP + DynRender) PASS\n");

      /* 6. VK_INDEX_TYPE_UINT8 indexed draw */
      struct spv_builder vs_spv, fs_spv;
      build_spv_tri_vs(&vs_spv);
      build_spv_green_fs(&fs_spv);
      VkShaderModule vs_mod = VK_NULL_HANDLE, fs_mod = VK_NULL_HANDLE;
      VkShaderModuleCreateInfo smci = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
      smci.codeSize = vs_spv.n * 4; smci.pCode = vs_spv.w;
      VK_CHECK(vkCreateShaderModule(dev, &smci, NULL, &vs_mod));
      smci.codeSize = fs_spv.n * 4; smci.pCode = fs_spv.w;
      VK_CHECK(vkCreateShaderModule(dev, &smci, NULL, &fs_mod));

      VkPipelineLayoutCreateInfo plci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
      VkPipelineLayout gfx_pl = VK_NULL_HANDLE;
      VK_CHECK(vkCreatePipelineLayout(dev, &plci, NULL, &gfx_pl));

      VkFormat col_fmt = VK_FORMAT_R8G8B8A8_UNORM;
      VkPipelineRenderingCreateInfo prci = {
         .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
         .colorAttachmentCount = 1,
         .pColorAttachmentFormats = &col_fmt,
      };
      VkPipelineShaderStageCreateInfo stages[2] = {
         { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = vs_mod, .pName = "main" },
         { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fs_mod, .pName = "main" },
      };
      VkVertexInputBindingDescription vbd = { 0, 8, VK_VERTEX_INPUT_RATE_VERTEX };
      VkVertexInputAttributeDescription vad = { 0, 0, VK_FORMAT_R32G32_SFLOAT, 0 };
      VkPipelineVertexInputStateCreateInfo vi = {
         .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
         .vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &vbd,
         .vertexAttributeDescriptionCount = 1, .pVertexAttributeDescriptions = &vad,
      };
      VkPipelineInputAssemblyStateCreateInfo ia = {
         .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
         .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
      };
      VkViewport vp = { 0, 0, (float)W, (float)H, 0.0f, 1.0f };
      VkRect2D sc = { {0, 0}, {W, H} };
      VkPipelineViewportStateCreateInfo vps = {
         .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
         .viewportCount = 1, .pViewports = &vp, .scissorCount = 1, .pScissors = &sc,
      };
      VkPipelineRasterizationStateCreateInfo rs = {
         .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
         .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE,
         .lineWidth = 1.0f,
      };
      VkPipelineMultisampleStateCreateInfo ms = {
         .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
         .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
      };
      VkPipelineColorBlendAttachmentState cba = { .colorWriteMask = 0xf };
      VkPipelineColorBlendStateCreateInfo cbs = {
         .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
         .attachmentCount = 1, .pAttachments = &cba,
      };
      VkGraphicsPipelineCreateInfo gpci = {
         .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
         .pNext = &prci,
         .stageCount = 2, .pStages = stages,
         .pVertexInputState = &vi, .pInputAssemblyState = &ia,
         .pViewportState = &vps, .pRasterizationState = &rs,
         .pMultisampleState = &ms, .pColorBlendState = &cbs,
         .layout = gfx_pl,
      };
      VkPipeline gfx_pipe = VK_NULL_HANDLE;
      VK_CHECK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &gpci, NULL, &gfx_pipe));

      /* VBO + uint8 IBO */
      VkBuffer vbo = VK_NULL_HANDLE, ibo = VK_NULL_HANDLE;
      VkDeviceMemory vbo_mem = VK_NULL_HANDLE, ibo_mem = VK_NULL_HANDLE;
      VK_CHECK(create_buf(dev, &mp, 256, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, &vbo, &vbo_mem));
      VK_CHECK(create_buf(dev, &mp, 64, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, &ibo, &ibo_mem));
      float verts[6] = { -1.0f, -1.0f, 3.0f, -1.0f, -1.0f, 3.0f };
      uint8_t idxs[3] = { 0, 1, 2 };
      void *p = NULL;
      VK_CHECK(vkMapMemory(dev, vbo_mem, 0, sizeof(verts), 0, &p));
      memcpy(p, verts, sizeof(verts));
      vkUnmapMemory(dev, vbo_mem);
      VK_CHECK(vkMapMemory(dev, ibo_mem, 0, sizeof(idxs), 0, &p));
      memcpy(p, idxs, sizeof(idxs));
      vkUnmapMemory(dev, ibo_mem);

      VK_CHECK(vkBeginCommandBuffer(cb, &bi));
      imb.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
      imb.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
      imb.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
      imb.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
      vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                           0, 0, NULL, 0, NULL, 1, &imb);
      dyn_att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
      dyn_att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
      dyn_att.clearValue.color.float32[0] = 1.0f; /* red clear */
      dyn_att.clearValue.color.float32[1] = 0.0f;
      dyn_att.clearValue.color.float32[2] = 0.0f;
      dyn_att.clearValue.color.float32[3] = 1.0f;
      pCmdBeginRendering(cb, &ri);
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, gfx_pipe);
      VkDeviceSize voff = 0;
      vkCmdBindVertexBuffers(cb, 0, 1, &vbo, &voff);
      vkCmdBindIndexBuffer(cb, ibo, 0, VK_INDEX_TYPE_UINT8);
      vkCmdDrawIndexed(cb, 3, 1, 0, 0, 0);
      pCmdEndRendering(cb);
      imb.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
      imb.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
      imb.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
      imb.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
      vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                           0, 0, NULL, 0, NULL, 1, &imb);
      vkCmdCopyImageToBuffer(cb, img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb_buf, 1, &bic);
      VK_CHECK(vkEndCommandBuffer(cb));
      VK_CHECK(run_cb_sync(dev, q, cb));

      VK_CHECK(vkMapMemory(dev, rb_mem, 0, W * H * 4, 0, (void **)&px));
      CHECK(px[0] == 0 && px[1] == 255 && px[2] == 0 && px[3] == 255,
            "VK_INDEX_TYPE_UINT8 draw failed: got (%u,%u,%u,%u)", px[0], px[1], px[2], px[3]);
      vkUnmapMemory(dev, rb_mem);
      printf("[6/10] VK_INDEX_TYPE_UINT8 indexed draw PASS\n");

      vkDestroyBuffer(dev, vbo, NULL); vkFreeMemory(dev, vbo_mem, NULL);
      vkDestroyBuffer(dev, ibo, NULL); vkFreeMemory(dev, ibo_mem, NULL);
      vkDestroyPipeline(dev, gfx_pipe, NULL);
      vkDestroyPipelineLayout(dev, gfx_pl, NULL);
      vkDestroyShaderModule(dev, vs_mod, NULL);
      vkDestroyShaderModule(dev, fs_mod, NULL);
      vkDestroyBuffer(dev, rb_buf, NULL); vkFreeMemory(dev, rb_mem, NULL);
      vkDestroyFramebuffer(dev, fb_none, NULL);
      vkDestroyRenderPass(dev, rp_none, NULL);
      vkDestroyImageView(dev, view, NULL);
      vkDestroyImage(dev, img, NULL); vkFreeMemory(dev, img_mem, NULL);
   }

   /* 7 & 8. Push Descriptors (direct + cumulative partial + 2 + template + template2) & maint6 */
   {
      struct spv_builder cs_spv;
      build_spv_add_pc(&cs_spv);
      VkShaderModule cs_mod = VK_NULL_HANDLE;
      VkShaderModuleCreateInfo smci = {
         .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
         .codeSize = cs_spv.n * 4, .pCode = cs_spv.w,
      };
      VK_CHECK(vkCreateShaderModule(dev, &smci, NULL, &cs_mod));

      VkDescriptorSetLayoutBinding bindings[2] = {
         { 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
         { 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
      };
      VkDescriptorSetLayoutCreateInfo push_dsl_ci = {
         .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
         .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
         .bindingCount = 2, .pBindings = bindings,
      };
      VkDescriptorSetLayout push_dsl = VK_NULL_HANDLE;
      VK_CHECK(vkCreateDescriptorSetLayout(dev, &push_dsl_ci, NULL, &push_dsl));

      VkPushConstantRange pcr = { VK_SHADER_STAGE_COMPUTE_BIT, 0, 4 };
      VkPipelineLayoutCreateInfo plci = {
         .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
         .setLayoutCount = 1, .pSetLayouts = &push_dsl,
         .pushConstantRangeCount = 1, .pPushConstantRanges = &pcr,
      };
      VkPipelineLayout pl = VK_NULL_HANDLE;
      VK_CHECK(vkCreatePipelineLayout(dev, &plci, NULL, &pl));

      VkComputePipelineCreateInfo cp_ci = {
         .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
         .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                    .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = cs_mod, .pName = "main" },
         .layout = pl,
      };
      VkPipeline pipe = VK_NULL_HANDLE;
      VK_CHECK(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cp_ci, NULL, &pipe));

      VkBuffer in_buf, out_buf;
      VkDeviceMemory in_mem, out_mem;
      VK_CHECK(create_buf(dev, &mp, 64 * 4, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &in_buf, &in_mem));
      VK_CHECK(create_buf(dev, &mp, 64 * 4, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &out_buf, &out_mem));
      uint32_t *ip = NULL, *op = NULL;
      VK_CHECK(vkMapMemory(dev, in_mem, 0, 64 * 4, 0, (void **)&ip));
      for (uint32_t i = 0; i < 64; i++) ip[i] = 100 + i;
      vkUnmapMemory(dev, in_mem);

      VkDescriptorBufferInfo bi_in = { in_buf, 0, 64 * 4 };
      VkDescriptorBufferInfo bi_out = { out_buf, 0, 64 * 4 };
      VkWriteDescriptorSet w0 = {
         .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
         .dstBinding = 0, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &bi_in,
      };
      VkWriteDescriptorSet w1 = {
         .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
         .dstBinding = 1, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &bi_out,
      };

      /* Test 7: cumulative partial push (w0 via CmdPushDescriptorSet, w1 via CmdPushDescriptorSet2) + CmdPushConstants2 */
      uint32_t add_val = 77;
      VkCommandBufferBeginInfo bi = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
      VK_CHECK(vkBeginCommandBuffer(cb, &bi));
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipe);
      pCmdPushDS(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &w0);
      VkPushDescriptorSetInfo pdsi2 = {
         .sType = VK_STRUCTURE_TYPE_PUSH_DESCRIPTOR_SET_INFO,
         .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
         .layout = pl, .set = 0,
         .descriptorWriteCount = 1, .pDescriptorWrites = &w1,
      };
      pCmdPushDS2(cb, &pdsi2);
      VkPushConstantsInfo pci2 = {
         .sType = VK_STRUCTURE_TYPE_PUSH_CONSTANTS_INFO,
         .layout = pl, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
         .offset = 0, .size = 4, .pValues = &add_val,
      };
      pCmdPushConst2(cb, &pci2);
      vkCmdDispatch(cb, 1, 1, 1);
      VK_CHECK(vkEndCommandBuffer(cb));
      VK_CHECK(run_cb_sync(dev, q, cb));

      VK_CHECK(vkMapMemory(dev, out_mem, 0, 64 * 4, 0, (void **)&op));
      for (uint32_t i = 0; i < 64; i++)
         CHECK(op[i] == 100 + i + 77, "PushDS/maint6 mismatch at %u: got %u expect %u", i, op[i], 100 + i + 77);
      memset(op, 0, 64 * 4);
      vkUnmapMemory(dev, out_mem);
      printf("[7/10] vkCmdPushDescriptorSet (cumulative) + PushDS2 + PushConstants2 PASS\n");

      /* Test 8: PushDescriptorSetWithTemplate & WithTemplate2 */
      struct { VkDescriptorBufferInfo b0; VkDescriptorBufferInfo b1; } tmpl_data = { bi_in, bi_out };
      VkDescriptorUpdateTemplateEntry entries[2] = {
         { 0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 0, sizeof(VkDescriptorBufferInfo) },
         { 1, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, sizeof(VkDescriptorBufferInfo), sizeof(VkDescriptorBufferInfo) },
      };
      VkDescriptorUpdateTemplateCreateInfo tci = {
         .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_UPDATE_TEMPLATE_CREATE_INFO,
         .descriptorUpdateEntryCount = 2, .pDescriptorUpdateEntries = entries,
         .templateType = VK_DESCRIPTOR_UPDATE_TEMPLATE_TYPE_PUSH_DESCRIPTORS,
         .pipelineBindPoint = VK_PIPELINE_BIND_POINT_COMPUTE,
         .pipelineLayout = pl, .set = 0,
      };
      VkDescriptorUpdateTemplate tmpl = VK_NULL_HANDLE;
      VK_CHECK(vkCreateDescriptorUpdateTemplate(dev, &tci, NULL, &tmpl));

      add_val = 200;
      VK_CHECK(vkBeginCommandBuffer(cb, &bi));
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipe);
      pCmdPushDSTmpl(cb, tmpl, pl, 0, &tmpl_data);
      pCmdPushConst2(cb, &pci2);
      vkCmdDispatch(cb, 1, 1, 1);
      VK_CHECK(vkEndCommandBuffer(cb));
      VK_CHECK(run_cb_sync(dev, q, cb));

      VK_CHECK(vkMapMemory(dev, out_mem, 0, 64 * 4, 0, (void **)&op));
      for (uint32_t i = 0; i < 64; i++)
         CHECK(op[i] == 100 + i + 200, "PushDSTmpl mismatch at %u: got %u", i, op[i]);
      memset(op, 0, 64 * 4);
      vkUnmapMemory(dev, out_mem);

      add_val = 333;
      VK_CHECK(vkBeginCommandBuffer(cb, &bi));
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipe);
      VkPushDescriptorSetWithTemplateInfo pti2 = {
         .sType = VK_STRUCTURE_TYPE_PUSH_DESCRIPTOR_SET_WITH_TEMPLATE_INFO,
         .descriptorUpdateTemplate = tmpl, .layout = pl, .set = 0, .pData = &tmpl_data,
      };
      pCmdPushDSTmpl2(cb, &pti2);
      pCmdPushConst2(cb, &pci2);
      vkCmdDispatch(cb, 1, 1, 1);
      VK_CHECK(vkEndCommandBuffer(cb));
      VK_CHECK(run_cb_sync(dev, q, cb));

      VK_CHECK(vkMapMemory(dev, out_mem, 0, 64 * 4, 0, (void **)&op));
      for (uint32_t i = 0; i < 64; i++)
         CHECK(op[i] == 100 + i + 333, "PushDSTmpl2 mismatch at %u: got %u", i, op[i]);
      vkUnmapMemory(dev, out_mem);
      printf("[8/10] vkCmdPushDescriptorSetWithTemplate & WithTemplate2 PASS\n");

      vkDestroyDescriptorUpdateTemplate(dev, tmpl, NULL);
      vkDestroyPipeline(dev, pipe, NULL);
      vkDestroyPipelineLayout(dev, pl, NULL);
      vkDestroyDescriptorSetLayout(dev, push_dsl, NULL);
      vkDestroyShaderModule(dev, cs_mod, NULL);
      vkDestroyBuffer(dev, in_buf, NULL); vkFreeMemory(dev, in_mem, NULL);
      vkDestroyBuffer(dev, out_buf, NULL); vkFreeMemory(dev, out_mem, NULL);
   }

   /* 9. SPIR-V expect_assume + float_controls2 (+ CmdBindDescriptorSets2) */
   {
      struct spv_builder cs_spv;
      build_spv_expect_fc2(&cs_spv);
      VkShaderModule cs_mod = VK_NULL_HANDLE;
      VkShaderModuleCreateInfo smci = {
         .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
         .codeSize = cs_spv.n * 4, .pCode = cs_spv.w,
      };
      VK_CHECK(vkCreateShaderModule(dev, &smci, NULL, &cs_mod));

      VkDescriptorSetLayoutBinding bindings[2] = {
         { 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
         { 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
      };
      VkDescriptorSetLayoutCreateInfo dci_l = {
         .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
         .bindingCount = 2, .pBindings = bindings,
      };
      VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
      VK_CHECK(vkCreateDescriptorSetLayout(dev, &dci_l, NULL, &dsl));
      VkPipelineLayoutCreateInfo plci = {
         .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
         .setLayoutCount = 1, .pSetLayouts = &dsl,
      };
      VkPipelineLayout pl = VK_NULL_HANDLE;
      VK_CHECK(vkCreatePipelineLayout(dev, &plci, NULL, &pl));
      VkComputePipelineCreateInfo cp_ci = {
         .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
         .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                    .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = cs_mod, .pName = "main" },
         .layout = pl,
      };
      VkPipeline pipe = VK_NULL_HANDLE;
      VK_CHECK(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cp_ci, NULL, &pipe));

      VkDescriptorPoolSize ps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 4 };
      VkDescriptorPoolCreateInfo dpci = {
         .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
         .maxSets = 2, .poolSizeCount = 1, .pPoolSizes = &ps,
      };
      VkDescriptorPool dpool = VK_NULL_HANDLE;
      VK_CHECK(vkCreateDescriptorPool(dev, &dpci, NULL, &dpool));
      VkDescriptorSetAllocateInfo dsai = {
         .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
         .descriptorPool = dpool, .descriptorSetCount = 1, .pSetLayouts = &dsl,
      };
      VkDescriptorSet ds = VK_NULL_HANDLE;
      VK_CHECK(vkAllocateDescriptorSets(dev, &dsai, &ds));

      VkBuffer in_buf, out_buf;
      VkDeviceMemory in_mem, out_mem;
      VK_CHECK(create_buf(dev, &mp, 64 * 4, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &in_buf, &in_mem));
      VK_CHECK(create_buf(dev, &mp, 64 * 4, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &out_buf, &out_mem));
      uint32_t *ip = NULL;
      VK_CHECK(vkMapMemory(dev, in_mem, 0, 64 * 4, 0, (void **)&ip));
      for (uint32_t i = 0; i < 64; i++) ip[i] = i + 2;
      vkUnmapMemory(dev, in_mem);

      VkDescriptorBufferInfo bi_in = { in_buf, 0, 64 * 4 };
      VkDescriptorBufferInfo bi_out = { out_buf, 0, 64 * 4 };
      VkWriteDescriptorSet ws[2] = {
         { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = ds, .dstBinding = 0,
           .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &bi_in },
         { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = ds, .dstBinding = 1,
           .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &bi_out },
      };
      vkUpdateDescriptorSets(dev, 2, ws, 0, NULL);

      VkCommandBufferBeginInfo bi = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
      VK_CHECK(vkBeginCommandBuffer(cb, &bi));
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipe);
      VkBindDescriptorSetsInfo bdsi2 = {
         .sType = VK_STRUCTURE_TYPE_BIND_DESCRIPTOR_SETS_INFO,
         .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
         .layout = pl, .firstSet = 0, .descriptorSetCount = 1, .pDescriptorSets = &ds,
      };
      pCmdBindDS2(cb, &bdsi2);
      vkCmdDispatch(cb, 1, 1, 1);
      VK_CHECK(vkEndCommandBuffer(cb));
      VK_CHECK(run_cb_sync(dev, q, cb));

      float *fp = NULL;
      VK_CHECK(vkMapMemory(dev, out_mem, 0, 64 * 4, 0, (void **)&fp));
      for (uint32_t i = 0; i < 64; i++) {
         float expect = (float)(i + 2) * 2.5f + 1.0f;
         CHECK(fabsf(fp[i] - expect) < 1e-4f,
               "expect_assume/float_controls2 mismatch at %u: got %f expect %f", i, fp[i], expect);
      }
      vkUnmapMemory(dev, out_mem);
      printf("[9/10] SPIR-V expect_assume + float_controls2 + CmdBindDescriptorSets2 PASS\n");

      vkDestroyDescriptorPool(dev, dpool, NULL);
      vkDestroyPipeline(dev, pipe, NULL);
      vkDestroyPipelineLayout(dev, pl, NULL);
      vkDestroyDescriptorSetLayout(dev, dsl, NULL);
      vkDestroyShaderModule(dev, cs_mod, NULL);
      vkDestroyBuffer(dev, in_buf, NULL); vkFreeMemory(dev, in_mem, NULL);
      vkDestroyBuffer(dev, out_buf, NULL); vkFreeMemory(dev, out_mem, NULL);
   }

   /* 10. SPIR-V VK_KHR_shader_subgroup_rotate (unclustered, clustered=4, negative delta=-1) */
   {
      struct spv_builder cs_spv;
      build_spv_subgroup_rotate(&cs_spv);
      VkShaderModule cs_mod = VK_NULL_HANDLE;
      VkShaderModuleCreateInfo smci = {
         .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
         .codeSize = cs_spv.n * 4, .pCode = cs_spv.w,
      };
      VK_CHECK(vkCreateShaderModule(dev, &smci, NULL, &cs_mod));

      VkDescriptorSetLayoutBinding b0 = {
         0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL
      };
      VkDescriptorSetLayoutCreateInfo dci_l = {
         .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
         .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
         .bindingCount = 1, .pBindings = &b0,
      };
      VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
      VK_CHECK(vkCreateDescriptorSetLayout(dev, &dci_l, NULL, &dsl));
      VkPipelineLayoutCreateInfo plci = {
         .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
         .setLayoutCount = 1, .pSetLayouts = &dsl,
      };
      VkPipelineLayout pl = VK_NULL_HANDLE;
      VK_CHECK(vkCreatePipelineLayout(dev, &plci, NULL, &pl));
      VkComputePipelineCreateInfo cp_ci = {
         .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
         .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                    .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = cs_mod, .pName = "main" },
         .layout = pl,
      };
      VkPipeline pipe = VK_NULL_HANDLE;
      VK_CHECK(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cp_ci, NULL, &pipe));

      VkBuffer out_buf;
      VkDeviceMemory out_mem;
      VK_CHECK(create_buf(dev, &mp, 64 * 4 * 4, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &out_buf, &out_mem));
      VkDescriptorBufferInfo bi_out = { out_buf, 0, 64 * 4 * 4 };
      VkWriteDescriptorSet w0 = {
         .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
         .dstBinding = 0, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &bi_out,
      };

      VkCommandBufferBeginInfo bi = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
      VK_CHECK(vkBeginCommandBuffer(cb, &bi));
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipe);
      pCmdPushDS(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &w0);
      vkCmdDispatch(cb, 1, 1, 1);
      VK_CHECK(vkEndCommandBuffer(cb));
      VK_CHECK(run_cb_sync(dev, q, cb));

      uint32_t *op = NULL;
      VK_CHECK(vkMapMemory(dev, out_mem, 0, 64 * 4 * 4, 0, (void **)&op));
      uint32_t sg_size = op[0];
      CHECK(sg_size >= 4 && (sg_size & (sg_size - 1)) == 0,
            "Invalid runtime SubgroupSize: %u", sg_size);
      for (uint32_t i = 0; i < 64; i++) {
         uint32_t lid = i % sg_size;
         uint32_t exp_uncl = (lid + 1) % sg_size;
         uint32_t exp_cl1  = (lid & ~3u) | ((lid + 1) & 3u);
         uint32_t exp_cln1 = (lid & ~3u) | ((lid + 3) & 3u);
         uint32_t got_sg   = op[i * 4 + 0];
         uint32_t got_uncl = op[i * 4 + 1];
         uint32_t got_cl1  = op[i * 4 + 2];
         uint32_t got_cln1 = op[i * 4 + 3];
         CHECK(got_sg == sg_size && got_uncl == exp_uncl &&
               got_cl1 == exp_cl1 && got_cln1 == exp_cln1,
               "subgroup_rotate mismatch at gid=%u (lid=%u sg=%u): uncl=%u(%u) cl1=%u(%u) cl-1=%u(%u)",
               i, lid, sg_size, got_uncl, exp_uncl, got_cl1, exp_cl1, got_cln1, exp_cln1);
      }
      vkUnmapMemory(dev, out_mem);
      printf("[10/10] SPIR-V subgroup_rotate (sg=%u, unclustered + clustered=4 + delta=-1) PASS\n", sg_size);

      vkDestroyPipeline(dev, pipe, NULL);
      vkDestroyPipelineLayout(dev, pl, NULL);
      vkDestroyDescriptorSetLayout(dev, dsl, NULL);
      vkDestroyShaderModule(dev, cs_mod, NULL);
      vkDestroyBuffer(dev, out_buf, NULL); vkFreeMemory(dev, out_mem, NULL);
   }

   vkDestroyCommandPool(dev, cpool, NULL);
   vkDestroyDevice(dev, NULL);
   vkDestroyInstance(inst, NULL);
   printf("=== ALL 10/10 VULKAN 1.4 CONFORMANCE CHECKS PASSED ===\n");
   return 0;
}

/*
 * Copyright © 2026 charlotte-linux / maleoon910-vkonvk contributors
 * SPDX-License-Identifier: MIT
 *
 * Hardware verification of GPU Compute BC1–BC7 (textureCompressionBC) decoding
 * across all 16 Vulkan BC formats (UNORM/SRGB/SNORM/UFLOAT/SFLOAT), mipmaps,
 * 2D array layers, and sub-region copies on Maleoon 910.
 */

#include <vulkan/vulkan.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { \
   VkResult _r = (x); \
   if (_r != VK_SUCCESS) { \
      fprintf(stderr, "VK FAIL %d at %s:%d (%s)\n", _r, __FILE__, __LINE__, #x); \
      exit(1); \
   } \
} while (0)

static float srgb_to_linear(float c) {
   if (c <= 0.04045f) return c / 12.92f;
   return powf((c + 0.055f) / 1.055f, 2.4f);
}

static float f16_to_f32(uint16_t h) {
   uint32_t s = (uint32_t)(h >> 15) << 31;
   uint32_t e = (h >> 10) & 31u;
   uint32_t m = h & 1023u;
   uint32_t f;
   if (e == 0) {
      if (m == 0) f = s;
      else {
         e = 127 - 14;
         while (!(m & 1024u)) { m <<= 1; e--; }
         m &= 1023u;
         f = s | (e << 23) | (m << 13);
      }
   } else if (e == 31) {
      f = s | 0x7F800000u | (m << 13);
   } else {
      f = s | ((e + 112u) << 23) | (m << 13);
   }
   float out;
   memcpy(&out, &f, sizeof(out));
   return out;
}

static uint32_t find_mem(const VkPhysicalDeviceMemoryProperties *mp, uint32_t bits,
                         VkMemoryPropertyFlags want) {
   for (uint32_t i = 0; i < mp->memoryTypeCount; i++)
      if ((bits & (1u << i)) && (mp->memoryTypes[i].propertyFlags & want) == want)
         return i;
   for (uint32_t i = 0; i < mp->memoryTypeCount; i++)
      if (bits & (1u << i))
         return i;
   return 0;
}

/* Compile a tiny GLSL compute shader via glslangValidator to sample a 2D array BC texture
 * into a vec4 output SSBO so we test BOTH GPU decode AND hardware sampling (including sRGB!). */
static uint32_t *compile_sampler_spv(size_t *out_bytes) {
   const char *glsl =
      "#version 450\n"
      "layout(local_size_x = 1, local_size_y = 1, local_size_z = 1) in;\n"
      "layout(set = 0, binding = 0) uniform sampler2DArray tex;\n"
      "layout(set = 0, binding = 1, std430) writeonly buffer Out { vec4 px[]; };\n"
      "layout(push_constant) uniform PC { uint w, h, layer, mip; } pc;\n"
      "void main() {\n"
      "   uint x = gl_GlobalInvocationID.x;\n"
      "   uint y = gl_GlobalInvocationID.y;\n"
      "   if (x >= pc.w || y >= pc.h) return;\n"
      "   vec2 uv = (vec2(x, y) + 0.5) / vec2(pc.w, pc.h);\n"
      "   px[y * pc.w + x] = textureLod(tex, vec3(uv, float(pc.layer)), float(pc.mip));\n"
      "}\n";
   FILE *f = fopen("/tmp/bc_sample.comp", "w");
   if (!f) { perror("fopen"); exit(1); }
   fputs(glsl, f);
   fclose(f);
   if (system("glslangValidator --target-env vulkan1.2 -V /tmp/bc_sample.comp -o /tmp/bc_sample.spv >/dev/null") != 0) {
      fprintf(stderr, "glslangValidator failed\n");
      exit(1);
   }
   f = fopen("/tmp/bc_sample.spv", "rb");
   fseek(f, 0, SEEK_END);
   long sz = ftell(f);
   fseek(f, 0, SEEK_SET);
   uint32_t *buf = malloc((size_t)sz);
   if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) exit(1);
   fclose(f);
   remove("/tmp/bc_sample.comp");
   remove("/tmp/bc_sample.spv");
   *out_bytes = (size_t)sz;
   return buf;
}

/* Helper to set bits in a 16-byte block */
static void set_bits(uint8_t *blk, int off, int n, uint32_t val) {
   for (int i = 0; i < n; i++) {
      int pos = off + i;
      if ((val >> i) & 1u)
         blk[pos >> 3] |= (uint8_t)(1u << (pos & 7));
      else
         blk[pos >> 3] &= (uint8_t)~(1u << (pos & 7));
   }
}

/* Build a BC1 8-byte block: c0, c1 (RGB565), indices[16] (2 bits each) */
static void make_bc1(uint8_t out[8], uint16_t c0, uint16_t c1, const uint8_t idx[16]) {
   out[0] = (uint8_t)(c0 & 0xFF);
   out[1] = (uint8_t)(c0 >> 8);
   out[2] = (uint8_t)(c1 & 0xFF);
   out[3] = (uint8_t)(c1 >> 8);
   uint32_t bits = 0;
   for (int i = 0; i < 16; i++)
      bits |= (uint32_t)(idx[i] & 3u) << (i * 2);
   memcpy(out + 4, &bits, 4);
}

/* Build a BC4 8-byte block: e0, e1, indices[16] (3 bits each) */
static void make_bc4(uint8_t out[8], uint8_t e0, uint8_t e1, const uint8_t idx[16]) {
   memset(out, 0, 8);
   out[0] = e0;
   out[1] = e1;
   for (int i = 0; i < 16; i++)
      set_bits(out, 16 + i * 3, 3, idx[i] & 7u);
}

struct vk_ctx {
   VkInstance inst;
   VkPhysicalDevice pdev;
   VkPhysicalDeviceMemoryProperties mp;
   VkDevice dev;
   VkQueue q;
   uint32_t qfam;
   VkCommandPool pool;
   VkSampler sampler;
   VkDescriptorSetLayout dsl;
   VkPipelineLayout pl;
   VkPipeline pipe;
   VkDescriptorPool dpool;
};

static void run_bc_test_image(struct vk_ctx *c, VkFormat fmt, uint32_t w, uint32_t h,
                              uint32_t mips, uint32_t layers,
                              const void *src_bytes, size_t src_size,
                              uint32_t region_cnt, const VkBufferImageCopy *regions,
                              uint32_t sample_layer, uint32_t sample_mip,
                              float *out_rgba /* w_mip * h_mip * 4 */) {
   uint32_t mw = w >> sample_mip; if (!mw) mw = 1;
   uint32_t mh = h >> sample_mip; if (!mh) mh = 1;

   /* Staging source buffer */
   VkBuffer src_buf;
   VkDeviceMemory src_mem;
   VkBufferCreateInfo bci = {
      .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
      .size = src_size,
      .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
   };
   CHECK(vkCreateBuffer(c->dev, &bci, NULL, &src_buf));
   VkMemoryRequirements mr;
   vkGetBufferMemoryRequirements(c->dev, src_buf, &mr);
   VkMemoryAllocateInfo mai = {
      .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize = mr.size,
      .memoryTypeIndex = find_mem(&c->mp, mr.memoryTypeBits,
         VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT),
   };
   CHECK(vkAllocateMemory(c->dev, &mai, NULL, &src_mem));
   CHECK(vkBindBufferMemory(c->dev, src_buf, src_mem, 0));
   void *p = NULL;
   CHECK(vkMapMemory(c->dev, src_mem, 0, src_size, 0, &p));
   memcpy(p, src_bytes, src_size);
   vkUnmapMemory(c->dev, src_mem);

   /* Readback buffer */
   size_t out_sz = (size_t)mw * mh * 4 * sizeof(float);
   VkBuffer dst_buf;
   VkDeviceMemory dst_mem;
   bci.size = out_sz;
   bci.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
   CHECK(vkCreateBuffer(c->dev, &bci, NULL, &dst_buf));
   vkGetBufferMemoryRequirements(c->dev, dst_buf, &mr);
   mai.allocationSize = mr.size;
   mai.memoryTypeIndex = find_mem(&c->mp, mr.memoryTypeBits,
      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
   CHECK(vkAllocateMemory(c->dev, &mai, NULL, &dst_mem));
   CHECK(vkBindBufferMemory(c->dev, dst_buf, dst_mem, 0));

   /* BC image */
   VkImage img;
   VkDeviceMemory img_mem;
   VkImageCreateInfo ici = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
      .imageType = VK_IMAGE_TYPE_2D,
      .format = fmt,
      .extent = { w, h, 1 },
      .mipLevels = mips,
      .arrayLayers = layers,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .tiling = VK_IMAGE_TILING_OPTIMAL,
      .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
      .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
   };
   CHECK(vkCreateImage(c->dev, &ici, NULL, &img));
   vkGetImageMemoryRequirements(c->dev, img, &mr);
   mai.allocationSize = mr.size;
   mai.memoryTypeIndex = find_mem(&c->mp, mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
   CHECK(vkAllocateMemory(c->dev, &mai, NULL, &img_mem));
   CHECK(vkBindImageMemory(c->dev, img, img_mem, 0));

   VkImageView view;
   VkImageViewCreateInfo ivci = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image = img,
      .viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY,
      .format = fmt,
      .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, mips, 0, layers },
   };
   CHECK(vkCreateImageView(c->dev, &ivci, NULL, &view));

   VkDescriptorSet ds;
   VkDescriptorSetAllocateInfo dsai = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
      .descriptorPool = c->dpool,
      .descriptorSetCount = 1,
      .pSetLayouts = &c->dsl,
   };
   CHECK(vkAllocateDescriptorSets(c->dev, &dsai, &ds));
   VkDescriptorImageInfo dii = { .sampler = c->sampler, .imageView = view,
                                 .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
   VkDescriptorBufferInfo dbi = { .buffer = dst_buf, .offset = 0, .range = out_sz };
   VkWriteDescriptorSet wds[2] = {
      { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = ds, .dstBinding = 0,
        .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &dii },
      { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = ds, .dstBinding = 1,
        .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &dbi },
   };
   vkUpdateDescriptorSets(c->dev, 2, wds, 0, NULL);

   VkCommandBuffer cb;
   VkCommandBufferAllocateInfo cbai = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool = c->pool,
      .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1,
   };
   CHECK(vkAllocateCommandBuffers(c->dev, &cbai, &cb));
   VkCommandBufferBeginInfo cbbi = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
   CHECK(vkBeginCommandBuffer(cb, &cbbi));

   VkImageMemoryBarrier b0 = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
      .srcAccessMask = 0,
      .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
      .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
      .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
      .image = img,
      .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, mips, 0, layers },
   };
   vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                        0, 0, NULL, 0, NULL, 1, &b0);

   vkCmdCopyBufferToImage(cb, src_buf, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, region_cnt, regions);

   VkImageMemoryBarrier b1 = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
      .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
      .dstAccessMask = VK_ACCESS_SHADER_READ_BIT,
      .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
      .newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
      .image = img,
      .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, mips, 0, layers },
   };
   vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                        0, 0, NULL, 0, NULL, 1, &b1);

   vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pipe);
   vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, c->pl, 0, 1, &ds, 0, NULL);
   uint32_t pc[4] = { mw, mh, sample_layer, sample_mip };
   vkCmdPushConstants(cb, c->pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(pc), pc);
   vkCmdDispatch(cb, mw, mh, 1);

   CHECK(vkEndCommandBuffer(cb));
   VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb };
   CHECK(vkQueueSubmit(c->q, 1, &si, VK_NULL_HANDLE));
   CHECK(vkQueueWaitIdle(c->q));

   CHECK(vkMapMemory(c->dev, dst_mem, 0, out_sz, 0, &p));
   memcpy(out_rgba, p, out_sz);
   vkUnmapMemory(c->dev, dst_mem);

   vkFreeCommandBuffers(c->dev, c->pool, 1, &cb);
   vkFreeDescriptorSets(c->dev, c->dpool, 1, &ds);
   vkDestroyImageView(c->dev, view, NULL);
   vkDestroyImage(c->dev, img, NULL);
   vkFreeMemory(c->dev, img_mem, NULL);
   vkDestroyBuffer(c->dev, dst_buf, NULL);
   vkFreeMemory(c->dev, dst_mem, NULL);
   vkDestroyBuffer(c->dev, src_buf, NULL);
   vkFreeMemory(c->dev, src_mem, NULL);
}

static bool approx_rgba(const float got[4], const float exp[4], float tol, const char *name) {
   float maxe = 0;
   for (int i = 0; i < 4; i++) {
      float d = fabsf(got[i] - exp[i]);
      if (d > maxe) maxe = d;
   }
   bool ok = maxe <= tol;
   printf("  %-26s got=(%6.3f,%6.3f,%6.3f,%6.3f) exp=(%6.3f,%6.3f,%6.3f,%6.3f) err=%.4f %s\n",
          name, got[0], got[1], got[2], got[3], exp[0], exp[1], exp[2], exp[3], maxe,
          ok ? "PASS" : "FAIL");
   return ok;
}

int main(void) {
   struct vk_ctx c = {0};
   VkApplicationInfo ai = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_2 };
   VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &ai };
   CHECK(vkCreateInstance(&ici, NULL, &c.inst));

   uint32_t cnt = 1;
   CHECK(vkEnumeratePhysicalDevices(c.inst, &cnt, &c.pdev));
   VkPhysicalDeviceProperties props;
   vkGetPhysicalDeviceProperties(c.pdev, &props);
   VkPhysicalDeviceFeatures feats;
   vkGetPhysicalDeviceFeatures(c.pdev, &feats);
   vkGetPhysicalDeviceMemoryProperties(c.pdev, &c.mp);
   printf("=== Device: %s | textureCompressionBC=%u ===\n", props.deviceName, feats.textureCompressionBC);
   if (!feats.textureCompressionBC) {
      fprintf(stderr, "FAIL: textureCompressionBC is FALSE!\n");
      return 1;
   }

   float prio = 1.0f;
   VkDeviceQueueCreateInfo qci = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                   .queueFamilyIndex = 0, .queueCount = 1, .pQueuePriorities = &prio };
   VkPhysicalDeviceFeatures req = { .textureCompressionBC = VK_TRUE };
   VkDeviceCreateInfo dci = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                              .queueCreateInfoCount = 1, .pQueueCreateInfos = &qci,
                              .pEnabledFeatures = &req };
   CHECK(vkCreateDevice(c.pdev, &dci, NULL, &c.dev));
   vkGetDeviceQueue(c.dev, 0, 0, &c.q);

   VkCommandPoolCreateInfo cpci = { .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                    .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT };
   CHECK(vkCreateCommandPool(c.dev, &cpci, NULL, &c.pool));

   VkSamplerCreateInfo sci = { .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
                               .magFilter = VK_FILTER_NEAREST, .minFilter = VK_FILTER_NEAREST,
                               .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST, .maxLod = 16.0f };
   CHECK(vkCreateSampler(c.dev, &sci, NULL, &c.sampler));

   VkDescriptorSetLayoutBinding binds[2] = {
      { .binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT },
      { .binding = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT },
   };
   VkDescriptorSetLayoutCreateInfo dslci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                             .bindingCount = 2, .pBindings = binds };
   CHECK(vkCreateDescriptorSetLayout(c.dev, &dslci, NULL, &c.dsl));
   VkPushConstantRange pcr = { .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .size = 16 };
   VkPipelineLayoutCreateInfo plci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                                       .setLayoutCount = 1, .pSetLayouts = &c.dsl,
                                       .pushConstantRangeCount = 1, .pPushConstantRanges = &pcr };
   CHECK(vkCreatePipelineLayout(c.dev, &plci, NULL, &c.pl));

   size_t spv_sz = 0;
   uint32_t *spv = compile_sampler_spv(&spv_sz);
   VkShaderModule sm;
   VkShaderModuleCreateInfo smci = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                                     .codeSize = spv_sz, .pCode = spv };
   CHECK(vkCreateShaderModule(c.dev, &smci, NULL, &sm));
   free(spv);
   VkComputePipelineCreateInfo comp_ci = {
      .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
      .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                 .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = sm, .pName = "main" },
      .layout = c.pl,
   };
   CHECK(vkCreateComputePipelines(c.dev, VK_NULL_HANDLE, 1, &comp_ci, NULL, &c.pipe));
   vkDestroyShaderModule(c.dev, sm, NULL);

   VkDescriptorPoolSize dps[2] = {
      { .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 64 },
      { .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 64 },
   };
   VkDescriptorPoolCreateInfo dpci = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
      .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
      .maxSets = 64, .poolSizeCount = 2, .pPoolSizes = dps,
   };
   CHECK(vkCreateDescriptorPool(c.dev, &dpci, NULL, &c.dpool));

   int pass = 0, fail = 0;
   VkBufferImageCopy reg4 = {
      .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
      .imageExtent = { 4, 4, 1 },
   };
   float px[16 * 4];

   /* 1. BC1_RGB_UNORM (4-color mode: c0=red 0xF800 > c1=blue 0x001F, texel 2 -> 2/3 red + 1/3 blue) */
   {
      uint8_t blk[8];
      uint8_t idx[16] = { 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3 };
      make_bc1(blk, 0xF800u, 0x001Fu, idx);
      run_bc_test_image(&c, VK_FORMAT_BC1_RGB_UNORM_BLOCK, 4, 4, 1, 1, blk, 8, 1, &reg4, 0, 0, px);
      float exp2[4] = { 170.0f/255.0f, 0.0f, 85.0f/255.0f, 1.0f };
      if (approx_rgba(&px[2*4], exp2, 0.01f, "BC1_RGB_UNORM (4-color)")) pass++; else fail++;
   }

   /* 2. BC1_RGB_SRGB (same block, hardware sRGB-to-linear on sample!) */
   {
      uint8_t blk[8];
      uint8_t idx[16] = { 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3 };
      make_bc1(blk, 0xF800u, 0x001Fu, idx);
      run_bc_test_image(&c, VK_FORMAT_BC1_RGB_SRGB_BLOCK, 4, 4, 1, 1, blk, 8, 1, &reg4, 0, 0, px);
      float exp2[4] = { srgb_to_linear(170.0f/255.0f), 0.0f, srgb_to_linear(85.0f/255.0f), 1.0f };
      if (approx_rgba(&px[2*4], exp2, 0.015f, "BC1_RGB_SRGB (sRGB HW)")) pass++; else fail++;
   }

   /* 3. BC1_RGBA_UNORM (3-color + transparent: c0=0x001F <= c1=0xF800, texel 3 -> (0,0,0,0)) */
   {
      uint8_t blk[8];
      uint8_t idx[16] = { 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3 };
      make_bc1(blk, 0x001Fu, 0xF800u, idx);
      run_bc_test_image(&c, VK_FORMAT_BC1_RGBA_UNORM_BLOCK, 4, 4, 1, 1, blk, 8, 1, &reg4, 0, 0, px);
      float exp3[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
      float exp2[4] = { 127.0f/255.0f, 0.0f, 127.0f/255.0f, 1.0f };
      bool ok = approx_rgba(&px[3*4], exp3, 0.01f, "BC1_RGBA_UNORM (punch A=0)") &&
                approx_rgba(&px[2*4], exp2, 0.01f, "BC1_RGBA_UNORM (avg)");
      if (ok) pass++; else fail++;
   }

   /* 4. BC1_RGBA_SRGB */
   {
      uint8_t blk[8];
      uint8_t idx[16] = { 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3 };
      make_bc1(blk, 0x001Fu, 0xF800u, idx);
      run_bc_test_image(&c, VK_FORMAT_BC1_RGBA_SRGB_BLOCK, 4, 4, 1, 1, blk, 8, 1, &reg4, 0, 0, px);
      float exp2[4] = { srgb_to_linear(127.0f/255.0f), 0.0f, srgb_to_linear(127.0f/255.0f), 1.0f };
      if (approx_rgba(&px[2*4], exp2, 0.015f, "BC1_RGBA_SRGB")) pass++; else fail++;
   }

   /* 5 & 6. BC2_UNORM & BC2_SRGB (explicit 4-bit alpha 0x8 -> 0x88, plus 4-color even with c0<=c1!) */
   {
      uint8_t blk[16] = {0};
      for (int i = 0; i < 16; i++) set_bits(blk, i * 4, 4, (uint32_t)(i));
      uint8_t idx[16] = { 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3 };
      make_bc1(blk + 8, 0x001Fu, 0x07E0u, idx); /* c0=blue <= c1=green; BC2 MUST still use 4-color! */
      run_bc_test_image(&c, VK_FORMAT_BC2_UNORM_BLOCK, 4, 4, 1, 1, blk, 16, 1, &reg4, 0, 0, px);
      /* texel 3: idx=3 -> 1/3 blue + 2/3 green; alpha nibble=3 -> 0x33 */
      float exp3[4] = { 0.0f, 170.0f/255.0f, 85.0f/255.0f, 0x33/255.0f };
      if (approx_rgba(&px[3*4], exp3, 0.01f, "BC2_UNORM (4-color+4bA)")) pass++; else fail++;

      run_bc_test_image(&c, VK_FORMAT_BC2_SRGB_BLOCK, 4, 4, 1, 1, blk, 16, 1, &reg4, 0, 0, px);
      float exp3s[4] = { 0.0f, srgb_to_linear(170.0f/255.0f), srgb_to_linear(85.0f/255.0f), 0x33/255.0f };
      if (approx_rgba(&px[3*4], exp3s, 0.015f, "BC2_SRGB")) pass++; else fail++;
   }

   /* 7 & 8. BC3_UNORM & BC3_SRGB */
   {
      uint8_t blk[16];
      uint8_t aidx[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7 };
      make_bc4(blk, 210, 70, aidx); /* a0=210 > a1=70: idx=2 -> (6*210+1*70)/7 = 190 */
      uint8_t cidx[16] = { 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3 };
      make_bc1(blk + 8, 0xFFFFu, 0x0000u, cidx); /* white to black, idx=2 -> 170 */
      run_bc_test_image(&c, VK_FORMAT_BC3_UNORM_BLOCK, 4, 4, 1, 1, blk, 16, 1, &reg4, 0, 0, px);
      float exp2[4] = { 170.0f/255.0f, 170.0f/255.0f, 170.0f/255.0f, 190.0f/255.0f };
      if (approx_rgba(&px[2*4], exp2, 0.01f, "BC3_UNORM")) pass++; else fail++;

      run_bc_test_image(&c, VK_FORMAT_BC3_SRGB_BLOCK, 4, 4, 1, 1, blk, 16, 1, &reg4, 0, 0, px);
      float l = srgb_to_linear(170.0f/255.0f);
      float exp2s[4] = { l, l, l, 190.0f/255.0f };
      if (approx_rgba(&px[2*4], exp2s, 0.015f, "BC3_SRGB")) pass++; else fail++;
   }

   /* 9 & 10. BC4_UNORM & BC4_SNORM */
   {
      uint8_t blk[8];
      uint8_t idx[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7 };
      make_bc4(blk, 50, 200, idx); /* e0 <= e1: idx=2 -> (4*50+200)/5=80, idx=6 -> 0, idx=7 -> 255 */
      run_bc_test_image(&c, VK_FORMAT_BC4_UNORM_BLOCK, 4, 4, 1, 1, blk, 8, 1, &reg4, 0, 0, px);
      float exp2[4] = { 80.0f/255.0f, 0.0f, 0.0f, 1.0f };
      if (approx_rgba(&px[2*4], exp2, 0.01f, "BC4_UNORM (6-val+0/1)")) pass++; else fail++;

      make_bc4(blk, (uint8_t)(int8_t)-100, (uint8_t)(int8_t)100, idx); /* s0=-100 <= s1=100: idx=2 -> (-400+100)/5 = -60 */
      run_bc_test_image(&c, VK_FORMAT_BC4_SNORM_BLOCK, 4, 4, 1, 1, blk, 8, 1, &reg4, 0, 0, px);
      float exp2s[4] = { -60.0f/127.0f, 0.0f, 0.0f, 1.0f };
      if (approx_rgba(&px[2*4], exp2s, 0.015f, "BC4_SNORM (signed)")) pass++; else fail++;
   }

   /* 11 & 12. BC5_UNORM & BC5_SNORM */
   {
      uint8_t blk[16];
      uint8_t idx[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7 };
      make_bc4(blk,     210, 70, idx); /* R idx=3 -> (5*210+2*70)/7 = 170 */
      make_bc4(blk + 8, 100, 200, idx); /* G idx=3 -> (3*100+2*200)/5 = 140 */
      run_bc_test_image(&c, VK_FORMAT_BC5_UNORM_BLOCK, 4, 4, 1, 1, blk, 16, 1, &reg4, 0, 0, px);
      float exp3[4] = { 170.0f/255.0f, 140.0f/255.0f, 0.0f, 1.0f };
      if (approx_rgba(&px[3*4], exp3, 0.01f, "BC5_UNORM (2-ch)")) pass++; else fail++;

      make_bc4(blk,     (uint8_t)(int8_t)105, (uint8_t)(int8_t)-35, idx); /* R idx=3 -> (5*105+2*-35)/7 = 65 */
      make_bc4(blk + 8, (uint8_t)(int8_t)-50, (uint8_t)(int8_t)50,  idx); /* G idx=3 -> (3*-50+2*50)/5 = -10 */
      run_bc_test_image(&c, VK_FORMAT_BC5_SNORM_BLOCK, 4, 4, 1, 1, blk, 16, 1, &reg4, 0, 0, px);
      float exp3s[4] = { 65.0f/127.0f, -10.0f/127.0f, 0.0f, 1.0f };
      if (approx_rgba(&px[3*4], exp3s, 0.015f, "BC5_SNORM (2-ch signed)")) pass++; else fail++;
   }

   /* 13 & 14. BC6H_UFLOAT & BC6H_SFLOAT (Mode 3 = 00011: 1-subset, 10-bit untransformed, 4-bit idx) */
   {
      uint8_t blk[16] = {0};
      set_bits(blk, 0, 5, 0x03u); /* mode 00011 */
      /* e0 = (256, 512, 0), e1 = (512, 512, 1023) */
      set_bits(blk, 5,  10, 256); set_bits(blk, 15, 10, 512); set_bits(blk, 25, 10, 0);
      set_bits(blk, 35, 10, 512); set_bits(blk, 45, 10, 512); set_bits(blk, 55, 10, 1023);
      /* anchor texel 0: 3 bits = 0; texel 1 at bit 68: 4 bits = 15 (e1) */
      set_bits(blk, 65, 3, 0);
      set_bits(blk, 68, 4, 15);
      run_bc_test_image(&c, VK_FORMAT_BC6H_UFLOAT_BLOCK, 4, 4, 1, 1, blk, 16, 1, &reg4, 0, 0, px);
      /* UFLOAT: unquantize_u(256,10) = ((256<<15)+0x4000)>>9 = 16416; finish = 16416*31/64 = 7951 */
      uint16_t h_r0 = (uint16_t)((((256 << 15) + 0x4000) >> 9) * 31 / 64);
      uint16_t h_g0 = (uint16_t)((((512 << 15) + 0x4000) >> 9) * 31 / 64);
      float exp0[4] = { f16_to_f32(h_r0), f16_to_f32(h_g0), 0.0f, 1.0f };
      if (approx_rgba(&px[0], exp0, 0.005f, "BC6H_UFLOAT (Mode 3 HDR)")) pass++; else fail++;

      /* SFLOAT: e0 = (-256, 256, 0) in 10-bit two's complement (768, 256, 0) */
      memset(blk, 0, 16);
      set_bits(blk, 0, 5, 0x03u);
      set_bits(blk, 5,  10, (uint32_t)(-256 & 0x3FF));
      set_bits(blk, 15, 10, 256);
      set_bits(blk, 25, 10, 0);
      set_bits(blk, 35, 10, 256);
      set_bits(blk, 45, 10, 256);
      set_bits(blk, 55, 10, 0);
      run_bc_test_image(&c, VK_FORMAT_BC6H_SFLOAT_BLOCK, 4, 4, 1, 1, blk, 16, 1, &reg4, 0, 0, px);
      int uq = ((256 << 15) + 0x4000) >> 9;
      uint16_t hs_neg = (uint16_t)(((uq * 31) / 32) | 0x8000);
      uint16_t hs_pos = (uint16_t)((uq * 31) / 32);
      float exp0s[4] = { f16_to_f32(hs_neg), f16_to_f32(hs_pos), 0.0f, 1.0f };
      if (approx_rgba(&px[0], exp0s, 0.005f, "BC6H_SFLOAT (Mode 3 -HDR)")) pass++; else fail++;
   }

   /* 15 & 16. BC7_UNORM & BC7_SRGB (Mode 6: 1-subset, 7-bit RGBA + ep p-bits, 4-bit idx) */
   {
      uint8_t blk[16] = {0};
      /* Mode 6: bits [0..6] = 0b1000000 (0x40) */
      set_bits(blk, 0, 7, 0x40u);
      /* R0=100, R1=20 (7b each -> with p0=1 -> 201, p1=0 -> 40) */
      set_bits(blk, 7,  7, 100); set_bits(blk, 14, 7, 20);
      /* G0=30, G1=110 (p0=1 -> 61, p1=0 -> 220) */
      set_bits(blk, 21, 7, 30);  set_bits(blk, 28, 7, 110);
      /* B0=50, B1=50 (p0=1 -> 101, p1=0 -> 100) */
      set_bits(blk, 35, 7, 50);  set_bits(blk, 42, 7, 50);
      /* A0=127, A1=64 (p0=1 -> 255, p1=0 -> 128) */
      set_bits(blk, 49, 7, 127); set_bits(blk, 56, 7, 64);
      /* p0=1 at bit 63, p1=0 at bit 64 */
      set_bits(blk, 63, 1, 1);   set_bits(blk, 64, 1, 0);
      /* indices start at bit 65: texel 0 (anchor, 3b)=0, texel 1 (4b)=15, texel 2 (4b)=8 (weight=34) */
      set_bits(blk, 65, 3, 0);
      set_bits(blk, 68, 4, 15);
      set_bits(blk, 72, 4, 8);
      run_bc_test_image(&c, VK_FORMAT_BC7_UNORM_BLOCK, 4, 4, 1, 1, blk, 16, 1, &reg4, 0, 0, px);
      /* texel 2 weight=34: ((30*e0 + 34*e1 + 32) >> 6) */
      float er = ((30*201 + 34*40  + 32) >> 6) / 255.0f;
      float eg = ((30*61  + 34*220 + 32) >> 6) / 255.0f;
      float eb = ((30*101 + 34*100 + 32) >> 6) / 255.0f;
      float ea = ((30*255 + 34*128 + 32) >> 6) / 255.0f;
      float exp2[4] = { er, eg, eb, ea };
      if (approx_rgba(&px[2*4], exp2, 0.01f, "BC7_UNORM (Mode 6 RGBA)")) pass++; else fail++;

      run_bc_test_image(&c, VK_FORMAT_BC7_SRGB_BLOCK, 4, 4, 1, 1, blk, 16, 1, &reg4, 0, 0, px);
      float exp2s[4] = { srgb_to_linear(er), srgb_to_linear(eg), srgb_to_linear(eb), ea };
      if (approx_rgba(&px[2*4], exp2s, 0.015f, "BC7_SRGB (Mode 6 sRGB)")) pass++; else fail++;
   }

   /* 17. BC1 Mipmap + 2D Array (8x8, 4 mips down to 1x1, 2 layers; verify mip 2 (2x2) layer 1!) */
   {
      /* Buffer holds: layer0 mip0 (32B), layer1 mip2 (8B) */
      uint8_t buf[40] = {0};
      uint8_t idx0[16] = {0};
      make_bc1(buf + 32, 0x07E0u, 0x001Fu, idx0); /* pure green (0,255,0) */
      VkBufferImageCopy reg_mip2 = {
         .bufferOffset = 32,
         .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 2, 1, 1 },
         .imageExtent = { 2, 2, 1 },
      };
      float px4[4 * 4];
      run_bc_test_image(&c, VK_FORMAT_BC1_RGB_UNORM_BLOCK, 8, 8, 4, 2, buf, sizeof(buf), 1, &reg_mip2, 1, 2, px4);
      float exp_g[4] = { 0.0f, 1.0f, 0.0f, 1.0f };
      if (approx_rgba(&px4[3*4], exp_g, 0.01f, "BC1_Mip2_2x2_Layer1")) pass++; else fail++;
   }

   printf("BC1-BC7 SUMMARY: %d/%d PASS, %d FAIL\n", pass, pass + fail, fail);

   vkDestroyDescriptorPool(c.dev, c.dpool, NULL);
   vkDestroyPipeline(c.dev, c.pipe, NULL);
   vkDestroyPipelineLayout(c.dev, c.pl, NULL);
   vkDestroyDescriptorSetLayout(c.dev, c.dsl, NULL);
   vkDestroySampler(c.dev, c.sampler, NULL);
   vkDestroyCommandPool(c.dev, c.pool, NULL);
   vkDestroyDevice(c.dev, NULL);
   vkDestroyInstance(c.inst, NULL);
   return fail ? 1 : 0;
}

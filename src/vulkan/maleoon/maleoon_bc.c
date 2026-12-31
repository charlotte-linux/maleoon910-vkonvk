/*
 * Copyright © 2026 charlotte-linux / maleoon910-vkonvk contributors
 * SPDX-License-Identifier: MIT
 *
 * GPU Compute BC1–BC7 texture decompression for Maleoon 910 (textureCompressionBC).
 */

#include "maleoon_private.h"
#include "maleoon_bc.h"
#include "maleoon_bc_shaders.h"

struct maleoon_bc_pc {
   uint32_t src_bda_lo;
   uint32_t src_bda_hi;
   uint32_t src_word_off;
   uint32_t row_blocks;
   uint32_t slice_blocks;
   uint32_t dst_x;
   uint32_t dst_y;
   uint32_t dst_z;
   uint32_t width;
   uint32_t height;
   uint32_t mode;
   uint32_t pad;
};

VkFormat
maleoon_bc_backing_format(VkFormat fmt)
{
   switch (fmt) {
   case VK_FORMAT_BC1_RGB_UNORM_BLOCK:
   case VK_FORMAT_BC1_RGBA_UNORM_BLOCK:
   case VK_FORMAT_BC2_UNORM_BLOCK:
   case VK_FORMAT_BC3_UNORM_BLOCK:
   case VK_FORMAT_BC7_UNORM_BLOCK:
      return VK_FORMAT_R8G8B8A8_UNORM;
   case VK_FORMAT_BC1_RGB_SRGB_BLOCK:
   case VK_FORMAT_BC1_RGBA_SRGB_BLOCK:
   case VK_FORMAT_BC2_SRGB_BLOCK:
   case VK_FORMAT_BC3_SRGB_BLOCK:
   case VK_FORMAT_BC7_SRGB_BLOCK:
      return VK_FORMAT_R8G8B8A8_SRGB;
   case VK_FORMAT_BC4_UNORM_BLOCK:
      return VK_FORMAT_R8_UNORM;
   case VK_FORMAT_BC4_SNORM_BLOCK:
      return VK_FORMAT_R8_SNORM;
   case VK_FORMAT_BC5_UNORM_BLOCK:
      return VK_FORMAT_R8G8_UNORM;
   case VK_FORMAT_BC5_SNORM_BLOCK:
      return VK_FORMAT_R8G8_SNORM;
   case VK_FORMAT_BC6H_UFLOAT_BLOCK:
   case VK_FORMAT_BC6H_SFLOAT_BLOCK:
      return VK_FORMAT_R16G16B16A16_SFLOAT;
   default:
      return fmt;
   }
}

VkFormat
maleoon_bc_storage_format(VkFormat fmt)
{
   VkFormat bf = maleoon_bc_backing_format(fmt);
   if (bf == VK_FORMAT_R8G8B8A8_SRGB)
      return VK_FORMAT_R8G8B8A8_UNORM;
   return bf;
}

bool
maleoon_bc_is_srgb(VkFormat fmt)
{
   return maleoon_bc_backing_format(fmt) == VK_FORMAT_R8G8B8A8_SRGB;
}

static void
bc_select_pipe_and_mode(VkFormat fmt, enum maleoon_bc_pipe_id *pipe_out, uint32_t *mode_out)
{
   switch (fmt) {
   case VK_FORMAT_BC1_RGB_UNORM_BLOCK:
   case VK_FORMAT_BC1_RGB_SRGB_BLOCK:
      *pipe_out = MALEOON_BC_PIPE_BC123; *mode_out = 0; break;
   case VK_FORMAT_BC1_RGBA_UNORM_BLOCK:
   case VK_FORMAT_BC1_RGBA_SRGB_BLOCK:
      *pipe_out = MALEOON_BC_PIPE_BC123; *mode_out = 1; break;
   case VK_FORMAT_BC2_UNORM_BLOCK:
   case VK_FORMAT_BC2_SRGB_BLOCK:
      *pipe_out = MALEOON_BC_PIPE_BC123; *mode_out = 2; break;
   case VK_FORMAT_BC3_UNORM_BLOCK:
   case VK_FORMAT_BC3_SRGB_BLOCK:
      *pipe_out = MALEOON_BC_PIPE_BC123; *mode_out = 3; break;
   case VK_FORMAT_BC4_UNORM_BLOCK:
      *pipe_out = MALEOON_BC_PIPE_BC4_UNORM; *mode_out = 0; break;
   case VK_FORMAT_BC4_SNORM_BLOCK:
      *pipe_out = MALEOON_BC_PIPE_BC4_SNORM; *mode_out = 0; break;
   case VK_FORMAT_BC5_UNORM_BLOCK:
      *pipe_out = MALEOON_BC_PIPE_BC5_UNORM; *mode_out = 0; break;
   case VK_FORMAT_BC5_SNORM_BLOCK:
      *pipe_out = MALEOON_BC_PIPE_BC5_SNORM; *mode_out = 0; break;
   case VK_FORMAT_BC6H_UFLOAT_BLOCK:
      *pipe_out = MALEOON_BC_PIPE_BC6H; *mode_out = 0; break;
   case VK_FORMAT_BC6H_SFLOAT_BLOCK:
      *pipe_out = MALEOON_BC_PIPE_BC6H; *mode_out = 1; break;
   case VK_FORMAT_BC7_UNORM_BLOCK:
   case VK_FORMAT_BC7_SRGB_BLOCK:
   default:
      *pipe_out = MALEOON_BC_PIPE_BC7; *mode_out = 0; break;
   }
}

static bool
maleoon_bc_ensure_init_locked(struct maleoon_device *dev)
{
   struct maleoon_bc_state *st = &dev->bc;
   if (st->initialized)
      return !st->failed;

   st->initialized = true;
   st->failed = true;
   VkDevice vdev = dev->dispatch_handle;

   VkDescriptorSetLayoutBinding bind = {
      .binding = 0,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
      .descriptorCount = 1,
      .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
   };
   VkDescriptorSetLayoutCreateInfo dsl_ci = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .bindingCount = 1,
      .pBindings = &bind,
   };
   if (dev->dispatch_table.CreateDescriptorSetLayout(vdev, &dsl_ci, NULL, &st->dsl) != VK_SUCCESS)
      return false;

   VkPushConstantRange pcr = {
      .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
      .offset = 0,
      .size = sizeof(struct maleoon_bc_pc),
   };
   VkPipelineLayoutCreateInfo pl_ci = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .setLayoutCount = 1,
      .pSetLayouts = &st->dsl,
      .pushConstantRangeCount = 1,
      .pPushConstantRanges = &pcr,
   };
   if (dev->dispatch_table.CreatePipelineLayout(vdev, &pl_ci, NULL, &st->layout) != VK_SUCCESS)
      return false;

   static const struct {
      const uint32_t *words;
      size_t size;
   } spv_table[MALEOON_BC_PIPE_COUNT] = {
      [MALEOON_BC_PIPE_BC123]     = { maleoon_bc123_spv,     sizeof(maleoon_bc123_spv) },
      [MALEOON_BC_PIPE_BC4_UNORM] = { maleoon_bc4_unorm_spv, sizeof(maleoon_bc4_unorm_spv) },
      [MALEOON_BC_PIPE_BC4_SNORM] = { maleoon_bc4_snorm_spv, sizeof(maleoon_bc4_snorm_spv) },
      [MALEOON_BC_PIPE_BC5_UNORM] = { maleoon_bc5_unorm_spv, sizeof(maleoon_bc5_unorm_spv) },
      [MALEOON_BC_PIPE_BC5_SNORM] = { maleoon_bc5_snorm_spv, sizeof(maleoon_bc5_snorm_spv) },
      [MALEOON_BC_PIPE_BC6H]      = { maleoon_bc6h_spv,      sizeof(maleoon_bc6h_spv) },
      [MALEOON_BC_PIPE_BC7]       = { maleoon_bc7_spv,       sizeof(maleoon_bc7_spv) },
   };

   for (int i = 0; i < MALEOON_BC_PIPE_COUNT; i++) {
      VkShaderModuleCreateInfo sm_ci = {
         .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
         .codeSize = spv_table[i].size,
         .pCode = spv_table[i].words,
      };
      VkShaderModule sm = VK_NULL_HANDLE;
      VkResult r = dev->dispatch_table.CreateShaderModule(vdev, &sm_ci, NULL, &sm);
      if (r != VK_SUCCESS) {
         MLOG("BC shader module %d create failed: %d", i, r);
         return false;
      }
      VkComputePipelineCreateInfo cp_ci = {
         .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
         .stage = {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT,
            .module = sm,
            .pName = "main",
         },
         .layout = st->layout,
      };
      r = dev->dispatch_table.CreateComputePipelines(vdev, VK_NULL_HANDLE, 1, &cp_ci,
                                                     NULL, &st->pipelines[i]);
      dev->dispatch_table.DestroyShaderModule(vdev, sm, NULL);
      if (r != VK_SUCCESS) {
         MLOG("BC compute pipeline %d create failed: %d", i, r);
         return false;
      }
   }

   st->failed = false;
   MLOG("BC1-BC7 compute decoders initialized (%d pipelines)", MALEOON_BC_PIPE_COUNT);
   return true;
}

static bool
maleoon_bc_alloc_ds_locked(struct maleoon_device *dev, VkDescriptorSet *ds_out,
                           VkDescriptorPool *pool_out)
{
   struct maleoon_bc_state *st = &dev->bc;
   VkDevice vdev = dev->dispatch_handle;

   for (uint32_t i = 0; i < st->n_pools; i++) {
      VkDescriptorSetAllocateInfo ai = {
         .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
         .descriptorPool = st->pools[i],
         .descriptorSetCount = 1,
         .pSetLayouts = &st->dsl,
      };
      if (dev->dispatch_table.AllocateDescriptorSets(vdev, &ai, ds_out) == VK_SUCCESS) {
         *pool_out = st->pools[i];
         return true;
      }
   }

   if (st->n_pools >= MALEOON_BC_MAX_POOLS)
      return false;

   VkDescriptorPoolSize ps = {
      .type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
      .descriptorCount = 512,
   };
   VkDescriptorPoolCreateInfo pci = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
      .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
      .maxSets = 512,
      .poolSizeCount = 1,
      .pPoolSizes = &ps,
   };
   VkDescriptorPool pool = VK_NULL_HANDLE;
   if (dev->dispatch_table.CreateDescriptorPool(vdev, &pci, NULL, &pool) != VK_SUCCESS)
      return false;
   st->pools[st->n_pools++] = pool;

   VkDescriptorSetAllocateInfo ai = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
      .descriptorPool = pool,
      .descriptorSetCount = 1,
      .pSetLayouts = &st->dsl,
   };
   if (dev->dispatch_table.AllocateDescriptorSets(vdev, &ai, ds_out) != VK_SUCCESS)
      return false;
   *pool_out = pool;
   return true;
}

static VkDescriptorSet
maleoon_bc_get_mip_ds_locked(struct maleoon_device *dev,
                             struct maleoon_bc_img_meta *meta,
                             uint32_t mip)
{
   if (mip >= MALEOON_BC_MAX_MIPS)
      return VK_NULL_HANDLE;
   if (meta->storage_ds[mip])
      return meta->storage_ds[mip];

   VkDevice vdev = dev->dispatch_handle;
   uint32_t layer_count = meta->array_layers;
   if (meta->image_type == VK_IMAGE_TYPE_3D) {
      layer_count = meta->extent.depth >> mip;
      if (!layer_count) layer_count = 1;
   }

   VkImageViewUsageCreateInfo usage_ci = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_USAGE_CREATE_INFO,
      .usage = VK_IMAGE_USAGE_STORAGE_BIT,
   };
   VkImageViewCreateInfo ivci = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .pNext = &usage_ci,
      .image = meta->image,
      .viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY,
      .format = meta->storage_format,
      .subresourceRange = {
         .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
         .baseMipLevel = mip,
         .levelCount = 1,
         .baseArrayLayer = 0,
         .layerCount = layer_count,
      },
   };
   VkImageView view = VK_NULL_HANDLE;
   if (dev->dispatch_table.CreateImageView(vdev, &ivci, NULL, &view) != VK_SUCCESS)
      return VK_NULL_HANDLE;

   VkDescriptorSet ds = VK_NULL_HANDLE;
   VkDescriptorPool pool = VK_NULL_HANDLE;
   if (!maleoon_bc_alloc_ds_locked(dev, &ds, &pool)) {
      dev->dispatch_table.DestroyImageView(vdev, view, NULL);
      return VK_NULL_HANDLE;
   }

   VkDescriptorImageInfo dii = {
      .imageView = view,
      .imageLayout = VK_IMAGE_LAYOUT_GENERAL,
   };
   VkWriteDescriptorSet wds = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .dstSet = ds,
      .dstBinding = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
      .pImageInfo = &dii,
   };
   dev->dispatch_table.UpdateDescriptorSets(vdev, 1, &wds, 0, NULL);

   meta->storage_views[mip] = view;
   meta->storage_ds[mip] = ds;
   meta->storage_pool[mip] = pool;
   return ds;
}

static void
bc_free_img_meta_locked(struct maleoon_device *dev, struct maleoon_bc_img_meta *meta)
{
   VkDevice vdev = dev->dispatch_handle;
   for (int m = 0; m < MALEOON_BC_MAX_MIPS; m++) {
      if (meta->storage_ds[m] && meta->storage_pool[m])
         dev->dispatch_table.FreeDescriptorSets(vdev, meta->storage_pool[m], 1, &meta->storage_ds[m]);
      if (meta->storage_views[m])
         dev->dispatch_table.DestroyImageView(vdev, meta->storage_views[m], NULL);
   }
   free(meta);
}

void
maleoon_bc_image_destroy(struct maleoon_device *dev, VkImage image)
{
   if (!dev->bc_img_map || !image ||
       __atomic_load_n(&dev->bc_img_count, __ATOMIC_ACQUIRE) == 0)
      return;
   simple_mtx_lock(&dev->state_mutex);
   struct maleoon_bc_img_meta *meta =
      _mesa_hash_table_u64_search(dev->bc_img_map, (uint64_t)(uintptr_t)image);
   if (meta) {
      _mesa_hash_table_u64_remove(dev->bc_img_map, (uint64_t)(uintptr_t)image);
      __atomic_sub_fetch(&dev->bc_img_count, 1, __ATOMIC_RELEASE);
      bc_free_img_meta_locked(dev, meta);
   }
   simple_mtx_unlock(&dev->state_mutex);
}

void
maleoon_bc_device_destroy(struct maleoon_device *dev)
{
   VkDevice vdev = dev->dispatch_handle;
   if (dev->bc_img_map) {
      hash_table_u64_foreach(dev->bc_img_map, e) {
         bc_free_img_meta_locked(dev, e.data);
      }
      _mesa_hash_table_u64_destroy(dev->bc_img_map);
      dev->bc_img_map = NULL;
   }
   for (int i = 0; i < MALEOON_BC_PIPE_COUNT; i++) {
      if (dev->bc.pipelines[i])
         dev->dispatch_table.DestroyPipeline(vdev, dev->bc.pipelines[i], NULL);
   }
   for (uint32_t i = 0; i < dev->bc.n_pools; i++) {
      if (dev->bc.pools[i])
         dev->dispatch_table.DestroyDescriptorPool(vdev, dev->bc.pools[i], NULL);
   }
   if (dev->bc.layout)
      dev->dispatch_table.DestroyPipelineLayout(vdev, dev->bc.layout, NULL);
   if (dev->bc.dsl)
      dev->dispatch_table.DestroyDescriptorSetLayout(vdev, dev->bc.dsl, NULL);
   memset(&dev->bc, 0, sizeof(dev->bc));
}

bool
maleoon_bc_cmd_copy_buffer_to_image(struct maleoon_cmd_buffer *cb,
                                    VkBuffer srcBuffer,
                                    VkImage dstImage,
                                    VkImageLayout dstImageLayout,
                                    uint32_t regionCount,
                                    const VkBufferImageCopy *pRegions)
{
   struct maleoon_device *dev = cb->device;
   if (!dev->bc_img_map || !dstImage || !regionCount ||
       __atomic_load_n(&dev->bc_img_count, __ATOMIC_ACQUIRE) == 0)
      return false;

   simple_mtx_lock(&dev->state_mutex);
   struct maleoon_bc_img_meta *meta =
      _mesa_hash_table_u64_search(dev->bc_img_map, (uint64_t)(uintptr_t)dstImage);
   if (!meta) {
      simple_mtx_unlock(&dev->state_mutex);
      return false;
   }

   if (!maleoon_bc_ensure_init_locked(dev)) {
      simple_mtx_unlock(&dev->state_mutex);
      return true;
   }

   /* Query 48-bit GPU BDA of srcBuffer lazily (valid once memory is bound) */
   VkDeviceAddress buf_bda = 0;
   if (dev->buf_map) {
      struct maleoon_buf_meta *bm =
         _mesa_hash_table_u64_search(dev->buf_map, (uint64_t)(uintptr_t)srcBuffer);
      if (bm && bm->has_bda)
         buf_bda = bm->bda;
   }
   if (!buf_bda && dev->dispatch_table.GetBufferDeviceAddress) {
      VkBufferDeviceAddressInfo bdai = {
         .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
         .buffer = srcBuffer,
      };
      buf_bda = dev->dispatch_table.GetBufferDeviceAddress(dev->dispatch_handle, &bdai);
      if (buf_bda && dev->buf_map) {
         struct maleoon_buf_meta *bm =
            _mesa_hash_table_u64_search(dev->buf_map, (uint64_t)(uintptr_t)srcBuffer);
         if (bm) {
            bm->bda = buf_bda;
            bm->has_bda = true;
         }
      }
   }

   enum maleoon_bc_pipe_id pid;
   uint32_t mode;
   bc_select_pipe_and_mode(meta->bc_format, &pid, &mode);
   VkPipeline pipe = dev->bc.pipelines[pid];
   VkPipelineLayout layout = dev->bc.layout;
   VkImageType img_type = meta->image_type;

   /* Prepare per-region storage descriptor sets while holding state_mutex */
   VkDescriptorSet stack_ds[16];
   VkDescriptorSet *region_ds = regionCount <= 16 ? stack_ds : calloc(regionCount, sizeof(*region_ds));
   for (uint32_t i = 0; i < regionCount; i++) {
      region_ds[i] = maleoon_bc_get_mip_ds_locked(dev, meta, pRegions[i].imageSubresource.mipLevel);
   }
   simple_mtx_unlock(&dev->state_mutex);

   if (!buf_bda) {
      MLOG("BC copy skipped: srcBuffer %p has no BDA", (void *)srcBuffer);
      if (region_ds != stack_ds) free(region_ds);
      return true;
   }

   VkCommandBuffer vcb = cb->dispatch_handle;
   dev->dispatch_table.CmdBindPipeline(vcb, VK_PIPELINE_BIND_POINT_COMPUTE, pipe);

   for (uint32_t i = 0; i < regionCount; i++) {
      const VkBufferImageCopy *reg = &pRegions[i];
      if (!region_ds[i] || !reg->imageExtent.width || !reg->imageExtent.height)
         continue;

      uint32_t mip = reg->imageSubresource.mipLevel;
      uint32_t base_layer = (img_type == VK_IMAGE_TYPE_3D) ? 0 : reg->imageSubresource.baseArrayLayer;
      uint32_t layer_cnt = (img_type == VK_IMAGE_TYPE_3D) ? 1 : reg->imageSubresource.layerCount;
      uint32_t dst_z = (img_type == VK_IMAGE_TYPE_3D) ?
                       (uint32_t)reg->imageOffset.z : reg->imageSubresource.baseArrayLayer;
      uint32_t z_cnt = (img_type == VK_IMAGE_TYPE_3D) ?
                       reg->imageExtent.depth : reg->imageSubresource.layerCount;
      if (!z_cnt) z_cnt = 1;

      /* Transition target subresource to GENERAL for compute imageStore */
      VkImageMemoryBarrier pre = {
         .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
         .srcAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
         .dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
         .oldLayout = dstImageLayout,
         .newLayout = VK_IMAGE_LAYOUT_GENERAL,
         .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
         .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
         .image = dstImage,
         .subresourceRange = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .baseMipLevel = mip,
            .levelCount = 1,
            .baseArrayLayer = base_layer,
            .layerCount = layer_cnt,
         },
      };
      dev->dispatch_table.CmdPipelineBarrier(
         vcb,
         VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
         VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
         0, 0, NULL, 0, NULL, 1, &pre);

      uint32_t row_texels = reg->bufferRowLength ? reg->bufferRowLength : reg->imageExtent.width;
      uint32_t img_h = reg->bufferImageHeight ? reg->bufferImageHeight : reg->imageExtent.height;
      uint32_t row_blocks = (row_texels + 3u) >> 2u;
      uint32_t slice_blocks = row_blocks * ((img_h + 3u) >> 2u);
      uint64_t addr = buf_bda + reg->bufferOffset;

      struct maleoon_bc_pc pc = {
         .src_bda_lo = (uint32_t)(addr & 0xFFFFFFFFULL),
         .src_bda_hi = (uint32_t)(addr >> 32),
         .src_word_off = 0,
         .row_blocks = row_blocks,
         .slice_blocks = slice_blocks,
         .dst_x = (uint32_t)reg->imageOffset.x,
         .dst_y = (uint32_t)reg->imageOffset.y,
         .dst_z = dst_z,
         .width = reg->imageExtent.width,
         .height = reg->imageExtent.height,
         .mode = mode,
         .pad = 0,
      };

      dev->dispatch_table.CmdBindDescriptorSets(
         vcb, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &region_ds[i], 0, NULL);
      dev->dispatch_table.CmdPushConstants(
         vcb, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(pc), &pc);
      dev->dispatch_table.CmdDispatch(
         vcb, (pc.width + 7u) >> 3u, (pc.height + 7u) >> 3u, z_cnt);

      /* Transition back to caller's expected dstImageLayout */
      VkImageMemoryBarrier post = {
         .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
         .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
         .dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
         .oldLayout = VK_IMAGE_LAYOUT_GENERAL,
         .newLayout = dstImageLayout,
         .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
         .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
         .image = dstImage,
         .subresourceRange = pre.subresourceRange,
      };
      dev->dispatch_table.CmdPipelineBarrier(
         vcb,
         VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
         VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
         0, 0, NULL, 0, NULL, 1, &post);
   }

   /* Restore caller's previously bound compute pipeline & descriptor sets */
   if (cb->bound_comp_pipe) {
      dev->dispatch_table.CmdBindPipeline(vcb, VK_PIPELINE_BIND_POINT_COMPUTE, cb->bound_comp_pipe);
      if (cb->bound_comp_layout && cb->bound_comp_ds[0]) {
         dev->dispatch_table.CmdBindDescriptorSets(
            vcb, VK_PIPELINE_BIND_POINT_COMPUTE, cb->bound_comp_layout,
            0, 1, &cb->bound_comp_ds[0],
            cb->bound_comp_dyn_count[0], cb->bound_comp_dyn_off[0]);
      }
   }

   if (region_ds != stack_ds) free(region_ds);
   return true;
}

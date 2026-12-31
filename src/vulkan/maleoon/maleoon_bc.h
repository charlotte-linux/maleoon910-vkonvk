/*
 * Copyright © 2026 charlotte-linux / maleoon910-vkonvk contributors
 * SPDX-License-Identifier: MIT
 */

#ifndef MALEOON_BC_H
#define MALEOON_BC_H

#include <stdbool.h>
#include <stdint.h>
#include <vulkan/vulkan.h>

struct maleoon_device;
struct maleoon_cmd_buffer;

enum maleoon_bc_pipe_id {
   MALEOON_BC_PIPE_BC123 = 0,
   MALEOON_BC_PIPE_BC4_UNORM,
   MALEOON_BC_PIPE_BC4_SNORM,
   MALEOON_BC_PIPE_BC5_UNORM,
   MALEOON_BC_PIPE_BC5_SNORM,
   MALEOON_BC_PIPE_BC6H,
   MALEOON_BC_PIPE_BC7,
   MALEOON_BC_PIPE_COUNT,
};

#define MALEOON_BC_MAX_MIPS  16
#define MALEOON_BC_MAX_POOLS 16

struct maleoon_bc_img_meta {
   VkImage image;
   VkFormat bc_format;
   VkFormat backing_format;
   VkFormat storage_format;
   VkImageType image_type;
   VkImageUsageFlags app_usage;
   VkExtent3D extent;
   uint32_t mip_levels;
   uint32_t array_layers;
   bool is_srgb;
   VkImageView storage_views[MALEOON_BC_MAX_MIPS];
   VkDescriptorSet storage_ds[MALEOON_BC_MAX_MIPS];
   VkDescriptorPool storage_pool[MALEOON_BC_MAX_MIPS];
};

struct maleoon_bc_state {
   bool initialized;
   bool failed;
   VkDescriptorSetLayout dsl;
   VkPipelineLayout layout;
   VkPipeline pipelines[MALEOON_BC_PIPE_COUNT];
   VkDescriptorPool pools[MALEOON_BC_MAX_POOLS];
   uint32_t n_pools;
};

static inline bool
maleoon_format_is_bc(VkFormat fmt)
{
   return fmt >= VK_FORMAT_BC1_RGB_UNORM_BLOCK &&
          fmt <= VK_FORMAT_BC7_SRGB_BLOCK;
}

VkFormat maleoon_bc_backing_format(VkFormat bc_fmt);
VkFormat maleoon_bc_storage_format(VkFormat bc_fmt);
bool maleoon_bc_is_srgb(VkFormat bc_fmt);

void maleoon_bc_device_destroy(struct maleoon_device *dev);
void maleoon_bc_image_destroy(struct maleoon_device *dev, VkImage image);

bool maleoon_bc_cmd_copy_buffer_to_image(struct maleoon_cmd_buffer *cb,
                                         VkBuffer srcBuffer,
                                         VkImage dstImage,
                                         VkImageLayout dstImageLayout,
                                         uint32_t regionCount,
                                         const VkBufferImageCopy *pRegions);

#endif /* MALEOON_BC_H */

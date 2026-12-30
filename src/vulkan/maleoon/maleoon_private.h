/*
 * Copyright © 2026 charlotte-linux / maleoon910-vkonvk contributors
 * SPDX-License-Identifier: MIT
 */

#ifndef MALEOON_PRIVATE_H
#define MALEOON_PRIVATE_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util/list.h"
#include "util/simple_mtx.h"
#include "util/hash_table.h"

#include "vk_alloc.h"
#include "vk_command_buffer.h"
#include "vk_device.h"
#include "vk_instance.h"
#include "vk_log.h"
#include "vk_object.h"
#include "vk_physical_device.h"
#include "vk_queue.h"
#include "vk_dispatch_table.h"
#include "vk_extensions.h"
#include "vk_util.h"
#include "wsi_common.h"

#include "maleoon_entrypoints.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MALEOON_MAX_IMGS   2048
#define MALEOON_MAX_VIEWS  2048
#define MALEOON_MAX_RPS    256
#define MALEOON_MAX_FBS    256
#define MALEOON_MAX_TMPLS  128

bool maleoon_debug_enabled(void);

#define MLOG(fmt, ...) do { \
   if (maleoon_debug_enabled()) \
      fprintf(stderr, "[maleoon-vkonvk] " fmt "\n", ##__VA_ARGS__); \
} while (0)

struct maleoon_instance {
   struct vk_instance vk;

   VkInstance dispatch_handle;
   struct vk_instance_dispatch_table dispatch_table;
};

VK_DEFINE_HANDLE_CASTS(maleoon_instance, vk.base, VkInstance,
                       VK_OBJECT_TYPE_INSTANCE)

struct maleoon_physical_device {
   struct vk_physical_device vk;

   struct maleoon_instance *instance;
   VkPhysicalDevice dispatch_handle;
   struct vk_physical_device_dispatch_table dispatch_table;
   struct vk_device_extension_table base_supported_extensions;

   struct wsi_device wsi_device;
   VkPhysicalDeviceMemoryProperties memory_properties;
   uint32_t api_version;
};

VK_DEFINE_HANDLE_CASTS(maleoon_physical_device, vk.base, VkPhysicalDevice,
                       VK_OBJECT_TYPE_PHYSICAL_DEVICE)

struct maleoon_device;

struct maleoon_queue {
   struct vk_queue vk;
   struct maleoon_device *device;
   VkQueue dispatch_handle;
};

VK_DEFINE_HANDLE_CASTS(maleoon_queue, vk.base, VkQueue,
                       VK_OBJECT_TYPE_QUEUE)

struct maleoon_cmd_buffer {
   struct vk_object_base base;
   struct maleoon_device *device;
   VkCommandPool pool;
   VkCommandBuffer dispatch_handle;
   struct list_head link;
};

VK_DEFINE_HANDLE_CASTS(maleoon_cmd_buffer, base, VkCommandBuffer,
                       VK_OBJECT_TYPE_COMMAND_BUFFER)

struct maleoon_img_meta {
   VkImage img;
   VkFormat format;
   VkSampleCountFlagBits samples;
   uint32_t width;
   uint32_t height;
};

struct maleoon_view_meta {
   VkImageView view;
   VkImage img;
   VkFormat format;
   VkSampleCountFlagBits samples;
   uint32_t width;
   uint32_t height;
};

struct maleoon_rp_key {
   uint32_t n_color;
   VkFormat c_fmt[8];
   VkSampleCountFlagBits c_samp[8];
   VkAttachmentLoadOp c_load[8];
   VkAttachmentStoreOp c_store[8];
   VkImageLayout c_lay[8];
   uint8_t c_has_resolve[8];
   VkFormat ds_fmt;
   VkSampleCountFlagBits ds_samp;
   VkAttachmentLoadOp d_load;
   VkAttachmentStoreOp d_store;
   VkAttachmentLoadOp s_load;
   VkAttachmentStoreOp s_store;
   VkImageLayout ds_lay;
};

struct maleoon_rp_entry {
   struct maleoon_rp_key key;
   VkRenderPass rp;
};

struct maleoon_fb_entry {
   VkRenderPass rp;
   uint32_t n_att;
   uint32_t width;
   uint32_t height;
   uint32_t layers;
   VkImageView views[17];
   VkFramebuffer fb;
};

struct maleoon_tmpl_meta {
   VkDescriptorUpdateTemplate tmpl;
   uint32_t count;
   VkDescriptorUpdateTemplateEntry *entries;
   size_t max_bytes;
};

struct maleoon_device {
   struct vk_device vk;

   struct maleoon_physical_device *physical;
   VkDevice dispatch_handle;
   struct vk_device_dispatch_table dispatch_table;

   struct maleoon_queue *graphics_queue;

   simple_mtx_t cmd_mutex;
   struct list_head cmd_buffers;

   simple_mtx_t state_mutex;

   /* Dummy zeroed resources for VK_EXT_robustness2 nullDescriptor */
   VkBuffer dummy_buf;
   VkDeviceMemory dummy_buf_mem;
   VkBufferView dummy_buf_view;
   VkImage dummy_img;
   VkDeviceMemory dummy_img_mem;
   VkImageView dummy_img_view;
   VkSampler dummy_sampler;

   /* Dynamic rendering / image / template side tables */
   struct maleoon_img_meta imgs[MALEOON_MAX_IMGS];
   struct maleoon_view_meta views[MALEOON_MAX_VIEWS];
   struct maleoon_rp_entry rps[MALEOON_MAX_RPS];
   uint32_t n_rps;
   struct maleoon_fb_entry fbs[MALEOON_MAX_FBS];
   uint32_t n_fbs;
   struct maleoon_tmpl_meta tmpls[MALEOON_MAX_TMPLS];
};

VK_DEFINE_HANDLE_CASTS(maleoon_device, vk.base, VkDevice,
                       VK_OBJECT_TYPE_DEVICE)

/* Vendor loader hooks (maleoon_instance.c) */
bool maleoon_vendor_init(void);
PFN_vkGetInstanceProcAddr maleoon_vendor_gipa(void);
VkResult maleoon_enumerate_physical_devices(struct vk_instance *_instance);
void maleoon_destroy_physical_device(struct vk_physical_device *_pdevice);

/* Shared helpers (maleoon_device.c / maleoon_render_pass.c) */
VkExternalMemoryHandleTypeFlags maleoon_translate_handle_types(VkExternalMemoryHandleTypeFlags ht);
VkRenderPass maleoon_get_or_create_rp(struct maleoon_device *dev, const struct maleoon_rp_key *k);
VkFramebuffer maleoon_get_or_create_fb(struct maleoon_device *dev, VkRenderPass rp,
                                       uint32_t n_att, const VkImageView *views,
                                       uint32_t w, uint32_t h, uint32_t layers);
bool maleoon_lookup_view(struct maleoon_device *dev, VkImageView view, struct maleoon_view_meta *out);

extern const struct vk_instance_extension_table maleoon_instance_extensions;
extern const struct vk_device_extension_table maleoon_emulated_device_extensions;
extern const struct vk_device_extension_table maleoon_filtered_device_extensions;

#ifdef __cplusplus
}
#endif

#endif /* MALEOON_PRIVATE_H */

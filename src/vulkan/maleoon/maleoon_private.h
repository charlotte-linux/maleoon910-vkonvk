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
#include "maleoon_spirv.h"
#include "maleoon_bc.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MALEOON_AUX_RING_SIZE  (1u * 1024u * 1024u)
#define MALEOON_AUX_SLOT_ALIGN 512u
#define MALEOON_FAKE_QPOOL_TAG 0x4d414c5100000000ULL
#define MALEOON_MAX_TBDR_DS    512
#define MALEOON_MAX_PUSH_DESCS 32

static inline VkImageLayout
maleoon_sanitize_image_layout(VkImageLayout layout)
{
   if (layout == VK_IMAGE_LAYOUT_ATTACHMENT_FEEDBACK_LOOP_OPTIMAL_EXT)
      return VK_IMAGE_LAYOUT_GENERAL;
   return layout;
}

static inline VkAttachmentLoadOp
maleoon_sanitize_load_op(VkAttachmentLoadOp op)
{
   return (op == VK_ATTACHMENT_LOAD_OP_NONE) ? VK_ATTACHMENT_LOAD_OP_LOAD : op;
}

static inline VkAttachmentStoreOp
maleoon_sanitize_store_op(VkAttachmentStoreOp op)
{
   return (op == VK_ATTACHMENT_STORE_OP_NONE) ? VK_ATTACHMENT_STORE_OP_STORE : op;
}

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
   simple_mtx_t submit_mutex;
};

VK_DEFINE_HANDLE_CASTS(maleoon_queue, vk.base, VkQueue,
                       VK_OBJECT_TYPE_QUEUE)

struct maleoon_shader_meta {
   uint32_t *words;
   size_t nwords;
   bool has_xfb;
   bool has_index1;
};

struct maleoon_buf_meta {
   VkDeviceSize size;
   VkDeviceAddress bda;
   bool has_bda;
   uint32_t xfb_counter_bytes;
};

struct maleoon_layout_meta {
   uint32_t set_count;
   VkDescriptorSetLayout sets[6];
   uint32_t pc_max;
};

struct maleoon_pipe_meta {
   VkPipelineLayout layout;
   VkPrimitiveTopology topology;
   bool has_div;
   bool has_xfb;
   uint32_t xfb_strides[MALEOON_MAX_XFB_BUFS];
   uint32_t binding_strides[16];
   bool tbdr_blend;
   VkPipelineLayout tbdr_layout;
   uint32_t tbdr_set;
};

struct maleoon_qpool_meta {
   VkQueryType type;
   uint32_t count;
   uint64_t *written;
   uint64_t *generated;
};

struct maleoon_push_slot {
   uint32_t binding;
   uint32_t array_elem;
   uint32_t count;
   VkDescriptorType type;
   VkDescriptorImageInfo *img_info;
   VkDescriptorBufferInfo *buf_info;
   VkBufferView *texel_views;
};

struct maleoon_push_state {
   VkDescriptorSetLayout dsl;
   uint32_t set;
   struct maleoon_push_slot slots[MALEOON_MAX_PUSH_DESCS];
   uint32_t n_slots;
};

#define MALEOON_PUSH_MAX_BANKS 8

struct maleoon_push_dsl_bank {
   VkDescriptorSetLayout dsl;
   VkDescriptorSet *sets;
   uint32_t count;
   uint32_t cap;
   uint32_t cursor;
};

struct maleoon_cmd_buffer {
   struct vk_object_base base;
   struct maleoon_device *device;
   VkCommandPool pool;
   VkCommandBuffer dispatch_handle;
   struct list_head link;

   /* Per-command-buffer persistent VK_KHR_push_descriptor pools & per-DSL set banks */
   VkDescriptorPool *push_pools;
   uint32_t n_push_pools;
   uint32_t cap_push_pools;
   uint32_t cur_push_pool;
   struct maleoon_push_dsl_bank push_banks[MALEOON_PUSH_MAX_BANKS];
   uint32_t n_push_banks;
   struct maleoon_push_state push_state[2]; /* 0 = graphics, 1 = compute */

   /* Active graphics draw / divisor / XFB / TBDR state */
   VkPipeline bound_gfx_pipe;
   struct maleoon_pipe_meta bound_pipe;
   bool has_bound_pipe;

   VkBuffer vbo_buf[16];
   VkDeviceSize vbo_off[16];
   uint32_t vbo_stride[16];
   bool vbo_has_dyn_stride[16];

   VkBuffer xfb_buf[MALEOON_MAX_XFB_BUFS];
   VkDeviceSize xfb_off[MALEOON_MAX_XFB_BUFS];
   VkDeviceSize xfb_size[MALEOON_MAX_XFB_BUFS];
   uint32_t xfb_cursor[MALEOON_MAX_XFB_BUFS];
   bool xfb_active;

   /* Pending vkCmdUpdateBuffer writes for XFB counter buffers (flushed after EndRenderPass) */
   VkBuffer xfb_upd_buf[16];
   VkDeviceSize xfb_upd_off[16];
   uint32_t xfb_upd_val[16];
   uint32_t n_xfb_upd;

   VkQueryPool active_xfb_qpool;
   uint32_t active_xfb_query;
   bool xfb_query_active;

   bool in_render_pass;
   VkImageView active_color_views[MALEOON_MAX_COLOR_ATT];
   uint32_t active_n_color;

   /* Tracked compute bind state (restored after internal BC compute decode) */
   VkPipeline bound_comp_pipe;
   VkPipelineLayout bound_comp_layout;
   VkDescriptorSet bound_comp_ds[1];
   uint32_t bound_comp_dyn_count[1];
   uint32_t bound_comp_dyn_off[1][16];

   /* Tracked EDS1/EDS2 dynamic state interacting with XFB */
   VkPrimitiveTopology dyn_topology;
   bool has_dyn_topology;
   VkBool32 dyn_rast_discard;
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
   uint64_t view_id;
   bool used_in_fb;
};

struct maleoon_rp_key {
   uint32_t n_color;
   VkFormat c_fmt[8];
   VkSampleCountFlagBits c_samp[8];
   VkAttachmentLoadOp c_load[8];
   VkAttachmentStoreOp c_store[8];
   VkImageLayout c_lay[8];
   VkFormat ds_fmt;
   VkSampleCountFlagBits ds_samp;
   VkAttachmentLoadOp d_load;
   VkAttachmentStoreOp d_store;
   VkAttachmentLoadOp s_load;
   VkAttachmentStoreOp s_store;
   VkImageLayout ds_lay;
   uint8_t c_has_resolve[8];
};

struct maleoon_rp_entry {
   struct maleoon_rp_key key;
   VkRenderPass rp;
};

struct maleoon_fb_key {
   VkRenderPass rp;
   uint64_t view_ids[17];
   uint32_t n_att;
   uint32_t width;
   uint32_t height;
   uint32_t layers;
};

struct maleoon_fb_entry {
   struct maleoon_fb_key key;
   VkImageView views[17];
   VkFramebuffer fb;
};

struct maleoon_tmpl_meta {
   VkDescriptorUpdateTemplate tmpl;
   uint32_t count;
   VkDescriptorUpdateTemplateEntry *entries;
   size_t max_bytes;
   bool is_push;
   VkPipelineBindPoint push_bind_point;
   VkDescriptorSetLayout push_dsl;
   uint32_t push_set;
};

struct maleoon_tbdr_ds_entry {
   VkImageView view;
   VkDescriptorSet ds;
};

struct maleoon_export_img_meta {
   VkFormat format;
   uint32_t width;
   uint32_t height;
};

struct maleoon_cma_mem {
   int dmabuf_fd;
   VkDeviceSize size;
   void *mapped_ptr;
   bool is_imported;
};

struct maleoon_device {
   struct vk_device vk;

   struct maleoon_physical_device *physical;
   VkDevice dispatch_handle;
   struct vk_device_dispatch_table dispatch_table;

   struct maleoon_queue *graphics_queue;

   simple_mtx_t cmd_mutex;
   struct list_head cmd_buffers;

   /* Non-nested fine-grained locks to eliminate hot-path contention:
    * - tmpl_mutex: tmpl_map (UpdateDescriptorSetWithTemplate)
    * - pipe_mutex: pipe_map, layout_map, deferred_pl_layouts (CmdBindPipeline)
    * - rp_mutex:   rp_map, fb_map (CmdBeginRendering / DestroyImageView)
    * - state_mutex: remaining metadata maps and lazy resource init */
   simple_mtx_t state_mutex;
   simple_mtx_t tmpl_mutex;
   simple_mtx_t pipe_mutex;
   simple_mtx_t rp_mutex;

   /* Dummy zeroed resources for VK_EXT_robustness2 nullDescriptor */
   VkBuffer dummy_buf;
   VkDeviceMemory dummy_buf_mem;
   VkBufferView dummy_buf_view;
   VkImage dummy_img;
   VkDeviceMemory dummy_img_mem;
   VkImageView dummy_img_view;
   VkSampler dummy_sampler;
   VkDeviceMemory dummy_dmabuf_mem;
   int dummy_dmabuf_fd;

   /* Persistently-mapped GPU BDA ring buffer for VS-BDA divisor/XFB aux metadata */
   VkBuffer aux_buf;
   VkDeviceMemory aux_mem;
   VkDeviceAddress aux_bda;
   uint8_t *aux_ptr;
   uint32_t aux_cursor;

   /* Reserved TBDR subpassInput descriptor infrastructure (dualSrcBlend / logicOp) */
   VkDescriptorSetLayout tbdr_dsl;
   VkDescriptorSetLayout empty_dsl;
   VkDescriptorPool tbdr_pool;
   struct maleoon_tbdr_ds_entry tbdr_ds_cache[MALEOON_MAX_TBDR_DS];
   uint32_t tbdr_ds_next;

   /* Dynamic state side tables (protected by state_mutex) */
   struct hash_table_u64 *shader_map;
   struct hash_table_u64 *buf_map;
   struct hash_table_u64 *layout_map;
   struct hash_table_u64 *pipe_map;
   struct hash_table_u64 *qpool_map;
   struct hash_table_u64 *bc_img_map;
   struct hash_table_u64 *export_img_map;
   struct hash_table_u64 *cma_mem_map;
   struct hash_table_u64 *img_map;
   struct hash_table_u64 *view_map;
   struct hash_table_u64 *tmpl_map;
   uint64_t fake_qpool_seq;
   uint64_t view_seq;

   /* Lockless fast-path counters (updated under corresponding mutex) */
   uint32_t special_pipe_count;
   uint32_t bc_img_count;
   uint32_t cma_mem_count;
   uint32_t imported_mem_count;

   /* Reusable hardware sync_file semaphores for compositor DMA-BUF implicit-sync bridge */
   VkSemaphore sync_export_sem;
   VkSemaphore sync_wait_sem;

   /* GPU Compute BC1–BC7 decoding state */
   struct maleoon_bc_state bc;

   /* Dynamic rendering / render pass / framebuffer O(1) caches (protected by rp_mutex) */
   struct hash_table *rp_map;
   struct hash_table *fb_map;

   /* Deferred layout destruction: libhvgr.so stores raw unrefcounted
    * Core::DescriptorSetLayout* / PipelineLayout* pointers inside live
    * DescriptorSets and DescriptorUpdateTemplates, causing UAF SIGSEGV when
    * Vulkan apps (e.g. Mesa Zink multi-context plasmashell) legally destroy a
    * layout while descriptor sets or templates created from it are still live. */
   VkDescriptorSetLayout *deferred_dsls;
   uint32_t n_deferred_dsls;
   uint32_t cap_deferred_dsls;
   VkPipelineLayout *deferred_pl_layouts;
   uint32_t n_deferred_pl_layouts;
   uint32_t cap_deferred_pl_layouts;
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
void maleoon_ensure_aux_ring(struct maleoon_device *dev);
VkDeviceAddress maleoon_lookup_buf_bda(struct maleoon_device *dev, VkBuffer buf, VkDeviceSize *out_size);
void maleoon_flush_xfb_counter_updates(struct maleoon_cmd_buffer *cb);
VkRenderPass maleoon_get_or_create_rp(struct maleoon_device *dev, const struct maleoon_rp_key *k);
VkFramebuffer maleoon_get_or_create_fb(struct maleoon_device *dev,
                                       const struct maleoon_fb_key *fk,
                                       const VkImageView *views);
void maleoon_init_rp_fb_caches(struct maleoon_device *dev);
void maleoon_evict_fbs_for_view(struct maleoon_device *dev, VkImageView imageView);
void maleoon_destroy_rp_fb_caches(struct maleoon_device *dev);
bool maleoon_lookup_view(struct maleoon_device *dev, VkImageView view, struct maleoon_view_meta *out);

extern const struct vk_instance_extension_table maleoon_instance_extensions;
extern const struct vk_device_extension_table maleoon_emulated_device_extensions;
extern const struct vk_device_extension_table maleoon_filtered_device_extensions;

#ifdef __cplusplus
}
#endif

#endif /* MALEOON_PRIVATE_H */

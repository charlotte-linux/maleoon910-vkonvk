/*
 * Copyright © 2026 charlotte-linux / maleoon910-vkonvk contributors
 * SPDX-License-Identifier: MIT
 */

#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <linux/dma-buf.h>
#include <linux/sync_file.h>
#include "drm-uapi/drm.h"
#include "drm-uapi/drm_mode.h"

#include "maleoon_private.h"
#include "maleoon_entrypoints.h"
#include "maleoon_trampolines.h"
#include "vk_common_entrypoints.h"
#include "wsi_common_private.h"

VkExternalMemoryHandleTypeFlags
maleoon_translate_handle_types(VkExternalMemoryHandleTypeFlags ht)
{
   if (ht & VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT) {
      ht &= ~VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
      ht |= VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
   }
   return ht;
}

static bool
is_emulated_device_feature_stype(VkStructureType st)
{
   return st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_4_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_5_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROVOKING_VERTEX_FEATURES_EXT ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CUSTOM_BORDER_COLOR_FEATURES_EXT ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINE_RASTERIZATION_FEATURES_EXT ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_CLIP_ENABLE_FEATURES_EXT ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRIMITIVE_TOPOLOGY_LIST_RESTART_FEATURES_EXT ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_ATTRIBUTE_DIVISOR_FEATURES_EXT ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TRANSFORM_FEEDBACK_FEATURES_EXT ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_LOCAL_READ_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_ROBUSTNESS_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_2_FEATURES_EXT ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRIVATE_DATA_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_CREATION_CACHE_CONTROL_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DEMOTE_TO_HELPER_INVOCATION_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_TERMINATE_INVOCATION_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ZERO_INITIALIZE_WORKGROUP_MEMORY_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_INTEGER_DOT_PRODUCT_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ATTACHMENT_FEEDBACK_LOOP_LAYOUT_FEATURES_EXT ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_NON_SEAMLESS_CUBE_MAP_FEATURES_EXT ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_6_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_SUBGROUP_ROTATE_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT_CONTROLS_2_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_EXPECT_ASSUME_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_HOST_IMAGE_COPY_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_PROTECTED_ACCESS_FEATURES ||
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_ROBUSTNESS_FEATURES;
}

static uint32_t
find_host_mem_type(const VkPhysicalDeviceMemoryProperties *mp, uint32_t bits)
{
   VkMemoryPropertyFlags want =
      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
   for (uint32_t i = 0; i < mp->memoryTypeCount; i++) {
      if ((bits & (1u << i)) && (mp->memoryTypes[i].propertyFlags & want) == want)
         return i;
   }
   for (uint32_t i = 0; i < mp->memoryTypeCount; i++) {
      if ((bits & (1u << i)) && (mp->memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT))
         return i;
   }
   return 0;
}

void
maleoon_ensure_aux_ring(struct maleoon_device *dev)
{
   if (dev->aux_ptr)
      return;
   simple_mtx_lock(&dev->state_mutex);
   if (dev->aux_ptr) {
      simple_mtx_unlock(&dev->state_mutex);
      return;
   }
   VkDevice vdev = dev->dispatch_handle;
   VkBufferCreateInfo bci = {
      .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
      .size = MALEOON_AUX_RING_SIZE,
      .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
               VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
   };
   if (dev->dispatch_table.CreateBuffer(vdev, &bci, NULL, &dev->aux_buf) != VK_SUCCESS) {
      simple_mtx_unlock(&dev->state_mutex);
      return;
   }

   VkMemoryRequirements mr = {0};
   dev->dispatch_table.GetBufferMemoryRequirements(vdev, dev->aux_buf, &mr);
   /* Note: libhvgr.so assigns native GPU VAs to standard allocations without
    * VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT; omitting that flag avoids hvgr's
    * 4G-VA zone (hvgr_mem_4gva.c), which has an mmap_lock <-> mem_lock AB-BA
    * deadlock under concurrent memory-purge! */
   VkMemoryAllocateInfo mai = {
      .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize = mr.size,
      .memoryTypeIndex = find_host_mem_type(&dev->physical->memory_properties, mr.memoryTypeBits),
   };
   if (dev->dispatch_table.AllocateMemory(vdev, &mai, NULL, &dev->aux_mem) != VK_SUCCESS) {
      simple_mtx_unlock(&dev->state_mutex);
      return;
   }

   if (dev->dispatch_table.BindBufferMemory(vdev, dev->aux_buf, dev->aux_mem, 0) != VK_SUCCESS) {
      simple_mtx_unlock(&dev->state_mutex);
      return;
   }

   VkBufferDeviceAddressInfo bdai = {
      .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
      .buffer = dev->aux_buf,
   };
   if (dev->dispatch_table.GetBufferDeviceAddress)
      dev->aux_bda = dev->dispatch_table.GetBufferDeviceAddress(vdev, &bdai);

   void *ptr = NULL;
   if (dev->dispatch_table.MapMemory(vdev, dev->aux_mem, 0, MALEOON_AUX_RING_SIZE, 0, &ptr) == VK_SUCCESS && ptr) {
      memset(ptr, 0, MALEOON_AUX_RING_SIZE);
      __sync_synchronize();
      dev->aux_ptr = (uint8_t *)ptr;
   }
   MLOG("Aux BDA ring ready (lazy): size=%u bda=0x%llx", MALEOON_AUX_RING_SIZE, (unsigned long long)dev->aux_bda);
   simple_mtx_unlock(&dev->state_mutex);
}

static void
maleoon_init_dummy_resources(struct maleoon_device *dev)
{
   VkDevice vdev = dev->dispatch_handle;

   VkBufferCreateInfo bci = {
      .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
      .size = 4096,
      .usage = VK_BUFFER_USAGE_UNIFORM_TEXEL_BUFFER_BIT |
               VK_BUFFER_USAGE_STORAGE_TEXEL_BUFFER_BIT |
               VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT |
               VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
               VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
               VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
   };
   if (dev->dispatch_table.CreateBuffer(vdev, &bci, NULL, &dev->dummy_buf) == VK_SUCCESS) {
      VkMemoryRequirements mr = {0};
      dev->dispatch_table.GetBufferMemoryRequirements(vdev, dev->dummy_buf, &mr);
      VkMemoryAllocateInfo mai = {
         .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
         .allocationSize = mr.size,
         .memoryTypeIndex = 0,
      };
      if (dev->dispatch_table.AllocateMemory(vdev, &mai, NULL, &dev->dummy_buf_mem) == VK_SUCCESS) {
         void *p = NULL;
         if (dev->dispatch_table.MapMemory(vdev, dev->dummy_buf_mem, 0, mr.size, 0, &p) == VK_SUCCESS && p) {
            memset(p, 0, mr.size);
            dev->dispatch_table.UnmapMemory(vdev, dev->dummy_buf_mem);
         }
         dev->dispatch_table.BindBufferMemory(vdev, dev->dummy_buf, dev->dummy_buf_mem, 0);
         VkBufferViewCreateInfo bvci = {
            .sType = VK_STRUCTURE_TYPE_BUFFER_VIEW_CREATE_INFO,
            .buffer = dev->dummy_buf,
            .format = VK_FORMAT_R8G8B8A8_UNORM,
            .offset = 0,
            .range = 4096,
         };
         dev->dispatch_table.CreateBufferView(vdev, &bvci, NULL, &dev->dummy_buf_view);
      }
   }

   VkImageCreateInfo ici = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
      .imageType = VK_IMAGE_TYPE_2D,
      .format = VK_FORMAT_R8G8B8A8_UNORM,
      .extent = { 1, 1, 1 },
      .mipLevels = 1,
      .arrayLayers = 1,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .tiling = VK_IMAGE_TILING_LINEAR,
      .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT |
               VK_IMAGE_USAGE_SAMPLED_BIT |
               VK_IMAGE_USAGE_STORAGE_BIT |
               VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
   };
   if (dev->dispatch_table.CreateImage(vdev, &ici, NULL, &dev->dummy_img) == VK_SUCCESS) {
      VkMemoryRequirements mr = {0};
      dev->dispatch_table.GetImageMemoryRequirements(vdev, dev->dummy_img, &mr);
      VkMemoryAllocateInfo mai = {
         .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
         .allocationSize = mr.size,
         .memoryTypeIndex = 0,
      };
      if (dev->dispatch_table.AllocateMemory(vdev, &mai, NULL, &dev->dummy_img_mem) == VK_SUCCESS) {
         void *p = NULL;
         if (dev->dispatch_table.MapMemory(vdev, dev->dummy_img_mem, 0, mr.size, 0, &p) == VK_SUCCESS && p) {
            memset(p, 0, mr.size);
            dev->dispatch_table.UnmapMemory(vdev, dev->dummy_img_mem);
         }
         dev->dispatch_table.BindImageMemory(vdev, dev->dummy_img, dev->dummy_img_mem, 0);
         VkImageViewCreateInfo ivci = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = dev->dummy_img,
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = VK_FORMAT_R8G8B8A8_UNORM,
            .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 },
         };
         dev->dispatch_table.CreateImageView(vdev, &ivci, NULL, &dev->dummy_img_view);
      }
   }

   VkSamplerCreateInfo sci = {
      .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
      .maxLod = 1.0f,
   };
   dev->dispatch_table.CreateSampler(vdev, &sci, NULL, &dev->dummy_sampler);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateDevice(VkPhysicalDevice physicalDevice,
                     const VkDeviceCreateInfo *pCreateInfo,
                     const VkAllocationCallbacks *pAllocator,
                     VkDevice *pDevice)
{
   VK_FROM_HANDLE(maleoon_physical_device, pdev, physicalDevice);

   struct maleoon_device *dev =
      vk_zalloc2(&pdev->instance->vk.alloc, pAllocator, sizeof(*dev), 8,
                 VK_SYSTEM_ALLOCATION_SCOPE_DEVICE);
   if (!dev)
      return vk_error(pdev, VK_ERROR_OUT_OF_HOST_MEMORY);

   dev->physical = pdev;
   dev->dummy_dmabuf_fd = -1;
   simple_mtx_init(&dev->cmd_mutex, mtx_plain);
   list_inithead(&dev->cmd_buffers);
   simple_mtx_init(&dev->state_mutex, mtx_plain);
   simple_mtx_init(&dev->tmpl_mutex, mtx_plain);
   simple_mtx_init(&dev->pipe_mutex, mtx_plain);
   simple_mtx_init(&dev->rp_mutex, mtx_plain);

   struct vk_device_dispatch_table dispatch_table;
   vk_device_dispatch_table_from_entrypoints(
      &dispatch_table, &maleoon_device_entrypoints, true);
   vk_device_dispatch_table_from_entrypoints(
      &dispatch_table, &wsi_device_entrypoints, false);
   vk_device_dispatch_table_from_entrypoints(
      &dispatch_table, &maleoon_device_trampolines, false);

   VkResult result = vk_device_init(&dev->vk, &pdev->vk, &dispatch_table,
                                    pCreateInfo, pAllocator);
   if (result != VK_SUCCESS) {
      simple_mtx_destroy(&dev->rp_mutex);
      simple_mtx_destroy(&dev->pipe_mutex);
      simple_mtx_destroy(&dev->tmpl_mutex);
      simple_mtx_destroy(&dev->state_mutex);
      simple_mtx_destroy(&dev->cmd_mutex);
      vk_free2(&pdev->instance->vk.alloc, pAllocator, dev);
      return vk_error(pdev, result);
   }

   /* Build filtered vendor extension list (exclude emulated & WSI extensions) */
   const char *vendor_exts[VK_DEVICE_EXTENSION_COUNT];
   uint32_t vendor_ext_count = 0;

   for (uint32_t idx = 0; idx < VK_DEVICE_EXTENSION_COUNT; idx++) {
      if (!dev->vk.enabled_extensions.extensions[idx])
         continue;
      if (!pdev->base_supported_extensions.extensions[idx])
         continue;
      if (maleoon_emulated_device_extensions.extensions[idx])
         continue;
      if (maleoon_filtered_device_extensions.extensions[idx])
         continue;
      vendor_exts[vendor_ext_count++] = vk_device_extensions[idx].extensionName;
   }

#define ENSURE_VENDOR_EXT(ext) do { \
   if (pdev->base_supported_extensions.ext && !dev->vk.enabled_extensions.ext) { \
      vendor_exts[vendor_ext_count++] = "VK_" #ext; \
   } \
} while (0)
   ENSURE_VENDOR_EXT(KHR_external_memory);
   ENSURE_VENDOR_EXT(KHR_external_memory_fd);
   ENSURE_VENDOR_EXT(KHR_external_semaphore);
   ENSURE_VENDOR_EXT(KHR_external_semaphore_fd);
   ENSURE_VENDOR_EXT(KHR_external_fence);
   ENSURE_VENDOR_EXT(KHR_external_fence_fd);
   ENSURE_VENDOR_EXT(KHR_synchronization2);
   ENSURE_VENDOR_EXT(KHR_timeline_semaphore);
   ENSURE_VENDOR_EXT(KHR_buffer_device_address);
   ENSURE_VENDOR_EXT(KHR_dedicated_allocation);
   ENSURE_VENDOR_EXT(KHR_image_format_list);
   ENSURE_VENDOR_EXT(EXT_index_type_uint8);
   ENSURE_VENDOR_EXT(EXT_global_priority);
   ENSURE_VENDOR_EXT(EXT_global_priority_query);
#undef ENSURE_VENDOR_EXT

   /* Temporarily unlink emulated feature structs from pNext (restored immediately after call) */
   VkDeviceCreateInfo vendor_ci = *pCreateInfo;
   vendor_ci.enabledExtensionCount = vendor_ext_count;
   vendor_ci.ppEnabledExtensionNames = vendor_exts;

   struct { VkBaseOutStructure *prev; VkBaseOutStructure *node; } unlinked[32];
   int n_unlinked = 0;
   while (vendor_ci.pNext &&
          is_emulated_device_feature_stype(((const VkBaseInStructure *)vendor_ci.pNext)->sType)) {
      vendor_ci.pNext = ((const VkBaseInStructure *)vendor_ci.pNext)->pNext;
   }
   for (VkBaseOutStructure *cur = (VkBaseOutStructure *)vendor_ci.pNext; cur && cur->pNext; ) {
      if (is_emulated_device_feature_stype(cur->pNext->sType) && n_unlinked < 32) {
         unlinked[n_unlinked].prev = cur;
         unlinked[n_unlinked].node = cur->pNext;
         n_unlinked++;
         cur->pNext = cur->pNext->pNext;
      } else {
         cur = cur->pNext;
      }
   }

   /* Always enable VK_KHR_buffer_device_address (and VK_EXT_index_type_uint8) on vendor device */
   VkPhysicalDeviceVulkan12Features *v12_f = NULL;
   VkBool32 v12_orig_bda = VK_FALSE;
   VkPhysicalDeviceBufferDeviceAddressFeatures *bda_f = NULL;
   VkBool32 bda_orig = VK_FALSE;
   VkPhysicalDeviceIndexTypeUint8Features *u8_f = NULL;
   VkBool32 u8_orig = VK_FALSE;
   VkPhysicalDeviceBufferDeviceAddressFeatures local_bda = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES,
      .bufferDeviceAddress = VK_TRUE,
   };
   VkPhysicalDeviceIndexTypeUint8Features local_u8 = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_INDEX_TYPE_UINT8_FEATURES,
      .indexTypeUint8 = VK_TRUE,
   };
   for (VkBaseOutStructure *cur = (VkBaseOutStructure *)vendor_ci.pNext; cur; cur = cur->pNext) {
      if (cur->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES) {
         v12_f = (VkPhysicalDeviceVulkan12Features *)cur;
      } else if (cur->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES) {
         bda_f = (VkPhysicalDeviceBufferDeviceAddressFeatures *)cur;
      } else if (cur->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_INDEX_TYPE_UINT8_FEATURES) {
         u8_f = (VkPhysicalDeviceIndexTypeUint8Features *)cur;
      }
   }
   if (v12_f) {
      v12_orig_bda = v12_f->bufferDeviceAddress;
      v12_f->bufferDeviceAddress = VK_TRUE;
   } else if (bda_f) {
      bda_orig = bda_f->bufferDeviceAddress;
      bda_f->bufferDeviceAddress = VK_TRUE;
   } else {
      local_bda.pNext = (void *)vendor_ci.pNext;
      vendor_ci.pNext = &local_bda;
   }
   if (pdev->base_supported_extensions.EXT_index_type_uint8) {
      if (u8_f) {
         u8_orig = u8_f->indexTypeUint8;
         u8_f->indexTypeUint8 = VK_TRUE;
      } else {
         local_u8.pNext = (void *)vendor_ci.pNext;
         vendor_ci.pNext = &local_u8;
      }
   }

   /* Strip emulated core features (dualSrcBlend / logicOp / textureCompressionBC) before calling vendor CreateDevice */
   VkPhysicalDeviceFeatures clean_core_feats = {0};
   if (vendor_ci.pEnabledFeatures) {
      clean_core_feats = *vendor_ci.pEnabledFeatures;
      clean_core_feats.dualSrcBlend = VK_FALSE;
      clean_core_feats.logicOp = VK_FALSE;
      clean_core_feats.textureCompressionBC = VK_FALSE;
      vendor_ci.pEnabledFeatures = &clean_core_feats;
   }
   VkPhysicalDeviceFeatures2 *f2_node = NULL;
   VkBool32 f2_orig_dual = VK_FALSE, f2_orig_logic = VK_FALSE, f2_orig_bc = VK_FALSE;
   for (VkBaseOutStructure *cur = (VkBaseOutStructure *)vendor_ci.pNext; cur; cur = cur->pNext) {
      if (cur->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2) {
         f2_node = (VkPhysicalDeviceFeatures2 *)cur;
         f2_orig_dual = f2_node->features.dualSrcBlend;
         f2_orig_logic = f2_node->features.logicOp;
         f2_orig_bc = f2_node->features.textureCompressionBC;
         f2_node->features.dualSrcBlend = VK_FALSE;
         f2_node->features.logicOp = VK_FALSE;
         f2_node->features.textureCompressionBC = VK_FALSE;
         break;
      }
   }

   result = pdev->dispatch_table.CreateDevice(pdev->dispatch_handle, &vendor_ci,
                                              NULL, &dev->dispatch_handle);
   if (f2_node) {
      f2_node->features.dualSrcBlend = f2_orig_dual;
      f2_node->features.logicOp = f2_orig_logic;
      f2_node->features.textureCompressionBC = f2_orig_bc;
   }
   if (u8_f)
      u8_f->indexTypeUint8 = u8_orig;
   if (v12_f)
      v12_f->bufferDeviceAddress = v12_orig_bda;
   else if (bda_f)
      bda_f->bufferDeviceAddress = bda_orig;
   for (int i = n_unlinked - 1; i >= 0; i--)
      unlinked[i].prev->pNext = unlinked[i].node;

   if (result != VK_SUCCESS) {
      mesa_loge("maleoon-vkonvk: vendor vkCreateDevice failed: %d", result);
      vk_device_finish(&dev->vk);
      simple_mtx_destroy(&dev->rp_mutex);
      simple_mtx_destroy(&dev->pipe_mutex);
      simple_mtx_destroy(&dev->tmpl_mutex);
      simple_mtx_destroy(&dev->state_mutex);
      simple_mtx_destroy(&dev->cmd_mutex);
      vk_free2(&pdev->instance->vk.alloc, pAllocator, dev);
      return vk_error(pdev, result);
   }

   PFN_vkGetDeviceProcAddr vendor_gdpa =
      (PFN_vkGetDeviceProcAddr)maleoon_vendor_gipa()(pdev->instance->dispatch_handle,
                                                     "vkGetDeviceProcAddr");
   vk_device_dispatch_table_load(&dev->dispatch_table, vendor_gdpa, dev->dispatch_handle);

   /* Wrap all created queues */
   for (uint32_t i = 0; i < pCreateInfo->queueCreateInfoCount; i++) {
      const VkDeviceQueueCreateInfo *qci = &pCreateInfo->pQueueCreateInfos[i];
      for (uint32_t j = 0; j < qci->queueCount; j++) {
         struct maleoon_queue *q =
            vk_zalloc(&dev->vk.alloc, sizeof(*q), 8, VK_SYSTEM_ALLOCATION_SCOPE_DEVICE);
         if (!q) {
            result = VK_ERROR_OUT_OF_HOST_MEMORY;
            goto fail_queues;
         }
         q->device = dev;
         if (qci->flags && dev->dispatch_table.GetDeviceQueue2) {
            VkDeviceQueueInfo2 qi2 = {
               .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_INFO_2,
               .flags = qci->flags,
               .queueFamilyIndex = qci->queueFamilyIndex,
               .queueIndex = j,
            };
            dev->dispatch_table.GetDeviceQueue2(dev->dispatch_handle, &qi2, &q->dispatch_handle);
         } else {
            dev->dispatch_table.GetDeviceQueue(dev->dispatch_handle,
                                               qci->queueFamilyIndex, j,
                                               &q->dispatch_handle);
         }
         result = vk_queue_init(&q->vk, &dev->vk, qci, j);
         if (result != VK_SUCCESS) {
            vk_free(&dev->vk.alloc, q);
            goto fail_queues;
         }
         simple_mtx_init(&q->submit_mutex, mtx_plain);
         if (!dev->graphics_queue)
            dev->graphics_queue = q;
      }
   }

   dev->shader_map = _mesa_hash_table_u64_create(NULL);
   dev->buf_map = _mesa_hash_table_u64_create(NULL);
   dev->layout_map = _mesa_hash_table_u64_create(NULL);
   dev->pipe_map = _mesa_hash_table_u64_create(NULL);
   dev->qpool_map = _mesa_hash_table_u64_create(NULL);
   dev->bc_img_map = _mesa_hash_table_u64_create(NULL);
   dev->export_img_map = _mesa_hash_table_u64_create(NULL);
   dev->cma_mem_map = _mesa_hash_table_u64_create(NULL);
   dev->img_map = _mesa_hash_table_u64_create(NULL);
   dev->view_map = _mesa_hash_table_u64_create(NULL);
   dev->tmpl_map = _mesa_hash_table_u64_create(NULL);
   maleoon_init_rp_fb_caches(dev);

   maleoon_init_dummy_resources(dev);

   /* Create internal TBDR subpassInput descriptor set layout & pool */
   {
      VkDescriptorSetLayoutBinding b0 = {
         .binding = 0,
         .descriptorType = VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT,
         .descriptorCount = 1,
         .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
      };
      VkDescriptorSetLayoutCreateInfo dsl_ci = {
         .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
         .bindingCount = 1,
         .pBindings = &b0,
      };
      dev->dispatch_table.CreateDescriptorSetLayout(dev->dispatch_handle, &dsl_ci, NULL, &dev->tbdr_dsl);

      VkDescriptorSetLayoutCreateInfo empty_ci = {
         .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      };
      dev->dispatch_table.CreateDescriptorSetLayout(dev->dispatch_handle, &empty_ci, NULL, &dev->empty_dsl);

      VkDescriptorPoolSize ps = {
         .type = VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT,
         .descriptorCount = MALEOON_MAX_TBDR_DS,
      };
      VkDescriptorPoolCreateInfo dp_ci = {
         .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
         .maxSets = MALEOON_MAX_TBDR_DS,
         .poolSizeCount = 1,
         .pPoolSizes = &ps,
      };
      if (dev->dispatch_table.CreateDescriptorPool(dev->dispatch_handle, &dp_ci, NULL, &dev->tbdr_pool) == VK_SUCCESS &&
          dev->tbdr_dsl) {
         VkDescriptorSetLayout layouts[MALEOON_MAX_TBDR_DS];
         VkDescriptorSet sets[MALEOON_MAX_TBDR_DS];
         for (uint32_t k = 0; k < MALEOON_MAX_TBDR_DS; k++)
            layouts[k] = dev->tbdr_dsl;
         VkDescriptorSetAllocateInfo ai = {
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            .descriptorPool = dev->tbdr_pool,
            .descriptorSetCount = MALEOON_MAX_TBDR_DS,
            .pSetLayouts = layouts,
         };
         if (dev->dispatch_table.AllocateDescriptorSets(dev->dispatch_handle, &ai, sets) == VK_SUCCESS) {
            for (uint32_t k = 0; k < MALEOON_MAX_TBDR_DS; k++)
               dev->tbdr_ds_cache[k].ds = sets[k];
         }
      }
   }

   *pDevice = maleoon_device_to_handle(dev);
   MLOG("CreateDevice ok (vendor=%p, exts=%u)", (void *)dev->dispatch_handle, vendor_ext_count);
   return VK_SUCCESS;

fail_queues:
   vk_foreach_queue_safe(iter, &dev->vk) {
      struct maleoon_queue *q = (struct maleoon_queue *)iter;
      simple_mtx_destroy(&q->submit_mutex);
      vk_queue_finish(&q->vk);
      vk_free(&dev->vk.alloc, q);
   }
   dev->dispatch_table.DestroyDevice(dev->dispatch_handle, NULL);
   vk_device_finish(&dev->vk);
   simple_mtx_destroy(&dev->rp_mutex);
   simple_mtx_destroy(&dev->pipe_mutex);
   simple_mtx_destroy(&dev->tmpl_mutex);
   simple_mtx_destroy(&dev->state_mutex);
   simple_mtx_destroy(&dev->cmd_mutex);
   vk_free2(&pdev->instance->vk.alloc, pAllocator, dev);
   return vk_error(pdev, result);
}

static void
maleoon_push_state_clear(struct maleoon_push_state *ps)
{
   for (uint32_t i = 0; i < ps->n_slots; i++) {
      free(ps->slots[i].img_info);
      free(ps->slots[i].buf_info);
      free(ps->slots[i].texel_views);
   }
   memset(ps, 0, sizeof(*ps));
}

static void
maleoon_cmd_reset_push_state(struct maleoon_cmd_buffer *cb)
{
   if (cb->push_state[0].n_slots || cb->push_state[0].dsl)
      maleoon_push_state_clear(&cb->push_state[0]);
   if (cb->push_state[1].n_slots || cb->push_state[1].dsl)
      maleoon_push_state_clear(&cb->push_state[1]);
   /* Zero-cost cursor reset: reuse persistently allocated descriptor sets
    * across submissions of this command buffer (Vulkan guarantees the CB is
    * not pending execution during Begin/Reset). */
   for (uint32_t i = 0; i < cb->n_push_banks; i++)
      cb->push_banks[i].cursor = 0;
}

static void
maleoon_cmd_destroy_push_state(struct maleoon_cmd_buffer *cb)
{
   maleoon_push_state_clear(&cb->push_state[0]);
   maleoon_push_state_clear(&cb->push_state[1]);
   for (uint32_t i = 0; i < cb->n_push_banks; i++)
      free(cb->push_banks[i].sets);
   memset(cb->push_banks, 0, sizeof(cb->push_banks));
   cb->n_push_banks = 0;
   if (cb->push_pools) {
      struct maleoon_device *dev = cb->device;
      for (uint32_t i = 0; i < cb->n_push_pools; i++) {
         if (cb->push_pools[i])
            dev->dispatch_table.DestroyDescriptorPool(dev->dispatch_handle, cb->push_pools[i], NULL);
      }
      free(cb->push_pools);
      cb->push_pools = NULL;
      cb->n_push_pools = cb->cap_push_pools = cb->cur_push_pool = 0;
   }
}

static bool
maleoon_cmd_grow_push_bank(struct maleoon_cmd_buffer *cb, struct maleoon_push_dsl_bank *bank)
{
   struct maleoon_device *dev = cb->device;
   uint32_t batch = bank->count == 0 ? 4 : (bank->count < 64 ? bank->count : 64);
   VkDescriptorSetLayout layouts[64];
   VkDescriptorSet new_sets[64];
   for (uint32_t i = 0; i < batch; i++)
      layouts[i] = bank->dsl;

   VkDescriptorSetAllocateInfo ai = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
      .descriptorSetCount = batch,
      .pSetLayouts = layouts,
   };

   bool ok = false;
   if (cb->cur_push_pool < cb->n_push_pools) {
      ai.descriptorPool = cb->push_pools[cb->cur_push_pool];
      if (dev->dispatch_table.AllocateDescriptorSets(dev->dispatch_handle, &ai, new_sets) == VK_SUCCESS)
         ok = true;
   }

   if (!ok) {
      static const VkDescriptorPoolSize pool_sizes[] = {
         { VK_DESCRIPTOR_TYPE_SAMPLER,                512  },
         { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2048 },
         { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,          1024 },
         { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,          512  },
         { VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER,   256  },
         { VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER,   256  },
         { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,         3072 },
         { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,         1024 },
         { VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT,       256  },
      };
      VkDescriptorPoolCreateInfo pci = {
         .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
         .maxSets = 512,
         .poolSizeCount = ARRAY_SIZE(pool_sizes),
         .pPoolSizes = pool_sizes,
      };
      VkDescriptorPool pool = VK_NULL_HANDLE;
      if (dev->dispatch_table.CreateDescriptorPool(dev->dispatch_handle, &pci, NULL, &pool) != VK_SUCCESS)
         return false;

      if (cb->n_push_pools == cb->cap_push_pools) {
         uint32_t nc = cb->cap_push_pools ? cb->cap_push_pools * 2 : 4;
         VkDescriptorPool *np = realloc(cb->push_pools, nc * sizeof(*np));
         if (!np) {
            dev->dispatch_table.DestroyDescriptorPool(dev->dispatch_handle, pool, NULL);
            return false;
         }
         cb->push_pools = np;
         cb->cap_push_pools = nc;
      }
      cb->push_pools[cb->n_push_pools] = pool;
      cb->cur_push_pool = cb->n_push_pools;
      cb->n_push_pools++;

      ai.descriptorPool = pool;
      if (dev->dispatch_table.AllocateDescriptorSets(dev->dispatch_handle, &ai, new_sets) != VK_SUCCESS) {
         /* Fallback to 1 set if a huge custom push DSL exceeds batch*pool limits */
         batch = 1;
         ai.descriptorSetCount = 1;
         if (dev->dispatch_table.AllocateDescriptorSets(dev->dispatch_handle, &ai, new_sets) != VK_SUCCESS)
            return false;
      }
   }

   if (bank->count + batch > bank->cap) {
      uint32_t ncap = bank->cap ? bank->cap * 2 : 16;
      while (ncap < bank->count + batch)
         ncap *= 2;
      VkDescriptorSet *ns = realloc(bank->sets, ncap * sizeof(*ns));
      if (!ns)
         return false;
      bank->sets = ns;
      bank->cap = ncap;
   }
   memcpy(&bank->sets[bank->count], new_sets, batch * sizeof(VkDescriptorSet));
   bank->count += batch;
   return true;
}

static VkDescriptorSet
maleoon_cmd_alloc_push_ds(struct maleoon_cmd_buffer *cb, VkDescriptorSetLayout dsl)
{
   if (!dsl)
      return VK_NULL_HANDLE;

   struct maleoon_push_dsl_bank *bank = NULL;
   for (uint32_t i = 0; i < cb->n_push_banks; i++) {
      if (cb->push_banks[i].dsl == dsl) {
         bank = &cb->push_banks[i];
         break;
      }
   }
   if (!bank) {
      if (cb->n_push_banks < MALEOON_PUSH_MAX_BANKS) {
         bank = &cb->push_banks[cb->n_push_banks++];
         memset(bank, 0, sizeof(*bank));
         bank->dsl = dsl;
      } else {
         /* Rare fallback when >8 distinct push DSLs are used on a single CB */
         struct maleoon_push_dsl_bank tmp = { .dsl = dsl };
         if (!maleoon_cmd_grow_push_bank(cb, &tmp))
            return VK_NULL_HANDLE;
         VkDescriptorSet ds = tmp.sets[0];
         free(tmp.sets);
         return ds;
      }
   }

   if (bank->cursor < bank->count)
      return bank->sets[bank->cursor++];

   if (!maleoon_cmd_grow_push_bank(cb, bank))
      return VK_NULL_HANDLE;
   return bank->sets[bank->cursor++];
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyDevice(VkDevice _device, const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (!dev)
      return;

   VkDevice vdev = dev->dispatch_handle;
   if (vdev && dev->dispatch_table.DeviceWaitIdle)
      dev->dispatch_table.DeviceWaitIdle(vdev);

   maleoon_destroy_rp_fb_caches(dev);

   if (dev->tbdr_pool) dev->dispatch_table.DestroyDescriptorPool(vdev, dev->tbdr_pool, NULL);
   if (dev->tbdr_dsl) dev->dispatch_table.DestroyDescriptorSetLayout(vdev, dev->tbdr_dsl, NULL);
   if (dev->empty_dsl) dev->dispatch_table.DestroyDescriptorSetLayout(vdev, dev->empty_dsl, NULL);
   maleoon_bc_device_destroy(dev);

   if (dev->aux_ptr && dev->aux_mem)
      dev->dispatch_table.UnmapMemory(vdev, dev->aux_mem);
   if (dev->aux_buf) dev->dispatch_table.DestroyBuffer(vdev, dev->aux_buf, NULL);
   if (dev->aux_mem) dev->dispatch_table.FreeMemory(vdev, dev->aux_mem, NULL);

   if (dev->shader_map) {
      hash_table_u64_foreach(dev->shader_map, e) {
         struct maleoon_shader_meta *sm = e.data;
         free(sm->words);
         free(sm);
      }
      _mesa_hash_table_u64_destroy(dev->shader_map);
   }
   if (dev->buf_map) {
      hash_table_u64_foreach(dev->buf_map, e)
         free(e.data);
      _mesa_hash_table_u64_destroy(dev->buf_map);
   }
   if (dev->layout_map) {
      hash_table_u64_foreach(dev->layout_map, e)
         free(e.data);
      _mesa_hash_table_u64_destroy(dev->layout_map);
   }
   if (dev->pipe_map) {
      hash_table_u64_foreach(dev->pipe_map, e) {
         struct maleoon_pipe_meta *pm = e.data;
         if (pm->tbdr_layout)
            dev->dispatch_table.DestroyPipelineLayout(vdev, pm->tbdr_layout, NULL);
         free(pm);
      }
      _mesa_hash_table_u64_destroy(dev->pipe_map);
   }
   if (dev->qpool_map) {
      hash_table_u64_foreach(dev->qpool_map, e) {
         struct maleoon_qpool_meta *qm = e.data;
         free(qm->written);
         free(qm->generated);
         free(qm);
      }
      _mesa_hash_table_u64_destroy(dev->qpool_map);
   }
   if (dev->export_img_map) {
      hash_table_u64_foreach(dev->export_img_map, e)
         free(e.data);
      _mesa_hash_table_u64_destroy(dev->export_img_map);
   }
   if (dev->cma_mem_map) {
      hash_table_u64_foreach(dev->cma_mem_map, e) {
         struct maleoon_cma_mem *cm = e.data;
         if (cm->mapped_ptr)
            munmap(cm->mapped_ptr, (size_t)cm->size);
         if (cm->dmabuf_fd >= 0)
            close(cm->dmabuf_fd);
         free(cm);
      }
      _mesa_hash_table_u64_destroy(dev->cma_mem_map);
   }
   if (dev->img_map) {
      hash_table_u64_foreach(dev->img_map, e)
         free(e.data);
      _mesa_hash_table_u64_destroy(dev->img_map);
   }
   if (dev->view_map) {
      hash_table_u64_foreach(dev->view_map, e)
         free(e.data);
      _mesa_hash_table_u64_destroy(dev->view_map);
   }
   if (dev->tmpl_map) {
      hash_table_u64_foreach(dev->tmpl_map, e) {
         struct maleoon_tmpl_meta *tm = e.data;
         free(tm->entries);
         free(tm);
      }
      _mesa_hash_table_u64_destroy(dev->tmpl_map);
   }

   for (uint32_t i = 0; i < dev->n_deferred_pl_layouts; i++) {
      if (dev->deferred_pl_layouts[i])
         dev->dispatch_table.DestroyPipelineLayout(vdev, dev->deferred_pl_layouts[i], NULL);
   }
   free(dev->deferred_pl_layouts);
   dev->deferred_pl_layouts = NULL;
   dev->n_deferred_pl_layouts = dev->cap_deferred_pl_layouts = 0;

   for (uint32_t i = 0; i < dev->n_deferred_dsls; i++) {
      if (dev->deferred_dsls[i])
         dev->dispatch_table.DestroyDescriptorSetLayout(vdev, dev->deferred_dsls[i], NULL);
   }
   free(dev->deferred_dsls);
   dev->deferred_dsls = NULL;
   dev->n_deferred_dsls = dev->cap_deferred_dsls = 0;

   if (dev->sync_export_sem) dev->dispatch_table.DestroySemaphore(vdev, dev->sync_export_sem, NULL);
   if (dev->sync_wait_sem) dev->dispatch_table.DestroySemaphore(vdev, dev->sync_wait_sem, NULL);
   if (dev->dummy_dmabuf_fd >= 0) {
      close(dev->dummy_dmabuf_fd);
      dev->dummy_dmabuf_fd = -1;
   }
   if (dev->dummy_dmabuf_mem) dev->dispatch_table.FreeMemory(vdev, dev->dummy_dmabuf_mem, NULL);
   if (dev->dummy_sampler) dev->dispatch_table.DestroySampler(vdev, dev->dummy_sampler, NULL);
   if (dev->dummy_img_view) dev->dispatch_table.DestroyImageView(vdev, dev->dummy_img_view, NULL);
   if (dev->dummy_img) dev->dispatch_table.DestroyImage(vdev, dev->dummy_img, NULL);
   if (dev->dummy_img_mem) dev->dispatch_table.FreeMemory(vdev, dev->dummy_img_mem, NULL);
   if (dev->dummy_buf_view) dev->dispatch_table.DestroyBufferView(vdev, dev->dummy_buf_view, NULL);
   if (dev->dummy_buf) dev->dispatch_table.DestroyBuffer(vdev, dev->dummy_buf, NULL);
   if (dev->dummy_buf_mem) dev->dispatch_table.FreeMemory(vdev, dev->dummy_buf_mem, NULL);

   list_for_each_entry_safe(struct maleoon_cmd_buffer, cmd, &dev->cmd_buffers, link) {
      maleoon_cmd_destroy_push_state(cmd);
      list_del(&cmd->link);
      vk_object_free(&dev->vk, &dev->vk.alloc, cmd);
   }

   vk_foreach_queue_safe(iter, &dev->vk) {
      struct maleoon_queue *q = (struct maleoon_queue *)iter;
      simple_mtx_destroy(&q->submit_mutex);
      vk_queue_finish(&q->vk);
      vk_free(&dev->vk.alloc, q);
   }

   if (dev->dispatch_handle && dev->dispatch_table.DestroyDevice)
      dev->dispatch_table.DestroyDevice(dev->dispatch_handle, NULL);

   vk_device_finish(&dev->vk);
   simple_mtx_destroy(&dev->rp_mutex);
   simple_mtx_destroy(&dev->pipe_mutex);
   simple_mtx_destroy(&dev->tmpl_mutex);
   simple_mtx_destroy(&dev->state_mutex);
   simple_mtx_destroy(&dev->cmd_mutex);
   vk_free2(&dev->physical->instance->vk.alloc, pAllocator, dev);
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
maleoon_GetDeviceProcAddr(VkDevice _device, const char *pName)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   return vk_device_get_proc_addr(&dev->vk, pName);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetDeviceQueue(VkDevice device, uint32_t queueFamilyIndex,
                       uint32_t queueIndex, VkQueue *pQueue)
{
   vk_common_GetDeviceQueue(device, queueFamilyIndex, queueIndex, pQueue);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetDeviceQueue2(VkDevice _device, const VkDeviceQueueInfo2 *pQueueInfo,
                        VkQueue *pQueue)
{
   VK_FROM_HANDLE(vk_device, dev, _device);
   struct vk_queue *queue = NULL;
   vk_foreach_queue(iter, dev) {
      if (iter->queue_family_index == pQueueInfo->queueFamilyIndex &&
          iter->index_in_family == pQueueInfo->queueIndex &&
          iter->flags == pQueueInfo->flags) {
         queue = iter;
         break;
      }
   }
   *pQueue = queue ? vk_queue_to_handle(queue) : VK_NULL_HANDLE;
}

/* ---------------- Command Buffers & Queue Submit (unwrap VkCommandBuffer) ---------------- */
VKAPI_ATTR VkResult VKAPI_CALL
maleoon_AllocateCommandBuffers(VkDevice _device,
                               const VkCommandBufferAllocateInfo *pAllocateInfo,
                               VkCommandBuffer *pCommandBuffers)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   uint32_t cnt = pAllocateInfo->commandBufferCount;
   VkCommandBuffer *vendor_cbs = calloc(cnt ? cnt : 1, sizeof(VkCommandBuffer));
   if (!vendor_cbs)
      return VK_ERROR_OUT_OF_HOST_MEMORY;

   VkResult r = dev->dispatch_table.AllocateCommandBuffers(
      dev->dispatch_handle, pAllocateInfo, vendor_cbs);
   if (r != VK_SUCCESS) {
      free(vendor_cbs);
      return r;
   }

   simple_mtx_lock(&dev->cmd_mutex);
   uint32_t i = 0;
   for (; i < cnt; i++) {
      struct maleoon_cmd_buffer *cb =
         vk_object_zalloc(&dev->vk, &dev->vk.alloc, sizeof(*cb),
                          VK_OBJECT_TYPE_COMMAND_BUFFER);
      if (!cb) {
         r = VK_ERROR_OUT_OF_HOST_MEMORY;
         break;
      }
      cb->device = dev;
      cb->pool = pAllocateInfo->commandPool;
      cb->dispatch_handle = vendor_cbs[i];
      list_addtail(&cb->link, &dev->cmd_buffers);
      pCommandBuffers[i] = maleoon_cmd_buffer_to_handle(cb);
   }
   if (r != VK_SUCCESS) {
      dev->dispatch_table.FreeCommandBuffers(dev->dispatch_handle,
                                             pAllocateInfo->commandPool, cnt, vendor_cbs);
      for (uint32_t k = 0; k < i; k++) {
         VK_FROM_HANDLE(maleoon_cmd_buffer, cb, pCommandBuffers[k]);
         list_del(&cb->link);
         vk_object_free(&dev->vk, &dev->vk.alloc, cb);
         pCommandBuffers[k] = VK_NULL_HANDLE;
      }
   }
   simple_mtx_unlock(&dev->cmd_mutex);
   free(vendor_cbs);
   return r;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_FreeCommandBuffers(VkDevice _device, VkCommandPool commandPool,
                           uint32_t commandBufferCount,
                           const VkCommandBuffer *pCommandBuffers)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (!commandBufferCount)
      return;

   VkCommandBuffer *vendor_cbs = calloc(commandBufferCount, sizeof(VkCommandBuffer));
   simple_mtx_lock(&dev->cmd_mutex);
   for (uint32_t i = 0; i < commandBufferCount; i++) {
      if (!pCommandBuffers[i])
         continue;
      VK_FROM_HANDLE(maleoon_cmd_buffer, cb, pCommandBuffers[i]);
      vendor_cbs[i] = cb->dispatch_handle;
      maleoon_cmd_destroy_push_state(cb);
      list_del(&cb->link);
      vk_object_free(&dev->vk, &dev->vk.alloc, cb);
   }
   simple_mtx_unlock(&dev->cmd_mutex);

   dev->dispatch_table.FreeCommandBuffers(dev->dispatch_handle, commandPool,
                                          commandBufferCount, vendor_cbs);
   free(vendor_cbs);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyCommandPool(VkDevice _device, VkCommandPool commandPool,
                           const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (!commandPool)
      return;

   simple_mtx_lock(&dev->cmd_mutex);
   list_for_each_entry_safe(struct maleoon_cmd_buffer, cb, &dev->cmd_buffers, link) {
      if (cb->pool == commandPool) {
         maleoon_cmd_destroy_push_state(cb);
         list_del(&cb->link);
         vk_object_free(&dev->vk, &dev->vk.alloc, cb);
      }
   }
   simple_mtx_unlock(&dev->cmd_mutex);

   dev->dispatch_table.DestroyCommandPool(dev->dispatch_handle, commandPool, NULL);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_ResetCommandPool(VkDevice _device, VkCommandPool commandPool,
                         VkCommandPoolResetFlags flags)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   simple_mtx_lock(&dev->cmd_mutex);
   list_for_each_entry(struct maleoon_cmd_buffer, cb, &dev->cmd_buffers, link) {
      if (cb->pool == commandPool)
         maleoon_cmd_reset_push_state(cb);
   }
   simple_mtx_unlock(&dev->cmd_mutex);
   return dev->dispatch_table.ResetCommandPool(dev->dispatch_handle, commandPool, flags);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_ResetCommandBuffer(VkCommandBuffer commandBuffer,
                           VkCommandBufferResetFlags flags)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   maleoon_cmd_reset_push_state(cb);
   return cb->device->dispatch_table.ResetCommandBuffer(cb->dispatch_handle, flags);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_BeginCommandBuffer(VkCommandBuffer commandBuffer,
                           const VkCommandBufferBeginInfo *pBeginInfo)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   maleoon_cmd_reset_push_state(cb);
   cb->bound_gfx_pipe = VK_NULL_HANDLE;
   cb->has_bound_pipe = false;
   cb->bound_comp_pipe = VK_NULL_HANDLE;
   cb->bound_comp_layout = VK_NULL_HANDLE;
   cb->bound_comp_ds[0] = VK_NULL_HANDLE;
   cb->bound_comp_dyn_count[0] = 0;
   cb->in_render_pass = false;
   cb->active_n_color = 0;
   cb->n_xfb_upd = 0;
   cb->has_dyn_topology = false;
   cb->dyn_rast_discard = VK_FALSE;
   return cb->device->dispatch_table.BeginCommandBuffer(cb->dispatch_handle, pBeginInfo);
}

static uint64_t
unwrap_object_handle(VkObjectType objectType, uint64_t objectHandle)
{
   switch (objectType) {
   case VK_OBJECT_TYPE_INSTANCE: {
      VK_FROM_HANDLE(maleoon_instance, inst, (VkInstance)(uintptr_t)objectHandle);
      return inst ? (uint64_t)(uintptr_t)inst->dispatch_handle : 0;
   }
   case VK_OBJECT_TYPE_PHYSICAL_DEVICE: {
      VK_FROM_HANDLE(maleoon_physical_device, pdev, (VkPhysicalDevice)(uintptr_t)objectHandle);
      return pdev ? (uint64_t)(uintptr_t)pdev->dispatch_handle : 0;
   }
   case VK_OBJECT_TYPE_DEVICE: {
      VK_FROM_HANDLE(maleoon_device, dev, (VkDevice)(uintptr_t)objectHandle);
      return dev ? (uint64_t)(uintptr_t)dev->dispatch_handle : 0;
   }
   case VK_OBJECT_TYPE_QUEUE: {
      VK_FROM_HANDLE(maleoon_queue, q, (VkQueue)(uintptr_t)objectHandle);
      return q ? (uint64_t)(uintptr_t)q->dispatch_handle : 0;
   }
   case VK_OBJECT_TYPE_COMMAND_BUFFER: {
      VK_FROM_HANDLE(maleoon_cmd_buffer, cb, (VkCommandBuffer)(uintptr_t)objectHandle);
      return cb ? (uint64_t)(uintptr_t)cb->dispatch_handle : 0;
   }
   default:
      return objectHandle;
   }
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreatePrivateDataSlot(VkDevice _device,
                              const VkPrivateDataSlotCreateInfo *pCreateInfo,
                              const VkAllocationCallbacks *pAllocator,
                              VkPrivateDataSlot *pPrivateDataSlot)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (dev->dispatch_table.CreatePrivateDataSlot)
      return dev->dispatch_table.CreatePrivateDataSlot(dev->dispatch_handle, pCreateInfo, NULL, pPrivateDataSlot);
   return vk_common_CreatePrivateDataSlot(_device, pCreateInfo, pAllocator, pPrivateDataSlot);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyPrivateDataSlot(VkDevice _device,
                               VkPrivateDataSlot privateDataSlot,
                               const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (dev->dispatch_table.DestroyPrivateDataSlot)
      dev->dispatch_table.DestroyPrivateDataSlot(dev->dispatch_handle, privateDataSlot, NULL);
   else
      vk_common_DestroyPrivateDataSlot(_device, privateDataSlot, pAllocator);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_SetPrivateData(VkDevice _device,
                       VkObjectType objectType,
                       uint64_t objectHandle,
                       VkPrivateDataSlot privateDataSlot,
                       uint64_t data)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (dev->dispatch_table.SetPrivateData) {
      return dev->dispatch_table.SetPrivateData(
         dev->dispatch_handle, objectType,
         unwrap_object_handle(objectType, objectHandle),
         privateDataSlot, data);
   }
   return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetPrivateData(VkDevice _device,
                       VkObjectType objectType,
                       uint64_t objectHandle,
                       VkPrivateDataSlot privateDataSlot,
                       uint64_t *pData)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (dev->dispatch_table.GetPrivateData) {
      dev->dispatch_table.GetPrivateData(
         dev->dispatch_handle, objectType,
         unwrap_object_handle(objectType, objectHandle),
         privateDataSlot, pData);
   } else if (pData) {
      *pData = 0;
   }
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdExecuteCommands(VkCommandBuffer commandBuffer,
                           uint32_t commandBufferCount,
                           const VkCommandBuffer *pCommandBuffers)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   VkCommandBuffer stack_cbs[16] = {0};
   VkCommandBuffer *vendor_cbs =
      commandBufferCount <= 16 ? stack_cbs : calloc(commandBufferCount, sizeof(VkCommandBuffer));
   for (uint32_t i = 0; i < commandBufferCount; i++) {
      VK_FROM_HANDLE(maleoon_cmd_buffer, sec, pCommandBuffers[i]);
      vendor_cbs[i] = sec->dispatch_handle;
   }
   cb->device->dispatch_table.CmdExecuteCommands(cb->dispatch_handle,
                                                 commandBufferCount, vendor_cbs);
   if (vendor_cbs != stack_cbs)
      free(vendor_cbs);
}

static bool
maleoon_ensure_sync_sems(struct maleoon_device *dev)
{
   if (dev->sync_export_sem && dev->sync_wait_sem)
      return true;
   if (!dev->dispatch_table.GetSemaphoreFdKHR || !dev->dispatch_table.ImportSemaphoreFdKHR)
      return false;

   simple_mtx_lock(&dev->state_mutex);
   if (!dev->sync_export_sem) {
      VkExportSemaphoreCreateInfo esci = {
         .sType = VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO,
         .handleTypes = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT,
      };
      VkSemaphoreCreateInfo sci = {
         .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
         .pNext = &esci,
      };
      dev->dispatch_table.CreateSemaphore(dev->dispatch_handle, &sci, NULL, &dev->sync_export_sem);
   }
   if (!dev->sync_wait_sem) {
      VkSemaphoreCreateInfo sci = {
         .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
      };
      dev->dispatch_table.CreateSemaphore(dev->dispatch_handle, &sci, NULL, &dev->sync_wait_sem);
   }
   bool ok = (dev->sync_export_sem != VK_NULL_HANDLE && dev->sync_wait_sem != VK_NULL_HANDLE);
   simple_mtx_unlock(&dev->state_mutex);
   return ok;
}

/* Collect any unsignaled DMA_BUF_SYNC_WRITE fences from live imported client
 * DMA-BUFs and merge them into a single sync_file FD via SYNC_IOC_MERGE. */
static int
maleoon_collect_imported_write_sync_fd(struct maleoon_device *dev)
{
   int merged = -1;
   simple_mtx_lock(&dev->state_mutex);
   if (dev->cma_mem_map) {
      hash_table_u64_foreach(dev->cma_mem_map, e) {
         struct maleoon_cma_mem *cm = e.data;
         if (!cm || !cm->is_imported || cm->dmabuf_fd < 0)
            continue;
         struct dma_buf_export_sync_file esf = {
            .flags = DMA_BUF_SYNC_WRITE,
            .fd = -1,
         };
         if (ioctl(cm->dmabuf_fd, DMA_BUF_IOCTL_EXPORT_SYNC_FILE, &esf) != 0 || esf.fd < 0)
            continue;
         struct sync_file_info sfi = {0};
         if (ioctl(esf.fd, SYNC_IOC_FILE_INFO, &sfi) != 0 || sfi.status != 0) {
            /* Already signaled (status == 1) or invalid — no GPU wait needed */
            close(esf.fd);
            continue;
         }
         if (merged < 0) {
            merged = esf.fd;
         } else {
            struct sync_merge_data smd = {0};
            snprintf(smd.name, sizeof(smd.name), "maleoon-wr");
            smd.fd2 = esf.fd;
            if (ioctl(merged, SYNC_IOC_MERGE, &smd) == 0 && smd.fence >= 0) {
               close(merged);
               close(esf.fd);
               merged = smd.fence;
            } else {
               close(esf.fd);
            }
         }
      }
   }
   simple_mtx_unlock(&dev->state_mutex);
   return merged;
}

/* Attach a hardware hvgr_timeline READ sync_file onto all live imported client
 * DMA-BUFs so clients' AcquireNextImage2KHR waits in hardware before reusing
 * a buffer still being sampled by the compositor. */
static void
maleoon_attach_imported_read_sync_fd(struct maleoon_device *dev, int sync_fd)
{
   if (sync_fd < 0)
      return;
   struct sync_file_info sfi = {0};
   if (ioctl(sync_fd, SYNC_IOC_FILE_INFO, &sfi) != 0) {
      close(sync_fd);
      return;
   }
   simple_mtx_lock(&dev->state_mutex);
   if (dev->cma_mem_map) {
      hash_table_u64_foreach(dev->cma_mem_map, e) {
         struct maleoon_cma_mem *cm = e.data;
         if (!cm || !cm->is_imported || cm->dmabuf_fd < 0)
            continue;
         struct dma_buf_import_sync_file isf = {
            .flags = DMA_BUF_SYNC_READ,
            .fd = sync_fd,
         };
         ioctl(cm->dmabuf_fd, DMA_BUF_IOCTL_IMPORT_SYNC_FILE, &isf);
      }
   }
   simple_mtx_unlock(&dev->state_mutex);
   close(sync_fd);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_QueueSubmit(VkQueue _queue, uint32_t submitCount,
                    const VkSubmitInfo *pSubmits, VkFence fence)
{
   VK_FROM_HANDLE(maleoon_queue, q, _queue);
   struct maleoon_device *dev = q->device;
   if (submitCount == 0) {
      simple_mtx_lock(&q->submit_mutex);
      VkResult r = dev->dispatch_table.QueueSubmit(q->dispatch_handle, 0, NULL, fence);
      simple_mtx_unlock(&q->submit_mutex);
      return r;
   }

   VkSubmitInfo stack_subs[4];
   VkCommandBuffer stack_cbs[16];
   VkSubmitInfo *subs = submitCount <= 4 ? stack_subs : calloc(submitCount, sizeof(VkSubmitInfo));
   uint32_t total_cbs = 0;
   for (uint32_t i = 0; i < submitCount; i++)
      total_cbs += pSubmits[i].commandBufferCount;

   VkCommandBuffer *cbs = NULL;
   if (total_cbs)
      cbs = total_cbs <= 16 ? stack_cbs : calloc(total_cbs, sizeof(VkCommandBuffer));
   uint32_t off = 0;
   for (uint32_t i = 0; i < submitCount; i++) {
      subs[i] = pSubmits[i];
      if (pSubmits[i].commandBufferCount) {
         for (uint32_t j = 0; j < pSubmits[i].commandBufferCount; j++) {
            VK_FROM_HANDLE(maleoon_cmd_buffer, cb, pSubmits[i].pCommandBuffers[j]);
            cbs[off + j] = cb->dispatch_handle;
         }
         subs[i].pCommandBuffers = &cbs[off];
         off += pSubmits[i].commandBufferCount;
      }
   }

   bool do_dmabuf_sync =
      total_cbs > 0 &&
      __atomic_load_n(&dev->imported_mem_count, __ATOMIC_ACQUIRE) > 0 &&
      maleoon_ensure_sync_sems(dev);

   VkSemaphore stack_wsems[16], stack_ssems[16];
   VkPipelineStageFlags stack_wstages[16];
   uint64_t stack_wvals[16], stack_svals[16];
   VkSemaphore *wsems = NULL, *ssems = NULL;
   VkPipelineStageFlags *wstages = NULL;
   uint64_t *wvals = NULL, *svals = NULL;
   VkTimelineSemaphoreSubmitInfo ts_wait_copy = {0}, ts_sig_copy = {0};

   simple_mtx_lock(&q->submit_mutex);
   bool signaled_export = false;
   if (do_dmabuf_sync) {
      int wait_fd = maleoon_collect_imported_write_sync_fd(dev);
      if (wait_fd >= 0) {
         VkImportSemaphoreFdInfoKHR ifi = {
            .sType = VK_STRUCTURE_TYPE_IMPORT_SEMAPHORE_FD_INFO_KHR,
            .semaphore = dev->sync_wait_sem,
            .flags = VK_SEMAPHORE_IMPORT_TEMPORARY_BIT,
            .handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT,
            .fd = wait_fd,
         };
         if (dev->dispatch_table.ImportSemaphoreFdKHR(dev->dispatch_handle, &ifi) == VK_SUCCESS) {
            uint32_t wc = subs[0].waitSemaphoreCount;
            wsems = (wc + 1 <= 16) ? stack_wsems : calloc(wc + 1, sizeof(*wsems));
            wstages = (wc + 1 <= 16) ? stack_wstages : calloc(wc + 1, sizeof(*wstages));
            if (wc && subs[0].pWaitSemaphores)
               memcpy(wsems, subs[0].pWaitSemaphores, wc * sizeof(*wsems));
            if (wc && subs[0].pWaitDstStageMask)
               memcpy(wstages, subs[0].pWaitDstStageMask, wc * sizeof(*wstages));
            wsems[wc] = dev->sync_wait_sem;
            wstages[wc] = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
            subs[0].waitSemaphoreCount = wc + 1;
            subs[0].pWaitSemaphores = wsems;
            subs[0].pWaitDstStageMask = wstages;

            const VkTimelineSemaphoreSubmitInfo *orig_ts =
               vk_find_struct_const(subs[0].pNext, TIMELINE_SEMAPHORE_SUBMIT_INFO);
            if (orig_ts && orig_ts->waitSemaphoreValueCount > 0) {
               ts_wait_copy = *orig_ts;
               wvals = (wc + 1 <= 16) ? stack_wvals : calloc(wc + 1, sizeof(*wvals));
               memset(wvals, 0, (wc + 1) * sizeof(*wvals));
               uint32_t copy_n = orig_ts->waitSemaphoreValueCount < wc ? orig_ts->waitSemaphoreValueCount : wc;
               if (copy_n && orig_ts->pWaitSemaphoreValues)
                  memcpy(wvals, orig_ts->pWaitSemaphoreValues, copy_n * sizeof(*wvals));
               ts_wait_copy.waitSemaphoreValueCount = wc + 1;
               ts_wait_copy.pWaitSemaphoreValues = wvals;
               ts_wait_copy.pNext = NULL;
               subs[0].pNext = &ts_wait_copy;
            }
         } else {
            close(wait_fd);
         }
      }

      uint32_t last = submitCount - 1;
      uint32_t sc = subs[last].signalSemaphoreCount;
      ssems = (sc + 1 <= 16) ? stack_ssems : calloc(sc + 1, sizeof(*ssems));
      if (sc && subs[last].pSignalSemaphores)
         memcpy(ssems, subs[last].pSignalSemaphores, sc * sizeof(*ssems));
      ssems[sc] = dev->sync_export_sem;
      subs[last].signalSemaphoreCount = sc + 1;
      subs[last].pSignalSemaphores = ssems;

      const VkTimelineSemaphoreSubmitInfo *orig_ts =
         vk_find_struct_const(subs[last].pNext, TIMELINE_SEMAPHORE_SUBMIT_INFO);
      if (orig_ts && orig_ts->signalSemaphoreValueCount > 0) {
         VkTimelineSemaphoreSubmitInfo *dst_ts =
            (last == 0 && subs[0].pNext == &ts_wait_copy) ? &ts_wait_copy : &ts_sig_copy;
         if (dst_ts == &ts_sig_copy) {
            ts_sig_copy = *orig_ts;
            ts_sig_copy.pNext = NULL;
            subs[last].pNext = &ts_sig_copy;
         }
         svals = (sc + 1 <= 16) ? stack_svals : calloc(sc + 1, sizeof(*svals));
         memset(svals, 0, (sc + 1) * sizeof(*svals));
         uint32_t copy_n = orig_ts->signalSemaphoreValueCount < sc ? orig_ts->signalSemaphoreValueCount : sc;
         if (copy_n && orig_ts->pSignalSemaphoreValues)
            memcpy(svals, orig_ts->pSignalSemaphoreValues, copy_n * sizeof(*svals));
         dst_ts->signalSemaphoreValueCount = sc + 1;
         dst_ts->pSignalSemaphoreValues = svals;
      }
      signaled_export = true;
   }

   VkResult r = dev->dispatch_table.QueueSubmit(q->dispatch_handle,
                                                submitCount, subs, fence);
   int read_sync_fd = -1;
   if (r == VK_SUCCESS && signaled_export) {
      VkSemaphoreGetFdInfoKHR sgfi = {
         .sType = VK_STRUCTURE_TYPE_SEMAPHORE_GET_FD_INFO_KHR,
         .semaphore = dev->sync_export_sem,
         .handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT,
      };
      if (dev->dispatch_table.GetSemaphoreFdKHR(dev->dispatch_handle, &sgfi, &read_sync_fd) != VK_SUCCESS)
         read_sync_fd = -1;
   }
   simple_mtx_unlock(&q->submit_mutex);

   if (read_sync_fd >= 0)
      maleoon_attach_imported_read_sync_fd(dev, read_sync_fd);

   if (wvals && wvals != stack_wvals) free(wvals);
   if (svals && svals != stack_svals) free(svals);
   if (wsems && wsems != stack_wsems) free(wsems);
   if (wstages && wstages != stack_wstages) free(wstages);
   if (ssems && ssems != stack_ssems) free(ssems);
   if (cbs && cbs != stack_cbs)
      free(cbs);
   if (subs != stack_subs)
      free(subs);
   return r;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_QueueSubmit2(VkQueue _queue, uint32_t submitCount,
                     const VkSubmitInfo2 *pSubmits, VkFence fence)
{
   VK_FROM_HANDLE(maleoon_queue, q, _queue);
   struct maleoon_device *dev = q->device;
   PFN_vkQueueSubmit2 fn = dev->dispatch_table.QueueSubmit2;
   if (!fn)
      return VK_ERROR_EXTENSION_NOT_PRESENT;
   if (submitCount == 0) {
      simple_mtx_lock(&q->submit_mutex);
      VkResult r = fn(q->dispatch_handle, 0, NULL, fence);
      simple_mtx_unlock(&q->submit_mutex);
      return r;
   }

   VkSubmitInfo2 stack_subs[4];
   VkCommandBufferSubmitInfo stack_cbis[16];
   VkSubmitInfo2 *subs = submitCount <= 4 ? stack_subs : calloc(submitCount, sizeof(VkSubmitInfo2));
   uint32_t total_cbs = 0;
   for (uint32_t i = 0; i < submitCount; i++)
      total_cbs += pSubmits[i].commandBufferInfoCount;

   VkCommandBufferSubmitInfo *cbis = NULL;
   if (total_cbs)
      cbis = total_cbs <= 16 ? stack_cbis : calloc(total_cbs, sizeof(VkCommandBufferSubmitInfo));
   uint32_t off = 0;
   for (uint32_t i = 0; i < submitCount; i++) {
      subs[i] = pSubmits[i];
      if (pSubmits[i].commandBufferInfoCount) {
         for (uint32_t j = 0; j < pSubmits[i].commandBufferInfoCount; j++) {
            cbis[off + j] = pSubmits[i].pCommandBufferInfos[j];
            VK_FROM_HANDLE(maleoon_cmd_buffer, cb, cbis[off + j].commandBuffer);
            cbis[off + j].commandBuffer = cb->dispatch_handle;
         }
         subs[i].pCommandBufferInfos = &cbis[off];
         off += pSubmits[i].commandBufferInfoCount;
      }
   }

   bool do_dmabuf_sync =
      total_cbs > 0 &&
      __atomic_load_n(&dev->imported_mem_count, __ATOMIC_ACQUIRE) > 0 &&
      maleoon_ensure_sync_sems(dev);

   VkSemaphoreSubmitInfo stack_winfos[16], stack_sinfos[16];
   VkSemaphoreSubmitInfo *winfos = NULL, *sinfos = NULL;

   simple_mtx_lock(&q->submit_mutex);
   bool signaled_export = false;
   if (do_dmabuf_sync) {
      int wait_fd = maleoon_collect_imported_write_sync_fd(dev);
      if (wait_fd >= 0) {
         VkImportSemaphoreFdInfoKHR ifi = {
            .sType = VK_STRUCTURE_TYPE_IMPORT_SEMAPHORE_FD_INFO_KHR,
            .semaphore = dev->sync_wait_sem,
            .flags = VK_SEMAPHORE_IMPORT_TEMPORARY_BIT,
            .handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT,
            .fd = wait_fd,
         };
         if (dev->dispatch_table.ImportSemaphoreFdKHR(dev->dispatch_handle, &ifi) == VK_SUCCESS) {
            uint32_t wc = subs[0].waitSemaphoreInfoCount;
            winfos = (wc + 1 <= 16) ? stack_winfos : calloc(wc + 1, sizeof(*winfos));
            if (wc && subs[0].pWaitSemaphoreInfos)
               memcpy(winfos, subs[0].pWaitSemaphoreInfos, wc * sizeof(*winfos));
            winfos[wc] = (VkSemaphoreSubmitInfo){
               .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
               .semaphore = dev->sync_wait_sem,
               .stageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT,
            };
            subs[0].waitSemaphoreInfoCount = wc + 1;
            subs[0].pWaitSemaphoreInfos = winfos;
         } else {
            close(wait_fd);
         }
      }

      uint32_t last = submitCount - 1;
      uint32_t sc = subs[last].signalSemaphoreInfoCount;
      sinfos = (sc + 1 <= 16) ? stack_sinfos : calloc(sc + 1, sizeof(*sinfos));
      if (sc && subs[last].pSignalSemaphoreInfos)
         memcpy(sinfos, subs[last].pSignalSemaphoreInfos, sc * sizeof(*sinfos));
      sinfos[sc] = (VkSemaphoreSubmitInfo){
         .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
         .semaphore = dev->sync_export_sem,
         .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
      };
      subs[last].signalSemaphoreInfoCount = sc + 1;
      subs[last].pSignalSemaphoreInfos = sinfos;
      signaled_export = true;
   }

   VkResult r = fn(q->dispatch_handle, submitCount, subs, fence);
   int read_sync_fd = -1;
   if (r == VK_SUCCESS && signaled_export) {
      VkSemaphoreGetFdInfoKHR sgfi = {
         .sType = VK_STRUCTURE_TYPE_SEMAPHORE_GET_FD_INFO_KHR,
         .semaphore = dev->sync_export_sem,
         .handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT,
      };
      if (dev->dispatch_table.GetSemaphoreFdKHR(dev->dispatch_handle, &sgfi, &read_sync_fd) != VK_SUCCESS)
         read_sync_fd = -1;
   }
   simple_mtx_unlock(&q->submit_mutex);

   if (read_sync_fd >= 0)
      maleoon_attach_imported_read_sync_fd(dev, read_sync_fd);

   if (winfos && winfos != stack_winfos) free(winfos);
   if (sinfos && sinfos != stack_sinfos) free(sinfos);
   if (cbis && cbis != stack_cbis)
      free(cbis);
   if (subs != stack_subs)
      free(subs);
   return r;
}

/* ---------------- WSI AcquireNextImage vendor sync bridge ---------------- */
VKAPI_ATTR VkResult VKAPI_CALL
maleoon_AcquireNextImage2KHR(VkDevice _device,
                             const VkAcquireNextImageInfoKHR *pAcquireInfo,
                             uint32_t *pImageIndex)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   VkResult r = wsi_common_acquire_next_image2(dev->physical->vk.wsi_device,
                                               _device, pAcquireInfo, pImageIndex);
   if ((r == VK_SUCCESS || r == VK_SUBOPTIMAL_KHR) &&
       (pAcquireInfo->semaphore != VK_NULL_HANDLE || pAcquireInfo->fence != VK_NULL_HANDLE) &&
       dev->graphics_queue) {
      /* Extract any implicit kernel/compositor read/write fence attached to the
       * swapchain image's DMA-BUF and import it into the acquire semaphore on
       * libhvgr.so so the GPU waits in hardware until the compositor finishes
       * reading the buffer before we overwrite it. */
      bool sem_handled = false;
      VK_FROM_HANDLE(wsi_swapchain, swapchain, pAcquireInfo->swapchain);
      struct wsi_image *image =
         (swapchain && swapchain->get_wsi_image)
            ? swapchain->get_wsi_image(swapchain, *pImageIndex)
            : NULL;
      if (image && image->dma_buf_fd >= 0) {
         struct dma_buf_export_sync_file esf = {
            .flags = DMA_BUF_SYNC_RW,
            .fd = -1,
         };
         if (ioctl(image->dma_buf_fd, DMA_BUF_IOCTL_EXPORT_SYNC_FILE, &esf) == 0 && esf.fd >= 0) {
            if (pAcquireInfo->fence != VK_NULL_HANDLE) {
               struct pollfd pfd = { .fd = esf.fd, .events = POLLIN };
               poll(&pfd, 1, 2000);
            }
            if (pAcquireInfo->semaphore != VK_NULL_HANDLE &&
                dev->dispatch_table.ImportSemaphoreFdKHR) {
               VkImportSemaphoreFdInfoKHR ifi = {
                  .sType = VK_STRUCTURE_TYPE_IMPORT_SEMAPHORE_FD_INFO_KHR,
                  .semaphore = pAcquireInfo->semaphore,
                  .flags = VK_SEMAPHORE_IMPORT_TEMPORARY_BIT,
                  .handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT,
                  .fd = esf.fd,
               };
               if (dev->dispatch_table.ImportSemaphoreFdKHR(dev->dispatch_handle, &ifi) == VK_SUCCESS) {
                  sem_handled = true;
                  esf.fd = -1; /* consumed by ImportSemaphoreFdKHR */
               }
            }
            if (esf.fd >= 0)
               close(esf.fd);
         }
      }

      VkSemaphore sig_sem = sem_handled ? VK_NULL_HANDLE : pAcquireInfo->semaphore;
      if (sig_sem != VK_NULL_HANDLE || pAcquireInfo->fence != VK_NULL_HANDLE) {
         VkSubmitInfo si = {
            .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
            .signalSemaphoreCount = sig_sem ? 1 : 0,
            .pSignalSemaphores = sig_sem ? &sig_sem : NULL,
         };
         simple_mtx_lock(&dev->graphics_queue->submit_mutex);
         VkResult sr = dev->dispatch_table.QueueSubmit(
            dev->graphics_queue->dispatch_handle, 1, &si, pAcquireInfo->fence);
         simple_mtx_unlock(&dev->graphics_queue->submit_mutex);
         if (sr != VK_SUCCESS)
            return sr;
      }
   }
   return r;
}

/* ---------------- DMA-BUF / Modifier / WSI Image & Memory ---------------- */
static bool
maleoon_format_is_cma_scanout_32bpp(VkFormat fmt)
{
   switch (fmt) {
   case VK_FORMAT_B8G8R8A8_UNORM:
   case VK_FORMAT_B8G8R8A8_SRGB:
   case VK_FORMAT_R8G8B8A8_UNORM:
   case VK_FORMAT_R8G8B8A8_SRGB:
   case VK_FORMAT_A2B10G10R10_UNORM_PACK32:
   case VK_FORMAT_A2R10G10B10_UNORM_PACK32:
      return true;
   default:
      return false;
   }
}

/* Reuse the calling KMS compositor's already-open /dev/dri/card0 fd (e.g.
 * passed by systemd-logind TakeDevice into kwin_wayland). Never calls open()
 * on /dev/dri/card0, so:
 *  - Wayland clients (which only open renderD128) never consume CMA pool;
 *  - DRM_MASTER is never touched;
 *  - works even under unprivileged greeter UIDs (plasmalogin) without card0 ACL.
 */
static int
maleoon_find_process_card0_fd(void)
{
   struct stat card_st;
   if (stat("/dev/dri/card0", &card_st) != 0 || !S_ISCHR(card_st.st_mode))
      return -1;

   /* Direct fstat() scan avoids any /proc/self/fd permission/dumpable quirks
    * under cap_sys_nice=ep compositors like kwin_wayland. */
   for (int fd = 3; fd < 1024; fd++) {
      struct stat st;
      if (fstat(fd, &st) == 0 && S_ISCHR(st.st_mode) &&
          st.st_rdev == card_st.st_rdev) {
         int fl = fcntl(fd, F_GETFL);
         if (fl >= 0 && (fl & O_ACCMODE) == O_RDWR)
            return fd;
      }
   }

   DIR *dir = opendir("/proc/self/fd");
   if (!dir)
      return -1;

   int self_dir_fd = dirfd(dir);
   int found = -1;
   struct dirent *ent;
   while ((ent = readdir(dir)) != NULL) {
      if (ent->d_name[0] < '0' || ent->d_name[0] > '9')
         continue;
      char *end = NULL;
      long fd = strtol(ent->d_name, &end, 10);
      if (!end || *end != '\0' || fd < 1024 || fd == self_dir_fd)
         continue;
      struct stat st;
      if (fstat((int)fd, &st) == 0 && S_ISCHR(st.st_mode) &&
          st.st_rdev == card_st.st_rdev) {
         int fl = fcntl((int)fd, F_GETFL);
         if (fl >= 0 && (fl & O_ACCMODE) == O_RDWR) {
            found = (int)fd;
            break;
         }
      }
   }
   closedir(dir);
   return found;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateImage(VkDevice _device, const VkImageCreateInfo *pCreateInfo,
                    const VkAllocationCallbacks *pAllocator, VkImage *pImage)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   VkImageCreateInfo ci = *pCreateInfo;
   VkExternalMemoryImageCreateInfo emi = {0};
   VkImageFormatListCreateInfo bc_fl = {0};
   VkFormat bc_fl_fmts[2] = { VK_FORMAT_R8G8B8A8_SRGB, VK_FORMAT_R8G8B8A8_UNORM };
   bool is_bc = maleoon_format_is_bc(ci.format);
   bool need_rewrite = (ci.tiling == VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT) || is_bc;
   bool has_ext_dmabuf = false;
   bool wsi_scanout = false;
   bool has_explicit_mod = false;
   VkDeviceSize explicit_pitch0 = 0;

   if (is_bc) {
      ci.format = maleoon_bc_backing_format(ci.format);
      ci.usage |= VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                  VK_IMAGE_USAGE_SAMPLED_BIT;
      ci.flags &= ~VK_IMAGE_CREATE_BLOCK_TEXEL_VIEW_COMPATIBLE_BIT;
      if (maleoon_bc_is_srgb(pCreateInfo->format))
         ci.flags |= VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT | VK_IMAGE_CREATE_EXTENDED_USAGE_BIT;
      if (ci.imageType == VK_IMAGE_TYPE_3D)
         ci.flags |= VK_IMAGE_CREATE_2D_ARRAY_COMPATIBLE_BIT;
   }

   for (const VkBaseInStructure *n = (const VkBaseInStructure *)ci.pNext; n; n = n->pNext) {
      if (n->sType == VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO) {
         const VkExternalMemoryImageCreateInfo *ext =
            (const VkExternalMemoryImageCreateInfo *)n;
         if (ext->handleTypes & VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT)
            has_ext_dmabuf = true;
         need_rewrite = true;
      } else if (n->sType == VK_STRUCTURE_TYPE_WSI_IMAGE_CREATE_INFO_MESA) {
         const struct wsi_image_create_info *wsi_ci =
            (const struct wsi_image_create_info *)n;
         if (wsi_ci->scanout)
            wsi_scanout = true;
         need_rewrite = true;
      } else if (n->sType == VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_EXPLICIT_CREATE_INFO_EXT) {
         const VkImageDrmFormatModifierExplicitCreateInfoEXT *exp_m =
            (const VkImageDrmFormatModifierExplicitCreateInfoEXT *)n;
         if (exp_m->drmFormatModifierPlaneCount >= 1 && exp_m->pPlaneLayouts) {
            has_explicit_mod = true;
            explicit_pitch0 = exp_m->pPlaneLayouts[0].rowPitch;
         }
         need_rewrite = true;
      } else if (n->sType == VK_STRUCTURE_TYPE_IMAGE_USAGE_FLAGS_2_CREATE_INFO_KHR) {
         const VkImageUsageFlags2CreateInfoKHR *u2 =
            (const VkImageUsageFlags2CreateInfoKHR *)n;
         ci.usage |= (VkImageUsageFlags)u2->usage;
         need_rewrite = true;
      } else if (n->sType == VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_LIST_CREATE_INFO_EXT ||
                 n->sType == VK_STRUCTURE_TYPE_IMAGE_SWAPCHAIN_CREATE_INFO_KHR ||
                 (is_bc && n->sType == VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO)) {
         need_rewrite = true;
      }
   }

   /* Strip emulated VK_IMAGE_USAGE_ATTACHMENT_FEEDBACK_LOOP_BIT_EXT before vendor CreateImage */
   if (ci.usage & VK_IMAGE_USAGE_ATTACHMENT_FEEDBACK_LOOP_BIT_EXT) {
      ci.usage &= ~VK_IMAGE_USAGE_ATTACHMENT_FEEDBACK_LOOP_BIT_EXT;
      need_rewrite = true;
   }
   if (ci.initialLayout == VK_IMAGE_LAYOUT_ATTACHMENT_FEEDBACK_LOOP_OPTIMAL_EXT) {
      ci.initialLayout = VK_IMAGE_LAYOUT_GENERAL;
      need_rewrite = true;
   }

   /* Ensure color attachment images can be read as TBDR input attachments
    * (for VK_KHR_dynamic_rendering_local_read, dualSrcBlend, and logicOp). */
   if ((ci.usage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) &&
       !(ci.usage & VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT)) {
      ci.usage |= VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT;
      need_rewrite = true;
   }

   VkResult r;
   if (!need_rewrite) {
      r = dev->dispatch_table.CreateImage(dev->dispatch_handle, pCreateInfo, NULL, pImage);
   } else {
      if (ci.tiling == VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT)
         ci.tiling = VK_IMAGE_TILING_LINEAR;

      struct { uint8_t buf[256]; } copies[8];
      int ncopies = 0;
      const void *head = NULL;
      VkBaseOutStructure **tail = (VkBaseOutStructure **)&head;

      for (const VkBaseInStructure *n = (const VkBaseInStructure *)pCreateInfo->pNext; n; n = n->pNext) {
         if (n->sType == VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_LIST_CREATE_INFO_EXT ||
             n->sType == VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_EXPLICIT_CREATE_INFO_EXT ||
             n->sType == VK_STRUCTURE_TYPE_IMAGE_SWAPCHAIN_CREATE_INFO_KHR ||
             n->sType == VK_STRUCTURE_TYPE_IMAGE_USAGE_FLAGS_2_CREATE_INFO_KHR)
            continue;
         if (is_bc && n->sType == VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO)
            continue;
         if (n->sType == VK_STRUCTURE_TYPE_WSI_IMAGE_CREATE_INFO_MESA) {
            const struct wsi_image_create_info *wsi_ci =
               (const struct wsi_image_create_info *)n;
            if (wsi_ci->scanout)
               ci.tiling = VK_IMAGE_TILING_LINEAR;
            continue;
         }
         if (n->sType == VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO) {
            emi = *(const VkExternalMemoryImageCreateInfo *)n;
            emi.pNext = NULL;
            emi.handleTypes = maleoon_translate_handle_types(emi.handleTypes);
            *tail = (VkBaseOutStructure *)&emi;
            tail = (VkBaseOutStructure **)&emi.pNext;
         } else if (ncopies < 8) {
            memcpy(copies[ncopies].buf, n, 64);
            VkBaseOutStructure *c = (VkBaseOutStructure *)copies[ncopies].buf;
            c->pNext = NULL;
            *tail = c;
            tail = &c->pNext;
            ncopies++;
         }
      }
      if (is_bc && maleoon_bc_is_srgb(pCreateInfo->format)) {
         bc_fl.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO;
         bc_fl.viewFormatCount = 2;
         bc_fl.pViewFormats = bc_fl_fmts;
         *tail = (VkBaseOutStructure *)&bc_fl;
         tail = (VkBaseOutStructure **)&bc_fl.pNext;
      }
      ci.pNext = head;
      r = dev->dispatch_table.CreateImage(dev->dispatch_handle, &ci, NULL, pImage);
   }

   /* Reject explicit DRM modifier imports whose rowPitch mismatches Maleoon 910's
    * hardware 512-byte linear alignment (e.g. unaligned 64x64 dumb cursor BOs with
    * pitch=256 vs Maleoon required pitch=512). Failing cleanly avoids GPU MMU
    * page faults and lets Mesa/KWin fall back cleanly. */
   if (r == VK_SUCCESS && has_explicit_mod && explicit_pitch0 > 0 && pImage && *pImage) {
      VkImageSubresource sub = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT };
      VkSubresourceLayout lay = {0};
      dev->dispatch_table.GetImageSubresourceLayout(dev->dispatch_handle, *pImage, &sub, &lay);
      if (lay.rowPitch > 0 && lay.rowPitch != explicit_pitch0) {
         MLOG("CreateImage(explicit mod) pitch mismatch %ux%u fmt=%d: explicit=%llu != hvgr=%llu -> rejecting",
              pCreateInfo->extent.width, pCreateInfo->extent.height, pCreateInfo->format,
              (unsigned long long)explicit_pitch0, (unsigned long long)lay.rowPitch);
         dev->dispatch_table.DestroyImage(dev->dispatch_handle, *pImage, NULL);
         *pImage = VK_NULL_HANDLE;
         return VK_ERROR_FORMAT_NOT_SUPPORTED;
      }
   }

   if (r == VK_SUCCESS && pImage && *pImage) {
      simple_mtx_lock(&dev->state_mutex);
      if (dev->img_map) {
         struct maleoon_img_meta *im = calloc(1, sizeof(*im));
         if (im) {
            im->img = *pImage;
            im->format = pCreateInfo->format;
            im->samples = pCreateInfo->samples ? pCreateInfo->samples : VK_SAMPLE_COUNT_1_BIT;
            im->width = pCreateInfo->extent.width;
            im->height = pCreateInfo->extent.height;
            _mesa_hash_table_u64_insert(dev->img_map, (uint64_t)(uintptr_t)*pImage, im);
         }
      }
      if (is_bc && dev->bc_img_map) {
         struct maleoon_bc_img_meta *meta = calloc(1, sizeof(*meta));
         if (meta) {
            meta->image = *pImage;
            meta->bc_format = pCreateInfo->format;
            meta->backing_format = maleoon_bc_backing_format(pCreateInfo->format);
            meta->storage_format = maleoon_bc_storage_format(pCreateInfo->format);
            meta->image_type = pCreateInfo->imageType;
            meta->app_usage = pCreateInfo->usage;
            meta->extent = pCreateInfo->extent;
            meta->mip_levels = pCreateInfo->mipLevels ? pCreateInfo->mipLevels : 1;
            meta->array_layers = pCreateInfo->arrayLayers ? pCreateInfo->arrayLayers : 1;
            meta->is_srgb = maleoon_bc_is_srgb(pCreateInfo->format);
            if (!_mesa_hash_table_u64_search(dev->bc_img_map, (uint64_t)(uintptr_t)*pImage))
               __atomic_add_fetch(&dev->bc_img_count, 1, __ATOMIC_RELEASE);
            _mesa_hash_table_u64_insert(dev->bc_img_map, (uint64_t)(uintptr_t)*pImage, meta);
         }
      }
      if (!is_bc && has_ext_dmabuf && dev->export_img_map &&
          pCreateInfo->imageType == VK_IMAGE_TYPE_2D &&
          pCreateInfo->extent.width > 0 && pCreateInfo->extent.height > 0 &&
          pCreateInfo->extent.depth == 1 &&
          pCreateInfo->mipLevels <= 1 && pCreateInfo->arrayLayers <= 1 &&
          pCreateInfo->samples <= VK_SAMPLE_COUNT_1_BIT &&
          (pCreateInfo->tiling == VK_IMAGE_TILING_LINEAR ||
           pCreateInfo->tiling == VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT ||
           wsi_scanout) &&
          maleoon_format_is_cma_scanout_32bpp(pCreateInfo->format)) {
         struct maleoon_export_img_meta *em = calloc(1, sizeof(*em));
         if (em) {
            em->format = pCreateInfo->format;
            em->width = pCreateInfo->extent.width;
            em->height = pCreateInfo->extent.height;
            _mesa_hash_table_u64_insert(dev->export_img_map, (uint64_t)(uintptr_t)*pImage, em);
         }
      } else if (has_ext_dmabuf) {
         MLOG("CreateImage(ext_dmabuf) skipped CMA cand: %ux%u fmt=%d til=%d mips=%u layers=%u samp=%u wsi_scan=%d bc=%d img=%p",
              pCreateInfo->extent.width, pCreateInfo->extent.height, pCreateInfo->format,
              pCreateInfo->tiling, pCreateInfo->mipLevels, pCreateInfo->arrayLayers,
              pCreateInfo->samples, wsi_scanout, is_bc, (void *)*pImage);
      }
      simple_mtx_unlock(&dev->state_mutex);
   }
   return r;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyImage(VkDevice _device, VkImage image,
                     const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (image) {
      maleoon_bc_image_destroy(dev, image);
      simple_mtx_lock(&dev->state_mutex);
      if (dev->img_map) {
         struct maleoon_img_meta *im =
            _mesa_hash_table_u64_search(dev->img_map, (uint64_t)(uintptr_t)image);
         if (im) {
            _mesa_hash_table_u64_remove(dev->img_map, (uint64_t)(uintptr_t)image);
            free(im);
         }
      }
      if (dev->export_img_map) {
         struct maleoon_export_img_meta *em =
            _mesa_hash_table_u64_search(dev->export_img_map, (uint64_t)(uintptr_t)image);
         if (em) {
            _mesa_hash_table_u64_remove(dev->export_img_map, (uint64_t)(uintptr_t)image);
            free(em);
         }
      }
      simple_mtx_unlock(&dev->state_mutex);
   }
   dev->dispatch_table.DestroyImage(dev->dispatch_handle, image, NULL);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateImageView(VkDevice _device, const VkImageViewCreateInfo *pCreateInfo,
                        const VkAllocationCallbacks *pAllocator, VkImageView *pView)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   VkImageViewCreateInfo ivci = *pCreateInfo;
   VkImageViewUsageCreateInfo ivu = {0};
   const VkImageViewCreateInfo *use_ci = pCreateInfo;

   if (maleoon_format_is_bc(ivci.format)) {
      bool is_srgb = maleoon_bc_is_srgb(ivci.format);
      ivci.format = maleoon_bc_backing_format(ivci.format);
      if (is_srgb && !vk_find_struct_const(ivci.pNext, IMAGE_VIEW_USAGE_CREATE_INFO)) {
         VkImageUsageFlags app_usage = VK_IMAGE_USAGE_SAMPLED_BIT;
         simple_mtx_lock(&dev->state_mutex);
         if (dev->bc_img_map) {
            struct maleoon_bc_img_meta *meta =
               _mesa_hash_table_u64_search(dev->bc_img_map, (uint64_t)(uintptr_t)ivci.image);
            if (meta && meta->app_usage)
               app_usage = meta->app_usage & ~VK_IMAGE_USAGE_STORAGE_BIT;
         }
         simple_mtx_unlock(&dev->state_mutex);
         if (!app_usage) app_usage = VK_IMAGE_USAGE_SAMPLED_BIT;
         ivu.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_USAGE_CREATE_INFO;
         ivu.pNext = ivci.pNext;
         ivu.usage = app_usage & ~VK_IMAGE_USAGE_ATTACHMENT_FEEDBACK_LOOP_BIT_EXT;
         ivci.pNext = &ivu;
      }
      use_ci = &ivci;
   } else {
      const VkImageViewUsageCreateInfo *orig_ivu =
         vk_find_struct_const(ivci.pNext, IMAGE_VIEW_USAGE_CREATE_INFO);
      if (orig_ivu && (orig_ivu->usage & VK_IMAGE_USAGE_ATTACHMENT_FEEDBACK_LOOP_BIT_EXT)) {
         ivu = *orig_ivu;
         ivu.usage &= ~VK_IMAGE_USAGE_ATTACHMENT_FEEDBACK_LOOP_BIT_EXT;
         ivu.pNext = NULL;
         ivci.pNext = &ivu;
         use_ci = &ivci;
      }
   }

   VkResult r = dev->dispatch_table.CreateImageView(dev->dispatch_handle, use_ci, NULL, pView);
   if (r == VK_SUCCESS && pView && *pView) {
      simple_mtx_lock(&dev->state_mutex);
      VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
      uint32_t w = 1, h = 1;
      if (dev->img_map) {
         struct maleoon_img_meta *im =
            _mesa_hash_table_u64_search(dev->img_map, (uint64_t)(uintptr_t)pCreateInfo->image);
         if (im) {
            samples = im->samples;
            w = im->width >> pCreateInfo->subresourceRange.baseMipLevel;
            h = im->height >> pCreateInfo->subresourceRange.baseMipLevel;
            if (!w) w = 1;
            if (!h) h = 1;
         }
      }
      if (dev->view_map) {
         struct maleoon_view_meta *vm = calloc(1, sizeof(*vm));
         if (vm) {
            vm->view = *pView;
            vm->img = pCreateInfo->image;
            vm->format = pCreateInfo->format;
            vm->samples = samples;
            vm->width = w;
            vm->height = h;
            vm->view_id = ++dev->view_seq;
            vm->used_in_fb = false;
            _mesa_hash_table_u64_insert(dev->view_map, (uint64_t)(uintptr_t)*pView, vm);
         }
      }
      simple_mtx_unlock(&dev->state_mutex);
   }
   return r;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyImageView(VkDevice _device, VkImageView imageView,
                         const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (imageView) {
      bool used_in_fb = false;
      simple_mtx_lock(&dev->state_mutex);
      if (dev->view_map) {
         struct maleoon_view_meta *vm =
            _mesa_hash_table_u64_search(dev->view_map, (uint64_t)(uintptr_t)imageView);
         if (vm) {
            used_in_fb = vm->used_in_fb;
            _mesa_hash_table_u64_remove(dev->view_map, (uint64_t)(uintptr_t)imageView);
            free(vm);
         }
      }
      if (used_in_fb) {
         for (int i = 0; i < MALEOON_MAX_TBDR_DS; i++) {
            if (dev->tbdr_ds_cache[i].view == imageView)
               dev->tbdr_ds_cache[i].view = VK_NULL_HANDLE;
         }
      }
      simple_mtx_unlock(&dev->state_mutex);
      if (used_in_fb)
         maleoon_evict_fbs_for_view(dev, imageView);
   }
   dev->dispatch_table.DestroyImageView(dev->dispatch_handle, imageView, NULL);
}

VkDeviceAddress
maleoon_lookup_buf_bda(struct maleoon_device *dev, VkBuffer buf, VkDeviceSize *out_size)
{
   if (!buf) {
      if (out_size) *out_size = 0;
      return 0;
   }
   simple_mtx_lock(&dev->state_mutex);
   struct maleoon_buf_meta *bm = _mesa_hash_table_u64_search(dev->buf_map, (uint64_t)(uintptr_t)buf);
   VkDeviceAddress bda = bm ? bm->bda : 0;
   VkDeviceSize sz = bm ? bm->size : 0;
   simple_mtx_unlock(&dev->state_mutex);

   if (!bda && dev->dispatch_table.GetBufferDeviceAddress) {
      VkBufferDeviceAddressInfo ai = {
         .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
         .buffer = buf,
      };
      bda = dev->dispatch_table.GetBufferDeviceAddress(dev->dispatch_handle, &ai);
      if (bda) {
         simple_mtx_lock(&dev->state_mutex);
         bm = _mesa_hash_table_u64_search(dev->buf_map, (uint64_t)(uintptr_t)buf);
         if (bm)
            bm->bda = bda;
         simple_mtx_unlock(&dev->state_mutex);
      }
   }
   if (out_size) *out_size = sz;
   return bda;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateBuffer(VkDevice _device, const VkBufferCreateInfo *pCreateInfo,
                     const VkAllocationCallbacks *pAllocator, VkBuffer *pBuffer)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   VkBufferCreateInfo ci = *pCreateInfo;
   VkExternalMemoryBufferCreateInfo emb = {0};
   bool need = false, has_emb = false;

   for (const VkBaseInStructure *n = (const VkBaseInStructure *)ci.pNext; n; n = n->pNext) {
      if (n->sType == VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO) {
         emb = *(const VkExternalMemoryBufferCreateInfo *)n;
         has_emb = true;
         if (emb.handleTypes & VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT)
            need = true;
      } else if (n->sType == VK_STRUCTURE_TYPE_BUFFER_USAGE_FLAGS_2_CREATE_INFO) {
         const VkBufferUsageFlags2CreateInfo *u2 =
            (const VkBufferUsageFlags2CreateInfo *)n;
         ci.usage |= (VkBufferUsageFlags)u2->usage;
         need = true;
      }
   }

   /* Translate emulated XFB buffer usages without forcing SHADER_DEVICE_ADDRESS_BIT
    * on unrelated VBO/UBO buffers (libhvgr.so returns valid BDAs lazily for standard
    * buffers while avoiding unnecessary 4G-VA allocator contention). */
   VkBufferUsageFlags xfb_mask =
      VK_BUFFER_USAGE_TRANSFORM_FEEDBACK_BUFFER_BIT_EXT |
      VK_BUFFER_USAGE_TRANSFORM_FEEDBACK_COUNTER_BUFFER_BIT_EXT;
   bool track_meta = (ci.usage & (xfb_mask | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
                                  VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT)) != 0;
   if (ci.usage & xfb_mask) {
      ci.usage &= ~xfb_mask;
      ci.usage |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                  VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
                  VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                  VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
      need = true;
   }

   VkResult r;
   if (!need) {
      r = dev->dispatch_table.CreateBuffer(dev->dispatch_handle, pCreateInfo, NULL, pBuffer);
   } else {
      if (has_emb) {
         emb.handleTypes = maleoon_translate_handle_types(emb.handleTypes);
         emb.pNext = NULL;
         ci.pNext = &emb;
      } else {
         ci.pNext = NULL;
      }
      r = dev->dispatch_table.CreateBuffer(dev->dispatch_handle, &ci, NULL, pBuffer);
   }

   if (r == VK_SUCCESS && pBuffer && *pBuffer && track_meta) {
      struct maleoon_buf_meta *bm = calloc(1, sizeof(*bm));
      if (bm) {
         bm->size = pCreateInfo->size;
         simple_mtx_lock(&dev->state_mutex);
         _mesa_hash_table_u64_insert(dev->buf_map, (uint64_t)(uintptr_t)*pBuffer, bm);
         simple_mtx_unlock(&dev->state_mutex);
      }
   }
   return r;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyBuffer(VkDevice _device, VkBuffer buffer,
                      const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (buffer) {
      simple_mtx_lock(&dev->state_mutex);
      struct maleoon_buf_meta *bm = _mesa_hash_table_u64_search(dev->buf_map, (uint64_t)(uintptr_t)buffer);
      if (bm) {
         _mesa_hash_table_u64_remove(dev->buf_map, (uint64_t)(uintptr_t)buffer);
         free(bm);
      }
      simple_mtx_unlock(&dev->state_mutex);
   }
   dev->dispatch_table.DestroyBuffer(dev->dispatch_handle, buffer, NULL);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_BindBufferMemory(VkDevice _device, VkBuffer buffer,
                         VkDeviceMemory memory, VkDeviceSize memoryOffset)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   return dev->dispatch_table.BindBufferMemory(dev->dispatch_handle, buffer, memory, memoryOffset);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_BindBufferMemory2(VkDevice _device, uint32_t bindInfoCount,
                          const VkBindBufferMemoryInfo *pBindInfos)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   return dev->dispatch_table.BindBufferMemory2(dev->dispatch_handle, bindInfoCount, pBindInfos);
}

static VkResult
maleoon_try_alloc_cma_scanout(struct maleoon_device *dev,
                              const VkMemoryAllocateInfo *pAllocateInfo,
                              VkImage img,
                              const struct maleoon_export_img_meta *em,
                              VkDeviceMemory *pMemory)
{
   int card_fd = maleoon_find_process_card0_fd();
   if (card_fd < 0) {
      MLOG("CMA scanout skip: no open card0 fd in process (%ux%u fmt=%d)", em->width, em->height, em->format);
      return VK_ERROR_FEATURE_NOT_PRESENT;
   }

   VkImageSubresource sub = {
      .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
      .mipLevel = 0,
      .arrayLayer = 0,
   };
   VkSubresourceLayout lay = {0};
   dev->dispatch_table.GetImageSubresourceLayout(dev->dispatch_handle, img, &sub, &lay);

   VkMemoryRequirements req = {0};
   dev->dispatch_table.GetImageMemoryRequirements(dev->dispatch_handle, img, &req);

   VkDeviceSize alloc_sz = MAX2(pAllocateInfo->allocationSize, req.size);
   if (lay.offset != 0 || lay.rowPitch < 4 || (lay.rowPitch % 4) != 0 || alloc_sz == 0) {
      MLOG("CMA scanout skip: layout off=%llu pitch=%llu alloc_sz=%llu",
           (unsigned long long)lay.offset, (unsigned long long)lay.rowPitch, (unsigned long long)alloc_sz);
      return VK_ERROR_FORMAT_NOT_SUPPORTED;
   }

   struct drm_mode_create_dumb dumb = {0};
   dumb.width = (uint32_t)(lay.rowPitch / 4);
   dumb.height = (uint32_t)((alloc_sz + lay.rowPitch - 1) / lay.rowPitch);
   dumb.bpp = 32;
   if (ioctl(card_fd, DRM_IOCTL_MODE_CREATE_DUMB, &dumb) != 0) {
      MLOG("CMA scanout skip: CREATE_DUMB failed errno=%d on card_fd=%d", errno, card_fd);
      return VK_ERROR_OUT_OF_DEVICE_MEMORY;
   }

   if (dumb.pitch != lay.rowPitch || dumb.size < alloc_sz) {
      MLOG("CMA scanout skip: pitch/size mismatch dumb=(%u,%llu) vk=(%llu,%llu)",
           dumb.pitch, (unsigned long long)dumb.size, (unsigned long long)lay.rowPitch, (unsigned long long)alloc_sz);
      struct drm_mode_destroy_dumb dd = { .handle = dumb.handle };
      ioctl(card_fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dd);
      return VK_ERROR_FORMAT_NOT_SUPPORTED;
   }

   struct drm_prime_handle ph = {
      .handle = dumb.handle,
      .flags = DRM_RDWR | DRM_CLOEXEC,
      .fd = -1,
   };
   int prime_r = ioctl(card_fd, DRM_IOCTL_PRIME_HANDLE_TO_FD, &ph);
   struct drm_mode_destroy_dumb dd = { .handle = dumb.handle };
   ioctl(card_fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dd);
   if (prime_r != 0 || ph.fd < 0)
      return VK_ERROR_OUT_OF_DEVICE_MEMORY;

   int cma_fd = ph.fd;
   int imp_fd = fcntl(cma_fd, F_DUPFD_CLOEXEC, 0);
   if (imp_fd < 0) {
      close(cma_fd);
      return VK_ERROR_TOO_MANY_OBJECTS;
   }

   VkMemoryDedicatedAllocateInfo ded = {
      .sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO,
      .pNext = NULL,
      .image = img,
      .buffer = VK_NULL_HANDLE,
   };
   VkImportMemoryFdInfoKHR imp = {
      .sType = VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR,
      .pNext = &ded,
      .handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT,
      .fd = imp_fd,
   };
   VkMemoryAllocateInfo imp_ai = {
      .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .pNext = &imp,
      .allocationSize = dumb.size,
      .memoryTypeIndex = pAllocateInfo->memoryTypeIndex,
   };

   VkResult r = dev->dispatch_table.AllocateMemory(dev->dispatch_handle, &imp_ai, NULL, pMemory);
   if (r != VK_SUCCESS) {
      close(imp_fd);
      close(cma_fd);
      return r;
   }

   struct maleoon_cma_mem *cm = calloc(1, sizeof(*cm));
   if (!cm) {
      dev->dispatch_table.FreeMemory(dev->dispatch_handle, *pMemory, NULL);
      *pMemory = VK_NULL_HANDLE;
      close(cma_fd);
      return VK_ERROR_OUT_OF_HOST_MEMORY;
   }
   cm->dmabuf_fd = cma_fd;
   cm->size = dumb.size;

   simple_mtx_lock(&dev->state_mutex);
   if (!_mesa_hash_table_u64_search(dev->cma_mem_map, (uint64_t)(uintptr_t)*pMemory))
      __atomic_add_fetch(&dev->cma_mem_count, 1, __ATOMIC_RELEASE);
   _mesa_hash_table_u64_insert(dev->cma_mem_map, (uint64_t)(uintptr_t)*pMemory, cm);
   simple_mtx_unlock(&dev->state_mutex);

   MLOG("CMA scanout alloc: %ux%u fmt=%d pitch=%u size=%llu dmabuf=%d mem=%p (via card0 fd=%d)",
        em->width, em->height, em->format, dumb.pitch, (unsigned long long)dumb.size,
        cma_fd, (void *)*pMemory, card_fd);
   return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetImageMemoryRequirements2(VkDevice _device,
                                    const VkImageMemoryRequirementsInfo2 *pInfo,
                                    VkMemoryRequirements2 *pMemoryRequirements)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   dev->dispatch_table.GetImageMemoryRequirements2(dev->dispatch_handle, pInfo, pMemoryRequirements);

   if (pInfo && pInfo->image && dev->export_img_map && pMemoryRequirements) {
      simple_mtx_lock(&dev->state_mutex);
      bool is_export = _mesa_hash_table_u64_search(dev->export_img_map,
                                                   (uint64_t)(uintptr_t)pInfo->image) != NULL;
      simple_mtx_unlock(&dev->state_mutex);
      if (is_export) {
         VkMemoryDedicatedRequirements *ded =
            vk_find_struct(pMemoryRequirements->pNext, MEMORY_DEDICATED_REQUIREMENTS);
         if (ded) {
            ded->prefersDedicatedAllocation = VK_TRUE;
            ded->requiresDedicatedAllocation = VK_TRUE;
         }
      }
   }
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_AllocateMemory(VkDevice _device, const VkMemoryAllocateInfo *pAllocateInfo,
                       const VkAllocationCallbacks *pAllocator, VkDeviceMemory *pMemory)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   bool need = false;
   bool export_dmabuf = false;
   bool has_import_fd = false;
   int import_fd = -1;
   VkImage dedicated_img = VK_NULL_HANDLE;

   for (const VkBaseInStructure *n = (const VkBaseInStructure *)pAllocateInfo->pNext; n; n = n->pNext) {
      if (n->sType == VK_STRUCTURE_TYPE_WSI_MEMORY_ALLOCATE_INFO_MESA) {
         need = true;
      } else if (n->sType == VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO) {
         if (((const VkExportMemoryAllocateInfo *)n)->handleTypes &
             VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT) {
            need = true;
            export_dmabuf = true;
         }
      } else if (n->sType == VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR) {
         const VkImportMemoryFdInfoKHR *imp = (const VkImportMemoryFdInfoKHR *)n;
         has_import_fd = true;
         import_fd = imp->fd;
         need = true;
      } else if (n->sType == VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO) {
         dedicated_img = ((const VkMemoryDedicatedAllocateInfo *)n)->image;
      } else if (n->sType == VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO) {
         /* Strip VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT to stay off hvgr_mem_4gva.c's
          * mmap_lock <-> mem_lock deadlock; libhvgr.so returns valid BDAs on standard memory. */
         if (((const VkMemoryAllocateFlagsInfo *)n)->flags & VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT)
            need = true;
      }
   }

   /* On Kirin 9000C (charlotte-dpu without SMMU), primary KMS scanout requires
    * physically contiguous single-segment CMA GEM objects. When a KMS compositor
    * allocates a dedicated exportable linear 2D scanout image directly (e.g.
    * MESA_LOADER_DRIVER_OVERRIDE=zink bypassing kmsro), back it with a
    * contiguous CMA dumb buffer from the compositor's own card0 fd and import it
    * into Maleoon 910 for zero-copy hardware scanout. */
   if (export_dmabuf && !has_import_fd && dev->export_img_map && dev->cma_mem_map &&
       dedicated_img != VK_NULL_HANDLE) {
      struct maleoon_export_img_meta em_copy = {0};
      bool is_cand = false;
      simple_mtx_lock(&dev->state_mutex);
      struct maleoon_export_img_meta *em =
         _mesa_hash_table_u64_search(dev->export_img_map, (uint64_t)(uintptr_t)dedicated_img);
      if (em) {
         em_copy = *em;
         is_cand = true;
      }
      simple_mtx_unlock(&dev->state_mutex);

      if (is_cand) {
         VkResult cr = maleoon_try_alloc_cma_scanout(dev, pAllocateInfo, dedicated_img,
                                                     &em_copy, pMemory);
         if (cr == VK_SUCCESS)
            return VK_SUCCESS;
         MLOG("CMA scanout fallback to hvgr: cr=%d (%ux%u fmt=%d)", cr,
              em_copy.width, em_copy.height, em_copy.format);
      }
   }

   if (!need)
      return dev->dispatch_table.AllocateMemory(dev->dispatch_handle, pAllocateInfo, NULL, pMemory);

   /* Guard against importing a DMA-BUF smaller than the GPU image/memory size
    * (prevents GPU MMU out-of-bounds faults on mismatched dumb buffers). */
   if (has_import_fd && import_fd >= 0) {
      off_t fsz = lseek(import_fd, 0, SEEK_END);
      if (fsz > 0) {
         lseek(import_fd, 0, SEEK_SET);
         if ((VkDeviceSize)fsz < pAllocateInfo->allocationSize) {
            MLOG("AllocateMemory(import fd=%d) undersized dmabuf: fd_size=%lld < alloc_size=%llu -> rejecting",
                 import_fd, (long long)fsz, (unsigned long long)pAllocateInfo->allocationSize);
            return VK_ERROR_INVALID_EXTERNAL_HANDLE;
         }
      }
   }

   /* Preserve a dup of any imported DMA-BUF/opaque FD BEFORE calling libhvgr.so
    * (which consumes imp->fd on VK_SUCCESS). Together with stripping co-chained
    * VkExportMemoryAllocateInfo below, this works around a critical libhvgr.so
    * bug where chaining EXPORT+IMPORT in the same VkMemoryAllocateInfo causes
    * libhvgr.so to silently ignore the import FD and allocate a blank hvgr BO —
    * breaking BOTH Zink DMA-BUF Wayland texture import AND kmsro CMA scanout! */
   int saved_import_fd = -1;
   if (has_import_fd && import_fd >= 0 && dev->cma_mem_map)
      saved_import_fd = fcntl(import_fd, F_DUPFD_CLOEXEC, 0);

   VkMemoryAllocateInfo ai = *pAllocateInfo;
   struct { uint8_t buf[64]; } copies[8];
   int ncopies = 0;
   const void *head = NULL;
   VkBaseOutStructure **tail = (VkBaseOutStructure **)&head;

   for (const VkBaseInStructure *n = (const VkBaseInStructure *)pAllocateInfo->pNext; n; n = n->pNext) {
      if (n->sType == VK_STRUCTURE_TYPE_WSI_MEMORY_ALLOCATE_INFO_MESA)
         continue;
      if (has_import_fd && n->sType == VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO)
         continue;
      if (ncopies >= 8)
         break;

      size_t csz = 48;
      if (n->sType == VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO)
         csz = sizeof(VkExportMemoryAllocateInfo);
      else if (n->sType == VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR)
         csz = sizeof(VkImportMemoryFdInfoKHR);
      else if (n->sType == VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO)
         csz = sizeof(VkMemoryDedicatedAllocateInfo);
      else if (n->sType == VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO)
         csz = sizeof(VkMemoryAllocateFlagsInfo);

      memcpy(copies[ncopies].buf, n, csz);
      VkBaseOutStructure *c = (VkBaseOutStructure *)copies[ncopies].buf;
      c->pNext = NULL;
      if (c->sType == VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO) {
         ((VkExportMemoryAllocateInfo *)c)->handleTypes =
            maleoon_translate_handle_types(((VkExportMemoryAllocateInfo *)c)->handleTypes);
      } else if (c->sType == VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR) {
         ((VkImportMemoryFdInfoKHR *)c)->handleType =
            maleoon_translate_handle_types(((VkImportMemoryFdInfoKHR *)c)->handleType);
      } else if (c->sType == VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO) {
         ((VkMemoryAllocateFlagsInfo *)c)->flags &= ~VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
      }
      *tail = c;
      tail = &c->pNext;
      ncopies++;
   }
   ai.pNext = head;
   VkResult r = dev->dispatch_table.AllocateMemory(dev->dispatch_handle, &ai, NULL, pMemory);

   if (saved_import_fd >= 0) {
      if (r == VK_SUCCESS && pMemory && *pMemory) {
         VkDeviceSize map_sz = pAllocateInfo->allocationSize;
         off_t fsz = lseek(saved_import_fd, 0, SEEK_END);
         if (fsz > 0) {
            lseek(saved_import_fd, 0, SEEK_SET);
            map_sz = (VkDeviceSize)fsz;
         }
         struct maleoon_cma_mem *cm = calloc(1, sizeof(*cm));
         if (cm) {
            cm->dmabuf_fd = saved_import_fd;
            cm->size = map_sz;
            cm->is_imported = true;
            simple_mtx_lock(&dev->state_mutex);
            if (!_mesa_hash_table_u64_search(dev->cma_mem_map, (uint64_t)(uintptr_t)*pMemory)) {
               __atomic_add_fetch(&dev->cma_mem_count, 1, __ATOMIC_RELEASE);
               __atomic_add_fetch(&dev->imported_mem_count, 1, __ATOMIC_RELEASE);
            }
            _mesa_hash_table_u64_insert(dev->cma_mem_map, (uint64_t)(uintptr_t)*pMemory, cm);
            simple_mtx_unlock(&dev->state_mutex);
            MLOG("Tracked imported dmabuf fd=%d (saved=%d size=%llu) mem=%p",
                 import_fd, saved_import_fd, (unsigned long long)map_sz, (void *)*pMemory);
         } else {
            close(saved_import_fd);
         }
      } else {
         close(saved_import_fd);
      }
   }
   return r;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_FreeMemory(VkDevice _device, VkDeviceMemory memory,
                   const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (memory && dev->cma_mem_map &&
       __atomic_load_n(&dev->cma_mem_count, __ATOMIC_ACQUIRE) > 0) {
      simple_mtx_lock(&dev->state_mutex);
      struct maleoon_cma_mem *cm =
         _mesa_hash_table_u64_search(dev->cma_mem_map, (uint64_t)(uintptr_t)memory);
      if (cm) {
         _mesa_hash_table_u64_remove(dev->cma_mem_map, (uint64_t)(uintptr_t)memory);
         __atomic_sub_fetch(&dev->cma_mem_count, 1, __ATOMIC_RELEASE);
         if (cm->is_imported)
            __atomic_sub_fetch(&dev->imported_mem_count, 1, __ATOMIC_RELEASE);
         simple_mtx_unlock(&dev->state_mutex);
         if (cm->mapped_ptr)
            munmap(cm->mapped_ptr, (size_t)cm->size);
         if (cm->dmabuf_fd >= 0)
            close(cm->dmabuf_fd);
         free(cm);
      } else {
         simple_mtx_unlock(&dev->state_mutex);
      }
   }
   dev->dispatch_table.FreeMemory(dev->dispatch_handle, memory, NULL);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_MapMemory(VkDevice _device, VkDeviceMemory memory,
                  VkDeviceSize offset, VkDeviceSize size,
                  VkMemoryMapFlags flags, void **ppData)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (memory && dev->cma_mem_map &&
       __atomic_load_n(&dev->cma_mem_count, __ATOMIC_ACQUIRE) > 0) {
      simple_mtx_lock(&dev->state_mutex);
      struct maleoon_cma_mem *cm =
         _mesa_hash_table_u64_search(dev->cma_mem_map, (uint64_t)(uintptr_t)memory);
      if (cm) {
         if (offset >= cm->size) {
            simple_mtx_unlock(&dev->state_mutex);
            return VK_ERROR_MEMORY_MAP_FAILED;
         }
         if (!cm->mapped_ptr) {
            void *p = mmap(NULL, (size_t)cm->size, PROT_READ | PROT_WRITE,
                           MAP_SHARED, cm->dmabuf_fd, 0);
            if (p == MAP_FAILED) {
               simple_mtx_unlock(&dev->state_mutex);
               return VK_ERROR_MEMORY_MAP_FAILED;
            }
            cm->mapped_ptr = p;
         }
         *ppData = (uint8_t *)cm->mapped_ptr + offset;
         simple_mtx_unlock(&dev->state_mutex);
         return VK_SUCCESS;
      }
      simple_mtx_unlock(&dev->state_mutex);
   }
   return dev->dispatch_table.MapMemory(dev->dispatch_handle, memory, offset, size, flags, ppData);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_UnmapMemory(VkDevice _device, VkDeviceMemory memory)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (memory && dev->cma_mem_map &&
       __atomic_load_n(&dev->cma_mem_count, __ATOMIC_ACQUIRE) > 0) {
      simple_mtx_lock(&dev->state_mutex);
      struct maleoon_cma_mem *cm =
         _mesa_hash_table_u64_search(dev->cma_mem_map, (uint64_t)(uintptr_t)memory);
      if (cm) {
         if (cm->mapped_ptr) {
            munmap(cm->mapped_ptr, (size_t)cm->size);
            cm->mapped_ptr = NULL;
         }
         simple_mtx_unlock(&dev->state_mutex);
         return;
      }
      simple_mtx_unlock(&dev->state_mutex);
   }
   dev->dispatch_table.UnmapMemory(dev->dispatch_handle, memory);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_FlushMappedMemoryRanges(VkDevice _device, uint32_t memoryRangeCount,
                                const VkMappedMemoryRange *pMemoryRanges)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (!memoryRangeCount || !dev->cma_mem_map ||
       __atomic_load_n(&dev->cma_mem_count, __ATOMIC_ACQUIRE) == 0)
      return dev->dispatch_table.FlushMappedMemoryRanges(dev->dispatch_handle, memoryRangeCount, pMemoryRanges);

   VkMappedMemoryRange filtered[32];
   uint32_t n = 0;
   bool any_cma = false;
   simple_mtx_lock(&dev->state_mutex);
   for (uint32_t i = 0; i < memoryRangeCount; i++) {
      if (_mesa_hash_table_u64_search(dev->cma_mem_map, (uint64_t)(uintptr_t)pMemoryRanges[i].memory)) {
         any_cma = true;
         continue;
      }
      if (n < 32)
         filtered[n++] = pMemoryRanges[i];
   }
   simple_mtx_unlock(&dev->state_mutex);

   if (!any_cma)
      return dev->dispatch_table.FlushMappedMemoryRanges(dev->dispatch_handle, memoryRangeCount, pMemoryRanges);
   if (n == 0)
      return VK_SUCCESS;
   return dev->dispatch_table.FlushMappedMemoryRanges(dev->dispatch_handle, n, filtered);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_InvalidateMappedMemoryRanges(VkDevice _device, uint32_t memoryRangeCount,
                                     const VkMappedMemoryRange *pMemoryRanges)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (!memoryRangeCount || !dev->cma_mem_map ||
       __atomic_load_n(&dev->cma_mem_count, __ATOMIC_ACQUIRE) == 0)
      return dev->dispatch_table.InvalidateMappedMemoryRanges(dev->dispatch_handle, memoryRangeCount, pMemoryRanges);

   VkMappedMemoryRange filtered[32];
   uint32_t n = 0;
   bool any_cma = false;
   simple_mtx_lock(&dev->state_mutex);
   for (uint32_t i = 0; i < memoryRangeCount; i++) {
      if (_mesa_hash_table_u64_search(dev->cma_mem_map, (uint64_t)(uintptr_t)pMemoryRanges[i].memory)) {
         any_cma = true;
         continue;
      }
      if (n < 32)
         filtered[n++] = pMemoryRanges[i];
   }
   simple_mtx_unlock(&dev->state_mutex);

   if (!any_cma)
      return dev->dispatch_table.InvalidateMappedMemoryRanges(dev->dispatch_handle, memoryRangeCount, pMemoryRanges);
   if (n == 0)
      return VK_SUCCESS;
   return dev->dispatch_table.InvalidateMappedMemoryRanges(dev->dispatch_handle, n, filtered);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_GetMemoryFdKHR(VkDevice _device, const VkMemoryGetFdInfoKHR *pGetFdInfo, int *pFd)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (pGetFdInfo->memory && dev->cma_mem_map &&
       __atomic_load_n(&dev->cma_mem_count, __ATOMIC_ACQUIRE) > 0) {
      simple_mtx_lock(&dev->state_mutex);
      struct maleoon_cma_mem *cm =
         _mesa_hash_table_u64_search(dev->cma_mem_map, (uint64_t)(uintptr_t)pGetFdInfo->memory);
      int dup_fd = -1;
      bool found = (cm != NULL);
      if (found)
         dup_fd = fcntl(cm->dmabuf_fd, F_DUPFD_CLOEXEC, 0);
      simple_mtx_unlock(&dev->state_mutex);
      if (found) {
         if (dup_fd < 0)
            return VK_ERROR_TOO_MANY_OBJECTS;
         *pFd = dup_fd;
         return VK_SUCCESS;
      }
   }
   VkMemoryGetFdInfoKHR info = *pGetFdInfo;
   info.handleType = maleoon_translate_handle_types(info.handleType);
   return dev->dispatch_table.GetMemoryFdKHR(dev->dispatch_handle, &info, pFd);
}

static int
maleoon_export_signaled_sync_fd(struct maleoon_device *dev)
{
   simple_mtx_lock(&dev->state_mutex);
   if (dev->dummy_dmabuf_fd < 0 && dev->dispatch_table.GetMemoryFdKHR) {
      VkExportMemoryAllocateInfo exp_ai = {
         .sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO,
         .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT,
      };
      VkMemoryAllocateInfo mai = {
         .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
         .pNext = &exp_ai,
         .allocationSize = 4096,
         .memoryTypeIndex = 0,
      };
      if (dev->dispatch_table.AllocateMemory(dev->dispatch_handle, &mai, NULL,
                                             &dev->dummy_dmabuf_mem) == VK_SUCCESS) {
         VkMemoryGetFdInfoKHR gfi = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR,
            .memory = dev->dummy_dmabuf_mem,
            .handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT,
         };
         int fd = -1;
         if (dev->dispatch_table.GetMemoryFdKHR(dev->dispatch_handle, &gfi, &fd) == VK_SUCCESS)
            dev->dummy_dmabuf_fd = fd;
      }
   }
   int dmabuf_fd = dev->dummy_dmabuf_fd;
   simple_mtx_unlock(&dev->state_mutex);

   if (dmabuf_fd < 0)
      return -1;

   struct dma_buf_export_sync_file esf = {
      .flags = DMA_BUF_SYNC_READ,
      .fd = -1,
   };
   if (ioctl(dmabuf_fd, DMA_BUF_IOCTL_EXPORT_SYNC_FILE, &esf) == 0 && esf.fd >= 0)
      return esf.fd;
   return -1;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_GetSemaphoreFdKHR(VkDevice _device, const VkSemaphoreGetFdInfoKHR *pGetFdInfo, int *pFd)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (!dev->dispatch_table.GetSemaphoreFdKHR)
      return VK_ERROR_FEATURE_NOT_PRESENT;

   int fd = -1;
   VkResult r = dev->dispatch_table.GetSemaphoreFdKHR(dev->dispatch_handle, pGetFdInfo, &fd);
   if (r != VK_SUCCESS)
      return r;

   if (pGetFdInfo->handleType == VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT) {
      bool valid_sync_file = false;
      if (fd >= 0) {
         struct sync_file_info sfi = {0};
         if (ioctl(fd, SYNC_IOC_FILE_INFO, &sfi) == 0)
            valid_sync_file = true;
      }
      if (!valid_sync_file) {
         static bool logged_sync_fallback = false;
         if (!logged_sync_fallback) {
            MLOG("GetSemaphoreFdKHR(SYNC_FD) vendor fd=%d not a valid sync_file -> QueueWaitIdle + signaled sync_file", fd);
            logged_sync_fallback = true;
         }
         if (fd >= 0)
            close(fd);
         /* Wait for submitted GPU rendering to complete before handing a
          * signaled sync_file to Wayland/DRM consumers (prevents tearing and
          * incomplete tiles when libhvgr.so cannot export a real sync_file). */
         if (dev->graphics_queue && dev->dispatch_table.QueueWaitIdle) {
            simple_mtx_lock(&dev->graphics_queue->submit_mutex);
            dev->dispatch_table.QueueWaitIdle(dev->graphics_queue->dispatch_handle);
            simple_mtx_unlock(&dev->graphics_queue->submit_mutex);
         }
         fd = maleoon_export_signaled_sync_fd(dev);
      }
   }

   *pFd = fd;
   return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_GetMemoryFdPropertiesKHR(VkDevice _device,
                                 VkExternalMemoryHandleTypeFlagBits handleType,
                                 int fd,
                                 VkMemoryFdPropertiesKHR *pMemoryFdProperties)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT) {
      pMemoryFdProperties->memoryTypeBits = 0x3;
      return VK_SUCCESS;
   }
   if (dev->dispatch_table.GetMemoryFdPropertiesKHR) {
      return dev->dispatch_table.GetMemoryFdPropertiesKHR(
         dev->dispatch_handle, handleType, fd, pMemoryFdProperties);
   }
   pMemoryFdProperties->memoryTypeBits = 0x3;
   return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateSampler(VkDevice _device, const VkSamplerCreateInfo *pCreateInfo,
                      const VkAllocationCallbacks *pAllocator, VkSampler *pSampler)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   bool has_non_seamless =
      (pCreateInfo->flags & VK_SAMPLER_CREATE_NON_SEAMLESS_CUBE_MAP_BIT_EXT) != 0;
   bool has_custom_bc =
      pCreateInfo->borderColor == VK_BORDER_COLOR_FLOAT_CUSTOM_EXT ||
      pCreateInfo->borderColor == VK_BORDER_COLOR_INT_CUSTOM_EXT ||
      vk_find_struct_const(pCreateInfo->pNext, SAMPLER_CUSTOM_BORDER_COLOR_CREATE_INFO_EXT) != NULL;

   if (!has_non_seamless && !has_custom_bc)
      return dev->dispatch_table.CreateSampler(dev->dispatch_handle, pCreateInfo, NULL, pSampler);

   VkSamplerCreateInfo sci = *pCreateInfo;
   sci.flags &= ~VK_SAMPLER_CREATE_NON_SEAMLESS_CUBE_MAP_BIT_EXT;

   if (has_custom_bc) {
      const VkSamplerCustomBorderColorCreateInfoEXT *cb =
         vk_find_struct_const(pCreateInfo->pNext, SAMPLER_CUSTOM_BORDER_COLOR_CREATE_INFO_EXT);
      bool is_int = (sci.borderColor == VK_BORDER_COLOR_INT_CUSTOM_EXT);
      if (cb) {
         if (is_int) {
            bool rgb_nz = (cb->customBorderColor.int32[0] || cb->customBorderColor.int32[1] ||
                           cb->customBorderColor.int32[2]);
            bool a_nz = (cb->customBorderColor.int32[3] != 0);
            sci.borderColor = rgb_nz ? VK_BORDER_COLOR_INT_OPAQUE_WHITE :
                              (a_nz ? VK_BORDER_COLOR_INT_OPAQUE_BLACK :
                                      VK_BORDER_COLOR_INT_TRANSPARENT_BLACK);
         } else {
            float lum = cb->customBorderColor.float32[0] + cb->customBorderColor.float32[1] +
                        cb->customBorderColor.float32[2];
            float a = cb->customBorderColor.float32[3];
            sci.borderColor = (lum > 1.5f) ? VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE :
                              ((a > 0.5f) ? VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK :
                                            VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK);
         }
      } else {
         sci.borderColor = is_int ? VK_BORDER_COLOR_INT_TRANSPARENT_BLACK :
                                    VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
      }

      /* Strip SAMPLER_CUSTOM_BORDER_COLOR_CREATE_INFO_EXT from pNext */
      const VkBaseInStructure *pn = sci.pNext;
      while (pn && pn->sType == VK_STRUCTURE_TYPE_SAMPLER_CUSTOM_BORDER_COLOR_CREATE_INFO_EXT)
         pn = pn->pNext;
      sci.pNext = pn;
   }
   return dev->dispatch_table.CreateSampler(dev->dispatch_handle, &sci, NULL, pSampler);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdSetLineStipple(VkCommandBuffer commandBuffer,
                          uint32_t lineStippleFactor,
                          uint16_t lineStipplePattern)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   if (cb->device->dispatch_table.CmdSetLineStipple) {
      cb->device->dispatch_table.CmdSetLineStipple(
         cb->dispatch_handle, lineStippleFactor, lineStipplePattern);
   }
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_GetImageDrmFormatModifierPropertiesEXT(
   VkDevice _device, VkImage image,
   VkImageDrmFormatModifierPropertiesEXT *pProperties)
{
   pProperties->drmFormatModifier = 0; /* DRM_FORMAT_MOD_LINEAR */
   return VK_SUCCESS;
}

/* ---------------- VK_EXT_robustness2 nullDescriptor emulation ---------------- */
VKAPI_ATTR void VKAPI_CALL
maleoon_UpdateDescriptorSets(VkDevice _device,
                             uint32_t descriptorWriteCount,
                             const VkWriteDescriptorSet *pDescriptorWrites,
                             uint32_t descriptorCopyCount,
                             const VkCopyDescriptorSet *pDescriptorCopies)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (!descriptorWriteCount || !pDescriptorWrites) {
      dev->dispatch_table.UpdateDescriptorSets(dev->dispatch_handle,
                                               descriptorWriteCount, pDescriptorWrites,
                                               descriptorCopyCount, pDescriptorCopies);
      return;
   }

   bool has_null = false;
   for (uint32_t i = 0; i < descriptorWriteCount && !has_null; i++) {
      const VkWriteDescriptorSet *w = &pDescriptorWrites[i];
      VkDescriptorType dt = w->descriptorType;
      if ((dt == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER ||
           dt == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER ||
           dt == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC ||
           dt == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC) && w->pBufferInfo) {
         for (uint32_t j = 0; j < w->descriptorCount; j++)
            if (w->pBufferInfo[j].buffer == VK_NULL_HANDLE) { has_null = true; break; }
      } else if ((dt == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER ||
                  dt == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE ||
                  dt == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE ||
                  dt == VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT) && w->pImageInfo) {
         for (uint32_t j = 0; j < w->descriptorCount; j++) {
            if (w->pImageInfo[j].imageView == VK_NULL_HANDLE ||
                w->pImageInfo[j].imageLayout == VK_IMAGE_LAYOUT_ATTACHMENT_FEEDBACK_LOOP_OPTIMAL_EXT ||
                (dt == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER &&
                 w->pImageInfo[j].sampler == VK_NULL_HANDLE)) {
               has_null = true; break;
            }
         }
      } else if ((dt == VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER ||
                  dt == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER) && w->pTexelBufferView) {
         for (uint32_t j = 0; j < w->descriptorCount; j++)
            if (w->pTexelBufferView[j] == VK_NULL_HANDLE) { has_null = true; break; }
      }
   }

   if (!has_null) {
      dev->dispatch_table.UpdateDescriptorSets(dev->dispatch_handle,
                                               descriptorWriteCount, pDescriptorWrites,
                                               descriptorCopyCount, pDescriptorCopies);
      return;
   }

   VkWriteDescriptorSet *nw = calloc(descriptorWriteCount, sizeof(*nw));
   void **to_free = calloc(descriptorWriteCount, sizeof(void *));
   uint32_t nf = 0;
   for (uint32_t i = 0; i < descriptorWriteCount; i++) {
      nw[i] = pDescriptorWrites[i];
      VkDescriptorType dt = nw[i].descriptorType;
      uint32_t cnt = nw[i].descriptorCount;
      if ((dt == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER ||
           dt == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER ||
           dt == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC ||
           dt == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC) && nw[i].pBufferInfo) {
         VkDescriptorBufferInfo *bi = calloc(cnt, sizeof(*bi));
         memcpy(bi, nw[i].pBufferInfo, cnt * sizeof(*bi));
         for (uint32_t j = 0; j < cnt; j++)
            if (bi[j].buffer == VK_NULL_HANDLE) {
               bi[j].buffer = dev->dummy_buf; bi[j].offset = 0; bi[j].range = 64;
            }
         nw[i].pBufferInfo = bi;
         to_free[nf++] = bi;
      } else if ((dt == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER ||
                  dt == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE ||
                  dt == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE ||
                  dt == VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT) && nw[i].pImageInfo) {
         VkDescriptorImageInfo *ii = calloc(cnt, sizeof(*ii));
         memcpy(ii, nw[i].pImageInfo, cnt * sizeof(*ii));
         for (uint32_t j = 0; j < cnt; j++) {
            ii[j].imageLayout = maleoon_sanitize_image_layout(ii[j].imageLayout);
            if (ii[j].imageView == VK_NULL_HANDLE) {
               ii[j].imageView = dev->dummy_img_view;
               ii[j].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
            }
            if (dt == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER &&
                ii[j].sampler == VK_NULL_HANDLE)
               ii[j].sampler = dev->dummy_sampler;
         }
         nw[i].pImageInfo = ii;
         to_free[nf++] = ii;
      } else if ((dt == VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER ||
                  dt == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER) && nw[i].pTexelBufferView) {
         VkBufferView *bv = calloc(cnt, sizeof(*bv));
         memcpy(bv, nw[i].pTexelBufferView, cnt * sizeof(*bv));
         for (uint32_t j = 0; j < cnt; j++)
            if (bv[j] == VK_NULL_HANDLE) bv[j] = dev->dummy_buf_view;
         nw[i].pTexelBufferView = bv;
         to_free[nf++] = bv;
      }
   }

   dev->dispatch_table.UpdateDescriptorSets(dev->dispatch_handle,
                                            descriptorWriteCount, nw,
                                            descriptorCopyCount, pDescriptorCopies);
   for (uint32_t i = 0; i < nf; i++)
      free(to_free[i]);
   free(to_free);
   free(nw);
}

static size_t
maleoon_tmpl_entry_elem_size(VkDescriptorType dt)
{
   switch (dt) {
   case VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER:
   case VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER:
      return sizeof(VkBufferView);
   case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
   case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER:
   case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC:
   case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC:
      return sizeof(VkDescriptorBufferInfo);
   case VK_DESCRIPTOR_TYPE_INLINE_UNIFORM_BLOCK:
      return 1;
   default:
      return sizeof(VkDescriptorImageInfo);
   }
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateDescriptorSetLayout(VkDevice _device,
                                  const VkDescriptorSetLayoutCreateInfo *pCreateInfo,
                                  const VkAllocationCallbacks *pAllocator,
                                  VkDescriptorSetLayout *pSetLayout)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (pCreateInfo->flags & VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT) {
      VkDescriptorSetLayoutCreateInfo ci = *pCreateInfo;
      ci.flags &= ~VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT;
      return dev->dispatch_table.CreateDescriptorSetLayout(dev->dispatch_handle, &ci, NULL, pSetLayout);
   }
   return dev->dispatch_table.CreateDescriptorSetLayout(dev->dispatch_handle, pCreateInfo, NULL, pSetLayout);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateDescriptorUpdateTemplate(
   VkDevice _device,
   const VkDescriptorUpdateTemplateCreateInfo *pCreateInfo,
   const VkAllocationCallbacks *pAllocator,
   VkDescriptorUpdateTemplate *pDescriptorUpdateTemplate)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   VkDescriptorUpdateTemplateCreateInfo ci = *pCreateInfo;
   bool is_push = (pCreateInfo->templateType == VK_DESCRIPTOR_UPDATE_TEMPLATE_TYPE_PUSH_DESCRIPTORS);
   VkDescriptorSetLayout push_dsl = VK_NULL_HANDLE;

   if (is_push) {
      simple_mtx_lock(&dev->pipe_mutex);
      struct maleoon_layout_meta *lm =
         _mesa_hash_table_u64_search(dev->layout_map, (uint64_t)(uintptr_t)pCreateInfo->pipelineLayout);
      if (lm && pCreateInfo->set < lm->set_count)
         push_dsl = lm->sets[pCreateInfo->set];
      simple_mtx_unlock(&dev->pipe_mutex);
      if (!push_dsl)
         return VK_ERROR_INITIALIZATION_FAILED;
      ci.templateType = VK_DESCRIPTOR_UPDATE_TEMPLATE_TYPE_DESCRIPTOR_SET;
      ci.descriptorSetLayout = push_dsl;
      ci.pipelineLayout = VK_NULL_HANDLE;
      ci.set = 0;
   }

   VkResult r = dev->dispatch_table.CreateDescriptorUpdateTemplate(
      dev->dispatch_handle, &ci, NULL, pDescriptorUpdateTemplate);
   if (r == VK_SUCCESS && pDescriptorUpdateTemplate && *pDescriptorUpdateTemplate &&
       (pCreateInfo->descriptorUpdateEntryCount || is_push)) {
      size_t max_b = 0;
      for (uint32_t i = 0; i < pCreateInfo->descriptorUpdateEntryCount; i++) {
         const VkDescriptorUpdateTemplateEntry *e = &pCreateInfo->pDescriptorUpdateEntries[i];
         if (e->descriptorCount == 0)
            continue;
         size_t end;
         if (e->descriptorType == VK_DESCRIPTOR_TYPE_INLINE_UNIFORM_BLOCK) {
            end = e->offset + (size_t)e->descriptorCount;
         } else {
            size_t elem = maleoon_tmpl_entry_elem_size(e->descriptorType);
            size_t stride = e->stride ? e->stride : elem;
            end = e->offset + (size_t)(e->descriptorCount - 1) * stride + elem;
         }
         if (end > max_b)
            max_b = end;
      }
      struct maleoon_tmpl_meta *tm = calloc(1, sizeof(*tm));
      if (tm) {
         tm->tmpl = *pDescriptorUpdateTemplate;
         tm->count = pCreateInfo->descriptorUpdateEntryCount;
         tm->is_push = is_push;
         tm->push_bind_point = pCreateInfo->pipelineBindPoint;
         tm->push_dsl = push_dsl;
         tm->push_set = pCreateInfo->set;
         if (tm->count) {
            tm->entries = calloc(tm->count, sizeof(VkDescriptorUpdateTemplateEntry));
            if (tm->entries) {
               memcpy(tm->entries, pCreateInfo->pDescriptorUpdateEntries,
                      tm->count * sizeof(VkDescriptorUpdateTemplateEntry));
            }
         }
         if (!tm->count || tm->entries) {
            tm->max_bytes = max_b;
            simple_mtx_lock(&dev->tmpl_mutex);
            struct maleoon_tmpl_meta *old =
               _mesa_hash_table_u64_search(dev->tmpl_map, (uint64_t)(uintptr_t)tm->tmpl);
            if (old) {
               free(old->entries);
               free(old);
            }
            _mesa_hash_table_u64_insert(dev->tmpl_map, (uint64_t)(uintptr_t)tm->tmpl, tm);
            simple_mtx_unlock(&dev->tmpl_mutex);
         } else {
            free(tm);
         }
      }
   }
   return r;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyDescriptorSetLayout(VkDevice _device,
                                   VkDescriptorSetLayout descriptorSetLayout,
                                   const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (!descriptorSetLayout)
      return;

   /* Defer actual vendor DestroyDescriptorSetLayout until DestroyDevice:
    * libhvgr.so immediately DeleteObject()'s Core::DescriptorSetLayout with no
    * refcounting, leaving dangling raw pointers in live DescriptorSets and
    * DescriptorUpdateTemplates (SIGSEGV in DescriptorSetLayoutBinding::GetBindingCount). */
   simple_mtx_lock(&dev->state_mutex);
   bool dup = false;
   for (uint32_t i = 0; i < dev->n_deferred_dsls; i++) {
      if (dev->deferred_dsls[i] == descriptorSetLayout) {
         dup = true;
         break;
      }
   }
   if (!dup) {
      if (dev->n_deferred_dsls == dev->cap_deferred_dsls) {
         uint32_t nc = dev->cap_deferred_dsls ? dev->cap_deferred_dsls * 2 : 64;
         VkDescriptorSetLayout *na = realloc(dev->deferred_dsls, nc * sizeof(*na));
         if (na) {
            dev->deferred_dsls = na;
            dev->cap_deferred_dsls = nc;
         }
      }
      if (dev->n_deferred_dsls < dev->cap_deferred_dsls)
         dev->deferred_dsls[dev->n_deferred_dsls++] = descriptorSetLayout;
   }
   simple_mtx_unlock(&dev->state_mutex);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyDescriptorUpdateTemplate(VkDevice _device,
                                        VkDescriptorUpdateTemplate descriptorUpdateTemplate,
                                        const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (descriptorUpdateTemplate) {
      simple_mtx_lock(&dev->tmpl_mutex);
      struct maleoon_tmpl_meta *tm =
         _mesa_hash_table_u64_search(dev->tmpl_map, (uint64_t)(uintptr_t)descriptorUpdateTemplate);
      if (tm) {
         _mesa_hash_table_u64_remove(dev->tmpl_map, (uint64_t)(uintptr_t)descriptorUpdateTemplate);
         free(tm->entries);
         free(tm);
      }
      simple_mtx_unlock(&dev->tmpl_mutex);
   }
   dev->dispatch_table.DestroyDescriptorUpdateTemplate(dev->dispatch_handle,
                                                       descriptorUpdateTemplate, NULL);
}

static void
maleoon_update_ds_with_tmpl_meta(struct maleoon_device *dev,
                                 VkDescriptorSet descriptorSet,
                                 VkDescriptorUpdateTemplate descriptorUpdateTemplate,
                                 const struct maleoon_tmpl_meta *m,
                                 const void *pData,
                                 bool unlock_tmpl_mtx)
{
   if (!pData || !m || !m->max_bytes) {
      if (unlock_tmpl_mtx)
         simple_mtx_unlock(&dev->tmpl_mutex);
      dev->dispatch_table.UpdateDescriptorSetWithTemplate(
         dev->dispatch_handle, descriptorSet, descriptorUpdateTemplate, pData);
      return;
   }

   /* Fast read-only scan: avoid copying pData unless nullDescriptor or
    * feedback-loop layout patching is actually required. */
   bool need_patch = false;
   const uint8_t *src = (const uint8_t *)pData;
   for (uint32_t i = 0; i < m->count && !need_patch; i++) {
      const VkDescriptorUpdateTemplateEntry *e = &m->entries[i];
      VkDescriptorType dt = e->descriptorType;
      if (e->descriptorCount == 0 || dt == VK_DESCRIPTOR_TYPE_INLINE_UNIFORM_BLOCK)
         continue;
      size_t elem = maleoon_tmpl_entry_elem_size(dt);
      size_t stride = e->stride ? e->stride : elem;
      for (uint32_t j = 0; j < e->descriptorCount; j++) {
         const uint8_t *p = src + e->offset + (size_t)j * stride;
         if (dt == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER ||
             dt == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER ||
             dt == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC ||
             dt == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC) {
            const VkDescriptorBufferInfo *bi = (const VkDescriptorBufferInfo *)p;
            if (bi->buffer == VK_NULL_HANDLE) {
               need_patch = true;
               break;
            }
         } else if (dt == VK_DESCRIPTOR_TYPE_SAMPLER) {
            const VkDescriptorImageInfo *ii = (const VkDescriptorImageInfo *)p;
            if (ii->sampler == VK_NULL_HANDLE) {
               need_patch = true;
               break;
            }
         } else if (dt == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER ||
                    dt == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE ||
                    dt == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE ||
                    dt == VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT) {
            const VkDescriptorImageInfo *ii = (const VkDescriptorImageInfo *)p;
            if (ii->imageLayout == VK_IMAGE_LAYOUT_ATTACHMENT_FEEDBACK_LOOP_OPTIMAL_EXT ||
                ii->imageView == VK_NULL_HANDLE ||
                (dt == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER && ii->sampler == VK_NULL_HANDLE)) {
               need_patch = true;
               break;
            }
         } else if (dt == VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER ||
                    dt == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER) {
            const VkBufferView *bv = (const VkBufferView *)p;
            if (*bv == VK_NULL_HANDLE) {
               need_patch = true;
               break;
            }
         }
      }
   }

   if (!need_patch) {
      if (unlock_tmpl_mtx)
         simple_mtx_unlock(&dev->tmpl_mutex);
      dev->dispatch_table.UpdateDescriptorSetWithTemplate(
         dev->dispatch_handle, descriptorSet, descriptorUpdateTemplate, pData);
      return;
   }

   uint8_t stack_copy[1024];
   uint8_t *copy = m->max_bytes <= sizeof(stack_copy) ? stack_copy : malloc(m->max_bytes);
   if (!copy) {
      if (unlock_tmpl_mtx)
         simple_mtx_unlock(&dev->tmpl_mutex);
      dev->dispatch_table.UpdateDescriptorSetWithTemplate(
         dev->dispatch_handle, descriptorSet, descriptorUpdateTemplate, pData);
      return;
   }
   memcpy(copy, pData, m->max_bytes);
   for (uint32_t i = 0; i < m->count; i++) {
      const VkDescriptorUpdateTemplateEntry *e = &m->entries[i];
      VkDescriptorType dt = e->descriptorType;
      if (e->descriptorCount == 0 || dt == VK_DESCRIPTOR_TYPE_INLINE_UNIFORM_BLOCK)
         continue;
      size_t elem = maleoon_tmpl_entry_elem_size(dt);
      size_t stride = e->stride ? e->stride : elem;
      for (uint32_t j = 0; j < e->descriptorCount; j++) {
         uint8_t *p = copy + e->offset + (size_t)j * stride;
         if (dt == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER ||
             dt == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER ||
             dt == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC ||
             dt == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC) {
            VkDescriptorBufferInfo *bi = (VkDescriptorBufferInfo *)p;
            if (bi->buffer == VK_NULL_HANDLE) {
               bi->buffer = dev->dummy_buf; bi->offset = 0; bi->range = 64;
            }
         } else if (dt == VK_DESCRIPTOR_TYPE_SAMPLER) {
            VkDescriptorImageInfo *ii = (VkDescriptorImageInfo *)p;
            if (ii->sampler == VK_NULL_HANDLE)
               ii->sampler = dev->dummy_sampler;
         } else if (dt == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER ||
                    dt == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE ||
                    dt == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE ||
                    dt == VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT) {
            VkDescriptorImageInfo *ii = (VkDescriptorImageInfo *)p;
            ii->imageLayout = maleoon_sanitize_image_layout(ii->imageLayout);
            if (ii->imageView == VK_NULL_HANDLE) {
               ii->imageView = dev->dummy_img_view;
               ii->imageLayout = VK_IMAGE_LAYOUT_GENERAL;
            }
            if (dt == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER &&
                ii->sampler == VK_NULL_HANDLE)
               ii->sampler = dev->dummy_sampler;
         } else if (dt == VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER ||
                    dt == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER) {
            VkBufferView *bv = (VkBufferView *)p;
            if (*bv == VK_NULL_HANDLE)
               *bv = dev->dummy_buf_view;
         }
      }
   }
   if (unlock_tmpl_mtx)
      simple_mtx_unlock(&dev->tmpl_mutex);

   dev->dispatch_table.UpdateDescriptorSetWithTemplate(
      dev->dispatch_handle, descriptorSet, descriptorUpdateTemplate, copy);
   if (copy != stack_copy)
      free(copy);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_UpdateDescriptorSetWithTemplate(VkDevice _device,
                                        VkDescriptorSet descriptorSet,
                                        VkDescriptorUpdateTemplate descriptorUpdateTemplate,
                                        const void *pData)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (!pData) {
      dev->dispatch_table.UpdateDescriptorSetWithTemplate(
         dev->dispatch_handle, descriptorSet, descriptorUpdateTemplate, pData);
      return;
   }
   simple_mtx_lock(&dev->tmpl_mutex);
   struct maleoon_tmpl_meta *m =
      _mesa_hash_table_u64_search(dev->tmpl_map, (uint64_t)(uintptr_t)descriptorUpdateTemplate);
   maleoon_update_ds_with_tmpl_meta(dev, descriptorSet, descriptorUpdateTemplate, m, pData, true);
}

/* ---------------- Feedback-loop image layout sanitization on barriers & image ops ---------------- */
VKAPI_ATTR void VKAPI_CALL
maleoon_CmdPipelineBarrier(VkCommandBuffer commandBuffer,
                           VkPipelineStageFlags srcStageMask,
                           VkPipelineStageFlags dstStageMask,
                           VkDependencyFlags dependencyFlags,
                           uint32_t memoryBarrierCount,
                           const VkMemoryBarrier *pMemoryBarriers,
                           uint32_t bufferMemoryBarrierCount,
                           const VkBufferMemoryBarrier *pBufferMemoryBarriers,
                           uint32_t imageMemoryBarrierCount,
                           const VkImageMemoryBarrier *pImageMemoryBarriers)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   bool need = false;
   for (uint32_t i = 0; i < imageMemoryBarrierCount; i++) {
      if (pImageMemoryBarriers[i].oldLayout == VK_IMAGE_LAYOUT_ATTACHMENT_FEEDBACK_LOOP_OPTIMAL_EXT ||
          pImageMemoryBarriers[i].newLayout == VK_IMAGE_LAYOUT_ATTACHMENT_FEEDBACK_LOOP_OPTIMAL_EXT) {
         need = true;
         break;
      }
   }
   if (!need) {
      cb->device->dispatch_table.CmdPipelineBarrier(
         cb->dispatch_handle, srcStageMask, dstStageMask, dependencyFlags,
         memoryBarrierCount, pMemoryBarriers,
         bufferMemoryBarrierCount, pBufferMemoryBarriers,
         imageMemoryBarrierCount, pImageMemoryBarriers);
      return;
   }
   VkImageMemoryBarrier stack_imb[16];
   VkImageMemoryBarrier *imb =
      imageMemoryBarrierCount <= 16 ? stack_imb : calloc(imageMemoryBarrierCount, sizeof(*imb));
   memcpy(imb, pImageMemoryBarriers, imageMemoryBarrierCount * sizeof(*imb));
   for (uint32_t i = 0; i < imageMemoryBarrierCount; i++) {
      imb[i].oldLayout = maleoon_sanitize_image_layout(imb[i].oldLayout);
      imb[i].newLayout = maleoon_sanitize_image_layout(imb[i].newLayout);
   }
   cb->device->dispatch_table.CmdPipelineBarrier(
      cb->dispatch_handle, srcStageMask, dstStageMask, dependencyFlags,
      memoryBarrierCount, pMemoryBarriers,
      bufferMemoryBarrierCount, pBufferMemoryBarriers,
      imageMemoryBarrierCount, imb);
   if (imb != stack_imb) free(imb);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdPipelineBarrier2(VkCommandBuffer commandBuffer,
                            const VkDependencyInfo *pDependencyInfo)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   bool need = false;
   for (uint32_t i = 0; i < pDependencyInfo->imageMemoryBarrierCount; i++) {
      if (pDependencyInfo->pImageMemoryBarriers[i].oldLayout == VK_IMAGE_LAYOUT_ATTACHMENT_FEEDBACK_LOOP_OPTIMAL_EXT ||
          pDependencyInfo->pImageMemoryBarriers[i].newLayout == VK_IMAGE_LAYOUT_ATTACHMENT_FEEDBACK_LOOP_OPTIMAL_EXT) {
         need = true;
         break;
      }
   }
   if (!need) {
      cb->device->dispatch_table.CmdPipelineBarrier2(cb->dispatch_handle, pDependencyInfo);
      return;
   }
   uint32_t cnt = pDependencyInfo->imageMemoryBarrierCount;
   VkImageMemoryBarrier2 stack_imb[16];
   VkImageMemoryBarrier2 *imb = cnt <= 16 ? stack_imb : calloc(cnt, sizeof(*imb));
   memcpy(imb, pDependencyInfo->pImageMemoryBarriers, cnt * sizeof(*imb));
   for (uint32_t i = 0; i < cnt; i++) {
      imb[i].oldLayout = maleoon_sanitize_image_layout(imb[i].oldLayout);
      imb[i].newLayout = maleoon_sanitize_image_layout(imb[i].newLayout);
   }
   VkDependencyInfo dep = *pDependencyInfo;
   dep.pImageMemoryBarriers = imb;
   cb->device->dispatch_table.CmdPipelineBarrier2(cb->dispatch_handle, &dep);
   if (imb != stack_imb) free(imb);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdCopyImage(VkCommandBuffer commandBuffer,
                     VkImage srcImage, VkImageLayout srcImageLayout,
                     VkImage dstImage, VkImageLayout dstImageLayout,
                     uint32_t regionCount, const VkImageCopy *pRegions)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->device->dispatch_table.CmdCopyImage(
      cb->dispatch_handle,
      srcImage, maleoon_sanitize_image_layout(srcImageLayout),
      dstImage, maleoon_sanitize_image_layout(dstImageLayout),
      regionCount, pRegions);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBlitImage(VkCommandBuffer commandBuffer,
                     VkImage srcImage, VkImageLayout srcImageLayout,
                     VkImage dstImage, VkImageLayout dstImageLayout,
                     uint32_t regionCount, const VkImageBlit *pRegions,
                     VkFilter filter)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->device->dispatch_table.CmdBlitImage(
      cb->dispatch_handle,
      srcImage, maleoon_sanitize_image_layout(srcImageLayout),
      dstImage, maleoon_sanitize_image_layout(dstImageLayout),
      regionCount, pRegions, filter);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdResolveImage(VkCommandBuffer commandBuffer,
                        VkImage srcImage, VkImageLayout srcImageLayout,
                        VkImage dstImage, VkImageLayout dstImageLayout,
                        uint32_t regionCount, const VkImageResolve *pRegions)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->device->dispatch_table.CmdResolveImage(
      cb->dispatch_handle,
      srcImage, maleoon_sanitize_image_layout(srcImageLayout),
      dstImage, maleoon_sanitize_image_layout(dstImageLayout),
      regionCount, pRegions);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdCopyImageToBuffer(VkCommandBuffer commandBuffer,
                             VkImage srcImage, VkImageLayout srcImageLayout,
                             VkBuffer dstBuffer, uint32_t regionCount,
                             const VkBufferImageCopy *pRegions)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->device->dispatch_table.CmdCopyImageToBuffer(
      cb->dispatch_handle,
      srcImage, maleoon_sanitize_image_layout(srcImageLayout),
      dstBuffer, regionCount, pRegions);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdClearColorImage(VkCommandBuffer commandBuffer,
                           VkImage image, VkImageLayout imageLayout,
                           const VkClearColorValue *pColor,
                           uint32_t rangeCount, const VkImageSubresourceRange *pRanges)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->device->dispatch_table.CmdClearColorImage(
      cb->dispatch_handle, image, maleoon_sanitize_image_layout(imageLayout),
      pColor, rangeCount, pRanges);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdClearDepthStencilImage(VkCommandBuffer commandBuffer,
                                  VkImage image, VkImageLayout imageLayout,
                                  const VkClearDepthStencilValue *pDepthStencil,
                                  uint32_t rangeCount, const VkImageSubresourceRange *pRanges)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->device->dispatch_table.CmdClearDepthStencilImage(
      cb->dispatch_handle, image, maleoon_sanitize_image_layout(imageLayout),
      pDepthStencil, rangeCount, pRanges);
}

/* ---------------- VK_KHR_copy_commands2 & VK_KHR_maintenance4 ---------------- */
VKAPI_ATTR void VKAPI_CALL
maleoon_CmdCopyBuffer2(VkCommandBuffer commandBuffer, const VkCopyBufferInfo2 *pInfo)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   uint32_t n = pInfo->regionCount;
   VkBufferCopy stack_r[8] = {0};
   VkBufferCopy *r = n <= 8 ? stack_r : calloc(n, sizeof(*r));
   for (uint32_t i = 0; i < n; i++) {
      r[i] = (VkBufferCopy){
         .srcOffset = pInfo->pRegions[i].srcOffset,
         .dstOffset = pInfo->pRegions[i].dstOffset,
         .size = pInfo->pRegions[i].size,
      };
   }
   cb->device->dispatch_table.CmdCopyBuffer(cb->dispatch_handle,
                                            pInfo->srcBuffer, pInfo->dstBuffer, n, r);
   if (r != stack_r) free(r);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdCopyImage2(VkCommandBuffer commandBuffer, const VkCopyImageInfo2 *pInfo)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   uint32_t n = pInfo->regionCount;
   VkImageCopy stack_r[8] = {0};
   VkImageCopy *r = n <= 8 ? stack_r : calloc(n, sizeof(*r));
   for (uint32_t i = 0; i < n; i++) {
      r[i] = (VkImageCopy){
         .srcSubresource = pInfo->pRegions[i].srcSubresource,
         .srcOffset = pInfo->pRegions[i].srcOffset,
         .dstSubresource = pInfo->pRegions[i].dstSubresource,
         .dstOffset = pInfo->pRegions[i].dstOffset,
         .extent = pInfo->pRegions[i].extent,
      };
   }
   cb->device->dispatch_table.CmdCopyImage(cb->dispatch_handle,
                                           pInfo->srcImage, maleoon_sanitize_image_layout(pInfo->srcImageLayout),
                                           pInfo->dstImage, maleoon_sanitize_image_layout(pInfo->dstImageLayout), n, r);
   if (r != stack_r) free(r);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBlitImage2(VkCommandBuffer commandBuffer, const VkBlitImageInfo2 *pInfo)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   uint32_t n = pInfo->regionCount;
   VkImageBlit stack_r[8] = {0};
   VkImageBlit *r = n <= 8 ? stack_r : calloc(n, sizeof(*r));
   for (uint32_t i = 0; i < n; i++) {
      r[i] = (VkImageBlit){
         .srcSubresource = pInfo->pRegions[i].srcSubresource,
         .srcOffsets = { pInfo->pRegions[i].srcOffsets[0], pInfo->pRegions[i].srcOffsets[1] },
         .dstSubresource = pInfo->pRegions[i].dstSubresource,
         .dstOffsets = { pInfo->pRegions[i].dstOffsets[0], pInfo->pRegions[i].dstOffsets[1] },
      };
   }
   cb->device->dispatch_table.CmdBlitImage(cb->dispatch_handle,
                                           pInfo->srcImage, maleoon_sanitize_image_layout(pInfo->srcImageLayout),
                                           pInfo->dstImage, maleoon_sanitize_image_layout(pInfo->dstImageLayout),
                                           n, r, pInfo->filter);
   if (r != stack_r) free(r);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdResolveImage2(VkCommandBuffer commandBuffer, const VkResolveImageInfo2 *pInfo)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   uint32_t n = pInfo->regionCount;
   VkImageResolve stack_r[8] = {0};
   VkImageResolve *r = n <= 8 ? stack_r : calloc(n, sizeof(*r));
   for (uint32_t i = 0; i < n; i++) {
      r[i] = (VkImageResolve){
         .srcSubresource = pInfo->pRegions[i].srcSubresource,
         .srcOffset = pInfo->pRegions[i].srcOffset,
         .dstSubresource = pInfo->pRegions[i].dstSubresource,
         .dstOffset = pInfo->pRegions[i].dstOffset,
         .extent = pInfo->pRegions[i].extent,
      };
   }
   cb->device->dispatch_table.CmdResolveImage(cb->dispatch_handle,
                                              pInfo->srcImage, maleoon_sanitize_image_layout(pInfo->srcImageLayout),
                                              pInfo->dstImage, maleoon_sanitize_image_layout(pInfo->dstImageLayout), n, r);
   if (r != stack_r) free(r);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdCopyBufferToImage(VkCommandBuffer commandBuffer,
                             VkBuffer srcBuffer,
                             VkImage dstImage,
                             VkImageLayout dstImageLayout,
                             uint32_t regionCount,
                             const VkBufferImageCopy *pRegions)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   dstImageLayout = maleoon_sanitize_image_layout(dstImageLayout);
   if (maleoon_bc_cmd_copy_buffer_to_image(cb, srcBuffer, dstImage, dstImageLayout,
                                           regionCount, pRegions))
      return;
   cb->device->dispatch_table.CmdCopyBufferToImage(cb->dispatch_handle,
                                                   srcBuffer, dstImage, dstImageLayout,
                                                   regionCount, pRegions);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdCopyBufferToImage2(VkCommandBuffer commandBuffer, const VkCopyBufferToImageInfo2 *pInfo)
{
   uint32_t n = pInfo->regionCount;
   VkBufferImageCopy stack_r[8] = {0};
   VkBufferImageCopy *r = n <= 8 ? stack_r : calloc(n, sizeof(*r));
   for (uint32_t i = 0; i < n; i++) {
      r[i] = (VkBufferImageCopy){
         .bufferOffset = pInfo->pRegions[i].bufferOffset,
         .bufferRowLength = pInfo->pRegions[i].bufferRowLength,
         .bufferImageHeight = pInfo->pRegions[i].bufferImageHeight,
         .imageSubresource = pInfo->pRegions[i].imageSubresource,
         .imageOffset = pInfo->pRegions[i].imageOffset,
         .imageExtent = pInfo->pRegions[i].imageExtent,
      };
   }
   maleoon_CmdCopyBufferToImage(commandBuffer, pInfo->srcBuffer, pInfo->dstImage,
                                pInfo->dstImageLayout, n, r);
   if (r != stack_r) free(r);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdCopyImageToBuffer2(VkCommandBuffer commandBuffer, const VkCopyImageToBufferInfo2 *pInfo)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   uint32_t n = pInfo->regionCount;
   VkBufferImageCopy stack_r[8] = {0};
   VkBufferImageCopy *r = n <= 8 ? stack_r : calloc(n, sizeof(*r));
   for (uint32_t i = 0; i < n; i++) {
      r[i] = (VkBufferImageCopy){
         .bufferOffset = pInfo->pRegions[i].bufferOffset,
         .bufferRowLength = pInfo->pRegions[i].bufferRowLength,
         .bufferImageHeight = pInfo->pRegions[i].bufferImageHeight,
         .imageSubresource = pInfo->pRegions[i].imageSubresource,
         .imageOffset = pInfo->pRegions[i].imageOffset,
         .imageExtent = pInfo->pRegions[i].imageExtent,
      };
   }
   cb->device->dispatch_table.CmdCopyImageToBuffer(cb->dispatch_handle,
                                                   pInfo->srcImage, maleoon_sanitize_image_layout(pInfo->srcImageLayout),
                                                   pInfo->dstBuffer, n, r);
   if (r != stack_r) free(r);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetDeviceBufferMemoryRequirements(VkDevice _device,
                                          const VkDeviceBufferMemoryRequirements *pInfo,
                                          VkMemoryRequirements2 *pMemoryRequirements)
{
   VkBuffer buf = VK_NULL_HANDLE;
   if (maleoon_CreateBuffer(_device, pInfo->pCreateInfo, NULL, &buf) != VK_SUCCESS)
      return;
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   VkBufferMemoryRequirementsInfo2 req = {
      .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_REQUIREMENTS_INFO_2,
      .buffer = buf,
   };
   dev->dispatch_table.GetBufferMemoryRequirements2(dev->dispatch_handle, &req, pMemoryRequirements);
   dev->dispatch_table.DestroyBuffer(dev->dispatch_handle, buf, NULL);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetDeviceImageMemoryRequirements(VkDevice _device,
                                         const VkDeviceImageMemoryRequirements *pInfo,
                                         VkMemoryRequirements2 *pMemoryRequirements)
{
   VkImage img = VK_NULL_HANDLE;
   if (maleoon_CreateImage(_device, pInfo->pCreateInfo, NULL, &img) != VK_SUCCESS)
      return;
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   VkImageMemoryRequirementsInfo2 req = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_REQUIREMENTS_INFO_2,
      .image = img,
   };
   dev->dispatch_table.GetImageMemoryRequirements2(dev->dispatch_handle, &req, pMemoryRequirements);
   maleoon_DestroyImage(_device, img, NULL);
}

/* ---------------- Vulkan 1.4 Core Entrypoints (map_memory2, push_descriptor, maintenance6) ---------------- */
VKAPI_ATTR VkResult VKAPI_CALL
maleoon_MapMemory2(VkDevice _device, const VkMemoryMapInfo *pMemoryMapInfo, void **ppData)
{
   return maleoon_MapMemory(_device, pMemoryMapInfo->memory,
                            pMemoryMapInfo->offset, pMemoryMapInfo->size,
                            pMemoryMapInfo->flags, ppData);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_UnmapMemory2(VkDevice _device, const VkMemoryUnmapInfo *pMemoryUnmapInfo)
{
   maleoon_UnmapMemory(_device, pMemoryUnmapInfo->memory);
   return VK_SUCCESS;
}

static VkDescriptorSetLayout
maleoon_lookup_layout_dsl(struct maleoon_device *dev, VkPipelineLayout layout, uint32_t set)
{
   VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
   simple_mtx_lock(&dev->pipe_mutex);
   struct maleoon_layout_meta *lm =
      _mesa_hash_table_u64_search(dev->layout_map, (uint64_t)(uintptr_t)layout);
   if (lm && set < lm->set_count)
      dsl = lm->sets[set];
   simple_mtx_unlock(&dev->pipe_mutex);
   return dsl;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdPushDescriptorSet(VkCommandBuffer commandBuffer,
                             VkPipelineBindPoint pipelineBindPoint,
                             VkPipelineLayout layout,
                             uint32_t set,
                             uint32_t descriptorWriteCount,
                             const VkWriteDescriptorSet *pDescriptorWrites)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   struct maleoon_device *dev = cb->device;
   VkDescriptorSetLayout dsl = maleoon_lookup_layout_dsl(dev, layout, set);
   if (!dsl)
      return;

   uint32_t bp = (pipelineBindPoint == VK_PIPELINE_BIND_POINT_COMPUTE) ? 1u : 0u;
   struct maleoon_push_state *ps = &cb->push_state[bp];
   if (ps->dsl != dsl || ps->set != set) {
      maleoon_push_state_clear(ps);
      ps->dsl = dsl;
      ps->set = set;
   }

   for (uint32_t i = 0; i < descriptorWriteCount; i++) {
      const VkWriteDescriptorSet *w = &pDescriptorWrites[i];
      if (w->descriptorCount == 0)
         continue;
      int slot_idx = -1;
      for (uint32_t s = 0; s < ps->n_slots; s++) {
         if (ps->slots[s].binding == w->dstBinding &&
             ps->slots[s].array_elem == w->dstArrayElement &&
             ps->slots[s].count == w->descriptorCount) {
            slot_idx = (int)s;
            break;
         }
      }
      if (slot_idx < 0) {
         if (ps->n_slots >= MALEOON_MAX_PUSH_DESCS)
            continue;
         slot_idx = (int)ps->n_slots++;
      } else {
         free(ps->slots[slot_idx].img_info);
         free(ps->slots[slot_idx].buf_info);
         free(ps->slots[slot_idx].texel_views);
         memset(&ps->slots[slot_idx], 0, sizeof(ps->slots[slot_idx]));
      }
      struct maleoon_push_slot *sl = &ps->slots[slot_idx];
      sl->binding = w->dstBinding;
      sl->array_elem = w->dstArrayElement;
      sl->count = w->descriptorCount;
      sl->type = w->descriptorType;
      if ((w->descriptorType == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER ||
           w->descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER ||
           w->descriptorType == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC ||
           w->descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC) && w->pBufferInfo) {
         sl->buf_info = calloc(w->descriptorCount, sizeof(VkDescriptorBufferInfo));
         if (sl->buf_info)
            memcpy(sl->buf_info, w->pBufferInfo, w->descriptorCount * sizeof(VkDescriptorBufferInfo));
      } else if ((w->descriptorType == VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER ||
                  w->descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER) && w->pTexelBufferView) {
         sl->texel_views = calloc(w->descriptorCount, sizeof(VkBufferView));
         if (sl->texel_views)
            memcpy(sl->texel_views, w->pTexelBufferView, w->descriptorCount * sizeof(VkBufferView));
      } else if (w->pImageInfo) {
         sl->img_info = calloc(w->descriptorCount, sizeof(VkDescriptorImageInfo));
         if (sl->img_info)
            memcpy(sl->img_info, w->pImageInfo, w->descriptorCount * sizeof(VkDescriptorImageInfo));
      }
   }

   VkDescriptorSet ds = maleoon_cmd_alloc_push_ds(cb, dsl);
   if (!ds)
      return;

   if (ps->n_slots > 0) {
      VkWriteDescriptorSet writes[MALEOON_MAX_PUSH_DESCS];
      for (uint32_t s = 0; s < ps->n_slots; s++) {
         writes[s] = (VkWriteDescriptorSet){
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = ds,
            .dstBinding = ps->slots[s].binding,
            .dstArrayElement = ps->slots[s].array_elem,
            .descriptorCount = ps->slots[s].count,
            .descriptorType = ps->slots[s].type,
            .pImageInfo = ps->slots[s].img_info,
            .pBufferInfo = ps->slots[s].buf_info,
            .pTexelBufferView = ps->slots[s].texel_views,
         };
      }
      maleoon_UpdateDescriptorSets(maleoon_device_to_handle(dev), ps->n_slots, writes, 0, NULL);
   }

   maleoon_CmdBindDescriptorSets(commandBuffer, pipelineBindPoint, layout, set, 1, &ds, 0, NULL);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdPushDescriptorSetWithTemplate(VkCommandBuffer commandBuffer,
                                         VkDescriptorUpdateTemplate descriptorUpdateTemplate,
                                         VkPipelineLayout layout,
                                         uint32_t set,
                                         const void *pData)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   struct maleoon_device *dev = cb->device;

   VkPipelineBindPoint bind_point = VK_PIPELINE_BIND_POINT_GRAPHICS;
   VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
   simple_mtx_lock(&dev->tmpl_mutex);
   struct maleoon_tmpl_meta *tm =
      _mesa_hash_table_u64_search(dev->tmpl_map, (uint64_t)(uintptr_t)descriptorUpdateTemplate);
   if (tm && tm->is_push) {
      bind_point = tm->push_bind_point;
      dsl = tm->push_dsl;
   }
   if (!dsl) {
      simple_mtx_unlock(&dev->tmpl_mutex);
      dsl = maleoon_lookup_layout_dsl(dev, layout, set);
      if (!dsl)
         return;
      uint32_t bp = (bind_point == VK_PIPELINE_BIND_POINT_COMPUTE) ? 1u : 0u;
      if (cb->push_state[bp].n_slots || cb->push_state[bp].dsl)
         maleoon_push_state_clear(&cb->push_state[bp]);
      VkDescriptorSet ds = maleoon_cmd_alloc_push_ds(cb, dsl);
      if (!ds)
         return;
      maleoon_UpdateDescriptorSetWithTemplate(maleoon_device_to_handle(dev),
                                              ds, descriptorUpdateTemplate, pData);
      maleoon_CmdBindDescriptorSets(commandBuffer, bind_point, layout, set, 1, &ds, 0, NULL);
      return;
   }

   uint32_t bp = (bind_point == VK_PIPELINE_BIND_POINT_COMPUTE) ? 1u : 0u;
   if (cb->push_state[bp].n_slots || cb->push_state[bp].dsl)
      maleoon_push_state_clear(&cb->push_state[bp]);

   VkDescriptorSet ds = maleoon_cmd_alloc_push_ds(cb, dsl);
   if (!ds) {
      simple_mtx_unlock(&dev->tmpl_mutex);
      return;
   }

   maleoon_update_ds_with_tmpl_meta(dev, ds, descriptorUpdateTemplate, tm, pData, true);
   maleoon_CmdBindDescriptorSets(commandBuffer, bind_point, layout, set, 1, &ds, 0, NULL);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBindDescriptorSets2(VkCommandBuffer commandBuffer,
                               const VkBindDescriptorSetsInfo *pBindDescriptorSetsInfo)
{
   VkShaderStageFlags sf = pBindDescriptorSetsInfo->stageFlags;
   if (sf & VK_SHADER_STAGE_COMPUTE_BIT) {
      maleoon_CmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE,
                                    pBindDescriptorSetsInfo->layout,
                                    pBindDescriptorSetsInfo->firstSet,
                                    pBindDescriptorSetsInfo->descriptorSetCount,
                                    pBindDescriptorSetsInfo->pDescriptorSets,
                                    pBindDescriptorSetsInfo->dynamicOffsetCount,
                                    pBindDescriptorSetsInfo->pDynamicOffsets);
   }
   if ((sf & VK_SHADER_STAGE_ALL_GRAPHICS) || !(sf & VK_SHADER_STAGE_COMPUTE_BIT)) {
      maleoon_CmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    pBindDescriptorSetsInfo->layout,
                                    pBindDescriptorSetsInfo->firstSet,
                                    pBindDescriptorSetsInfo->descriptorSetCount,
                                    pBindDescriptorSetsInfo->pDescriptorSets,
                                    pBindDescriptorSetsInfo->dynamicOffsetCount,
                                    pBindDescriptorSetsInfo->pDynamicOffsets);
   }
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdPushConstants2(VkCommandBuffer commandBuffer,
                          const VkPushConstantsInfo *pPushConstantsInfo)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->device->dispatch_table.CmdPushConstants(cb->dispatch_handle,
                                               pPushConstantsInfo->layout,
                                               pPushConstantsInfo->stageFlags,
                                               pPushConstantsInfo->offset,
                                               pPushConstantsInfo->size,
                                               pPushConstantsInfo->pValues);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdPushDescriptorSet2(VkCommandBuffer commandBuffer,
                              const VkPushDescriptorSetInfo *pPushDescriptorSetInfo)
{
   VkShaderStageFlags sf = pPushDescriptorSetInfo->stageFlags;
   if (sf & VK_SHADER_STAGE_COMPUTE_BIT) {
      maleoon_CmdPushDescriptorSet(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE,
                                   pPushDescriptorSetInfo->layout,
                                   pPushDescriptorSetInfo->set,
                                   pPushDescriptorSetInfo->descriptorWriteCount,
                                   pPushDescriptorSetInfo->pDescriptorWrites);
   }
   if ((sf & VK_SHADER_STAGE_ALL_GRAPHICS) || !(sf & VK_SHADER_STAGE_COMPUTE_BIT)) {
      maleoon_CmdPushDescriptorSet(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                   pPushDescriptorSetInfo->layout,
                                   pPushDescriptorSetInfo->set,
                                   pPushDescriptorSetInfo->descriptorWriteCount,
                                   pPushDescriptorSetInfo->pDescriptorWrites);
   }
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdPushDescriptorSetWithTemplate2(
   VkCommandBuffer commandBuffer,
   const VkPushDescriptorSetWithTemplateInfo *pPushDescriptorSetWithTemplateInfo)
{
   maleoon_CmdPushDescriptorSetWithTemplate(
      commandBuffer,
      pPushDescriptorSetWithTemplateInfo->descriptorUpdateTemplate,
      pPushDescriptorSetWithTemplateInfo->layout,
      pPushDescriptorSetWithTemplateInfo->set,
      pPushDescriptorSetWithTemplateInfo->pData);
}

/* Optional Vulkan 1.4 hostImageCopy entrypoints (hostImageCopy = VK_FALSE) */
VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CopyMemoryToImage(VkDevice device, const VkCopyMemoryToImageInfo *pCopyMemoryToImageInfo)
{
   (void)device; (void)pCopyMemoryToImageInfo;
   return VK_ERROR_FEATURE_NOT_PRESENT;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CopyImageToMemory(VkDevice device, const VkCopyImageToMemoryInfo *pCopyImageToMemoryInfo)
{
   (void)device; (void)pCopyImageToMemoryInfo;
   return VK_ERROR_FEATURE_NOT_PRESENT;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CopyImageToImage(VkDevice device, const VkCopyImageToImageInfo *pCopyImageToImageInfo)
{
   (void)device; (void)pCopyImageToImageInfo;
   return VK_ERROR_FEATURE_NOT_PRESENT;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_TransitionImageLayout(VkDevice device, uint32_t transitionCount,
                              const VkHostImageLayoutTransitionInfo *pTransitions)
{
   (void)device; (void)transitionCount; (void)pTransitions;
   return VK_ERROR_FEATURE_NOT_PRESENT;
}

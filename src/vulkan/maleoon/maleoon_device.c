/*
 * Copyright © 2026 charlotte-linux / maleoon910-vkonvk contributors
 * SPDX-License-Identifier: MIT
 */

#include "maleoon_private.h"
#include "maleoon_entrypoints.h"
#include "maleoon_trampolines.h"
#include "vk_common_entrypoints.h"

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
          st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROVOKING_VERTEX_FEATURES_EXT;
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
   simple_mtx_init(&dev->cmd_mutex, mtx_plain);
   list_inithead(&dev->cmd_buffers);
   simple_mtx_init(&dev->state_mutex, mtx_plain);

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
#undef ENSURE_VENDOR_EXT

   /* Temporarily unlink emulated feature structs from pNext (restored immediately after call) */
   VkDeviceCreateInfo vendor_ci = *pCreateInfo;
   vendor_ci.enabledExtensionCount = vendor_ext_count;
   vendor_ci.ppEnabledExtensionNames = vendor_exts;

   struct { VkBaseOutStructure *prev; VkBaseOutStructure *node; } unlinked[16];
   int n_unlinked = 0;
   while (vendor_ci.pNext &&
          is_emulated_device_feature_stype(((const VkBaseInStructure *)vendor_ci.pNext)->sType)) {
      vendor_ci.pNext = ((const VkBaseInStructure *)vendor_ci.pNext)->pNext;
   }
   for (VkBaseOutStructure *cur = (VkBaseOutStructure *)vendor_ci.pNext; cur && cur->pNext; ) {
      if (is_emulated_device_feature_stype(cur->pNext->sType) && n_unlinked < 16) {
         unlinked[n_unlinked].prev = cur;
         unlinked[n_unlinked].node = cur->pNext;
         n_unlinked++;
         cur->pNext = cur->pNext->pNext;
      } else {
         cur = cur->pNext;
      }
   }

   result = pdev->dispatch_table.CreateDevice(pdev->dispatch_handle, &vendor_ci,
                                              NULL, &dev->dispatch_handle);
   for (int i = n_unlinked - 1; i >= 0; i--)
      unlinked[i].prev->pNext = unlinked[i].node;

   if (result != VK_SUCCESS) {
      mesa_loge("maleoon-vkonvk: vendor vkCreateDevice failed: %d", result);
      vk_device_finish(&dev->vk);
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
         if (!dev->graphics_queue)
            dev->graphics_queue = q;
      }
   }

   maleoon_init_dummy_resources(dev);

   *pDevice = maleoon_device_to_handle(dev);
   MLOG("CreateDevice ok (vendor=%p, exts=%u)", (void *)dev->dispatch_handle, vendor_ext_count);
   return VK_SUCCESS;

fail_queues:
   vk_foreach_queue_safe(iter, &dev->vk) {
      struct maleoon_queue *q = (struct maleoon_queue *)iter;
      vk_queue_finish(&q->vk);
      vk_free(&dev->vk.alloc, q);
   }
   dev->dispatch_table.DestroyDevice(dev->dispatch_handle, NULL);
   vk_device_finish(&dev->vk);
   simple_mtx_destroy(&dev->state_mutex);
   simple_mtx_destroy(&dev->cmd_mutex);
   vk_free2(&pdev->instance->vk.alloc, pAllocator, dev);
   return vk_error(pdev, result);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyDevice(VkDevice _device, const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (!dev)
      return;

   VkDevice vdev = dev->dispatch_handle;

   for (uint32_t i = 0; i < dev->n_fbs; i++)
      if (dev->fbs[i].fb) dev->dispatch_table.DestroyFramebuffer(vdev, dev->fbs[i].fb, NULL);
   for (uint32_t i = 0; i < dev->n_rps; i++)
      if (dev->rps[i].rp) dev->dispatch_table.DestroyRenderPass(vdev, dev->rps[i].rp, NULL);
   for (int i = 0; i < MALEOON_MAX_TMPLS; i++) {
      free(dev->tmpls[i].entries);
      dev->tmpls[i].entries = NULL;
   }

   if (dev->dummy_sampler) dev->dispatch_table.DestroySampler(vdev, dev->dummy_sampler, NULL);
   if (dev->dummy_img_view) dev->dispatch_table.DestroyImageView(vdev, dev->dummy_img_view, NULL);
   if (dev->dummy_img) dev->dispatch_table.DestroyImage(vdev, dev->dummy_img, NULL);
   if (dev->dummy_img_mem) dev->dispatch_table.FreeMemory(vdev, dev->dummy_img_mem, NULL);
   if (dev->dummy_buf_view) dev->dispatch_table.DestroyBufferView(vdev, dev->dummy_buf_view, NULL);
   if (dev->dummy_buf) dev->dispatch_table.DestroyBuffer(vdev, dev->dummy_buf, NULL);
   if (dev->dummy_buf_mem) dev->dispatch_table.FreeMemory(vdev, dev->dummy_buf_mem, NULL);

   list_for_each_entry_safe(struct maleoon_cmd_buffer, cmd, &dev->cmd_buffers, link) {
      list_del(&cmd->link);
      vk_object_free(&dev->vk, &dev->vk.alloc, cmd);
   }

   vk_foreach_queue_safe(iter, &dev->vk) {
      struct maleoon_queue *q = (struct maleoon_queue *)iter;
      vk_queue_finish(&q->vk);
      vk_free(&dev->vk.alloc, q);
   }

   if (dev->dispatch_handle && dev->dispatch_table.DestroyDevice)
      dev->dispatch_table.DestroyDevice(dev->dispatch_handle, NULL);

   vk_device_finish(&dev->vk);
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
         list_del(&cb->link);
         vk_object_free(&dev->vk, &dev->vk.alloc, cb);
      }
   }
   simple_mtx_unlock(&dev->cmd_mutex);

   dev->dispatch_table.DestroyCommandPool(dev->dispatch_handle, commandPool, NULL);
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

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_QueueSubmit(VkQueue _queue, uint32_t submitCount,
                    const VkSubmitInfo *pSubmits, VkFence fence)
{
   VK_FROM_HANDLE(maleoon_queue, q, _queue);
   if (submitCount == 0)
      return q->device->dispatch_table.QueueSubmit(q->dispatch_handle, 0, NULL, fence);

   VkSubmitInfo *subs = calloc(submitCount, sizeof(VkSubmitInfo));
   uint32_t total_cbs = 0;
   for (uint32_t i = 0; i < submitCount; i++)
      total_cbs += pSubmits[i].commandBufferCount;

   VkCommandBuffer *cbs = total_cbs ? calloc(total_cbs, sizeof(VkCommandBuffer)) : NULL;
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

   VkResult r = q->device->dispatch_table.QueueSubmit(q->dispatch_handle,
                                                      submitCount, subs, fence);
   free(cbs);
   free(subs);
   return r;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_QueueSubmit2(VkQueue _queue, uint32_t submitCount,
                     const VkSubmitInfo2 *pSubmits, VkFence fence)
{
   VK_FROM_HANDLE(maleoon_queue, q, _queue);
   PFN_vkQueueSubmit2 fn = q->device->dispatch_table.QueueSubmit2;
   if (!fn)
      return VK_ERROR_EXTENSION_NOT_PRESENT;
   if (submitCount == 0)
      return fn(q->dispatch_handle, 0, NULL, fence);

   VkSubmitInfo2 *subs = calloc(submitCount, sizeof(VkSubmitInfo2));
   uint32_t total_cbs = 0;
   for (uint32_t i = 0; i < submitCount; i++)
      total_cbs += pSubmits[i].commandBufferInfoCount;

   VkCommandBufferSubmitInfo *cbis =
      total_cbs ? calloc(total_cbs, sizeof(VkCommandBufferSubmitInfo)) : NULL;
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

   VkResult r = fn(q->dispatch_handle, submitCount, subs, fence);
   free(cbis);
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
      VkSubmitInfo si = {
         .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
         .signalSemaphoreCount = pAcquireInfo->semaphore ? 1 : 0,
         .pSignalSemaphores = pAcquireInfo->semaphore ? &pAcquireInfo->semaphore : NULL,
      };
      VkResult sr = dev->dispatch_table.QueueSubmit(
         dev->graphics_queue->dispatch_handle, 1, &si, pAcquireInfo->fence);
      if (sr != VK_SUCCESS)
         return sr;
   }
   return r;
}

/* ---------------- DMA-BUF / Modifier / WSI Image & Memory ---------------- */
VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateImage(VkDevice _device, const VkImageCreateInfo *pCreateInfo,
                    const VkAllocationCallbacks *pAllocator, VkImage *pImage)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   VkImageCreateInfo ci = *pCreateInfo;
   VkExternalMemoryImageCreateInfo emi = {0};
   bool need_rewrite = (ci.tiling == VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT);

   for (const VkBaseInStructure *n = (const VkBaseInStructure *)ci.pNext; n; n = n->pNext) {
      if (n->sType == VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO ||
          n->sType == VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_LIST_CREATE_INFO_EXT ||
          n->sType == VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_EXPLICIT_CREATE_INFO_EXT ||
          n->sType == VK_STRUCTURE_TYPE_WSI_IMAGE_CREATE_INFO_MESA ||
          n->sType == VK_STRUCTURE_TYPE_IMAGE_SWAPCHAIN_CREATE_INFO_KHR) {
         need_rewrite = true;
      }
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
             n->sType == VK_STRUCTURE_TYPE_IMAGE_SWAPCHAIN_CREATE_INFO_KHR)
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
      ci.pNext = head;
      r = dev->dispatch_table.CreateImage(dev->dispatch_handle, &ci, NULL, pImage);
   }

   if (r == VK_SUCCESS && pImage && *pImage) {
      simple_mtx_lock(&dev->state_mutex);
      for (int i = 0; i < MALEOON_MAX_IMGS; i++) {
         if (!dev->imgs[i].img) {
            dev->imgs[i].img = *pImage;
            dev->imgs[i].format = pCreateInfo->format;
            dev->imgs[i].samples = pCreateInfo->samples ? pCreateInfo->samples : VK_SAMPLE_COUNT_1_BIT;
            dev->imgs[i].width = pCreateInfo->extent.width;
            dev->imgs[i].height = pCreateInfo->extent.height;
            break;
         }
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
      simple_mtx_lock(&dev->state_mutex);
      for (int i = 0; i < MALEOON_MAX_IMGS; i++) {
         if (dev->imgs[i].img == image) {
            dev->imgs[i].img = VK_NULL_HANDLE;
            break;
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
   VkResult r = dev->dispatch_table.CreateImageView(dev->dispatch_handle, pCreateInfo, NULL, pView);
   if (r == VK_SUCCESS && pView && *pView) {
      simple_mtx_lock(&dev->state_mutex);
      VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
      uint32_t w = 1, h = 1;
      for (int i = 0; i < MALEOON_MAX_IMGS; i++) {
         if (dev->imgs[i].img == pCreateInfo->image) {
            samples = dev->imgs[i].samples;
            w = dev->imgs[i].width >> pCreateInfo->subresourceRange.baseMipLevel;
            h = dev->imgs[i].height >> pCreateInfo->subresourceRange.baseMipLevel;
            if (!w) w = 1;
            if (!h) h = 1;
            break;
         }
      }
      for (int i = 0; i < MALEOON_MAX_VIEWS; i++) {
         if (!dev->views[i].view) {
            dev->views[i].view = *pView;
            dev->views[i].img = pCreateInfo->image;
            dev->views[i].format = pCreateInfo->format;
            dev->views[i].samples = samples;
            dev->views[i].width = w;
            dev->views[i].height = h;
            break;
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
      simple_mtx_lock(&dev->state_mutex);
      for (int i = 0; i < MALEOON_MAX_VIEWS; i++) {
         if (dev->views[i].view == imageView) {
            dev->views[i].view = VK_NULL_HANDLE;
            break;
         }
      }
      for (uint32_t i = 0; i < dev->n_fbs; ) {
         bool hit = false;
         for (uint32_t j = 0; j < dev->fbs[i].n_att; j++) {
            if (dev->fbs[i].views[j] == imageView) {
               hit = true;
               break;
            }
         }
         if (hit) {
            if (dev->fbs[i].fb)
               dev->dispatch_table.DestroyFramebuffer(dev->dispatch_handle, dev->fbs[i].fb, NULL);
            dev->fbs[i] = dev->fbs[--dev->n_fbs];
         } else {
            i++;
         }
      }
      simple_mtx_unlock(&dev->state_mutex);
   }
   dev->dispatch_table.DestroyImageView(dev->dispatch_handle, imageView, NULL);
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

   if (!need)
      return dev->dispatch_table.CreateBuffer(dev->dispatch_handle, pCreateInfo, NULL, pBuffer);

   if (has_emb) {
      emb.handleTypes = maleoon_translate_handle_types(emb.handleTypes);
      emb.pNext = NULL;
      ci.pNext = &emb;
   } else {
      ci.pNext = NULL;
   }
   return dev->dispatch_table.CreateBuffer(dev->dispatch_handle, &ci, NULL, pBuffer);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_AllocateMemory(VkDevice _device, const VkMemoryAllocateInfo *pAllocateInfo,
                       const VkAllocationCallbacks *pAllocator, VkDeviceMemory *pMemory)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   bool need = false;

   for (const VkBaseInStructure *n = (const VkBaseInStructure *)pAllocateInfo->pNext; n; n = n->pNext) {
      if (n->sType == VK_STRUCTURE_TYPE_WSI_MEMORY_ALLOCATE_INFO_MESA) {
         need = true;
      } else if (n->sType == VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO) {
         if (((const VkExportMemoryAllocateInfo *)n)->handleTypes &
             VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT)
            need = true;
      } else if (n->sType == VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR) {
         if (((const VkImportMemoryFdInfoKHR *)n)->handleType ==
             VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT)
            need = true;
      }
   }
   if (!need)
      return dev->dispatch_table.AllocateMemory(dev->dispatch_handle, pAllocateInfo, NULL, pMemory);

   VkMemoryAllocateInfo ai = *pAllocateInfo;
   struct { uint8_t buf[64]; } copies[8];
   int ncopies = 0;
   const void *head = NULL;
   VkBaseOutStructure **tail = (VkBaseOutStructure **)&head;

   for (const VkBaseInStructure *n = (const VkBaseInStructure *)pAllocateInfo->pNext; n; n = n->pNext) {
      if (n->sType == VK_STRUCTURE_TYPE_WSI_MEMORY_ALLOCATE_INFO_MESA)
         continue;
      if (ncopies >= 8)
         break;
      memcpy(copies[ncopies].buf, n, 48);
      VkBaseOutStructure *c = (VkBaseOutStructure *)copies[ncopies].buf;
      c->pNext = NULL;
      if (c->sType == VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO) {
         ((VkExportMemoryAllocateInfo *)c)->handleTypes =
            maleoon_translate_handle_types(((VkExportMemoryAllocateInfo *)c)->handleTypes);
      } else if (c->sType == VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR) {
         ((VkImportMemoryFdInfoKHR *)c)->handleType =
            maleoon_translate_handle_types(((VkImportMemoryFdInfoKHR *)c)->handleType);
      }
      *tail = c;
      tail = &c->pNext;
      ncopies++;
   }
   ai.pNext = head;
   return dev->dispatch_table.AllocateMemory(dev->dispatch_handle, &ai, NULL, pMemory);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_GetMemoryFdKHR(VkDevice _device, const VkMemoryGetFdInfoKHR *pGetFdInfo, int *pFd)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   VkMemoryGetFdInfoKHR info = *pGetFdInfo;
   info.handleType = maleoon_translate_handle_types(info.handleType);
   return dev->dispatch_table.GetMemoryFdKHR(dev->dispatch_handle, &info, pFd);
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

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateDescriptorUpdateTemplate(
   VkDevice _device,
   const VkDescriptorUpdateTemplateCreateInfo *pCreateInfo,
   const VkAllocationCallbacks *pAllocator,
   VkDescriptorUpdateTemplate *pDescriptorUpdateTemplate)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   VkResult r = dev->dispatch_table.CreateDescriptorUpdateTemplate(
      dev->dispatch_handle, pCreateInfo, NULL, pDescriptorUpdateTemplate);
   if (r == VK_SUCCESS && pDescriptorUpdateTemplate && *pDescriptorUpdateTemplate &&
       pCreateInfo->descriptorUpdateEntryCount) {
      size_t max_b = 0;
      for (uint32_t i = 0; i < pCreateInfo->descriptorUpdateEntryCount; i++) {
         const VkDescriptorUpdateTemplateEntry *e = &pCreateInfo->pDescriptorUpdateEntries[i];
         size_t elem = (e->descriptorType == VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER ||
                        e->descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER)
                          ? sizeof(VkBufferView)
                          : sizeof(VkDescriptorImageInfo);
         size_t stride = e->stride ? e->stride : elem;
         size_t end = e->offset + (size_t)(e->descriptorCount > 0 ? e->descriptorCount - 1 : 0) * stride + elem;
         if (end > max_b)
            max_b = end;
      }
      simple_mtx_lock(&dev->state_mutex);
      for (int i = 0; i < MALEOON_MAX_TMPLS; i++) {
         if (!dev->tmpls[i].tmpl) {
            dev->tmpls[i].tmpl = *pDescriptorUpdateTemplate;
            dev->tmpls[i].count = pCreateInfo->descriptorUpdateEntryCount;
            dev->tmpls[i].entries = calloc(pCreateInfo->descriptorUpdateEntryCount,
                                           sizeof(VkDescriptorUpdateTemplateEntry));
            memcpy(dev->tmpls[i].entries, pCreateInfo->pDescriptorUpdateEntries,
                   pCreateInfo->descriptorUpdateEntryCount * sizeof(VkDescriptorUpdateTemplateEntry));
            dev->tmpls[i].max_bytes = max_b;
            break;
         }
      }
      simple_mtx_unlock(&dev->state_mutex);
   }
   return r;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyDescriptorUpdateTemplate(VkDevice _device,
                                        VkDescriptorUpdateTemplate descriptorUpdateTemplate,
                                        const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (descriptorUpdateTemplate) {
      simple_mtx_lock(&dev->state_mutex);
      for (int i = 0; i < MALEOON_MAX_TMPLS; i++) {
         if (dev->tmpls[i].tmpl == descriptorUpdateTemplate) {
            dev->tmpls[i].tmpl = VK_NULL_HANDLE;
            free(dev->tmpls[i].entries);
            dev->tmpls[i].entries = NULL;
            break;
         }
      }
      simple_mtx_unlock(&dev->state_mutex);
   }
   dev->dispatch_table.DestroyDescriptorUpdateTemplate(dev->dispatch_handle,
                                                       descriptorUpdateTemplate, NULL);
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

   simple_mtx_lock(&dev->state_mutex);
   struct maleoon_tmpl_meta *m = NULL;
   for (int i = 0; i < MALEOON_MAX_TMPLS; i++) {
      if (dev->tmpls[i].tmpl == descriptorUpdateTemplate) {
         m = &dev->tmpls[i];
         break;
      }
   }
   if (!m || !m->max_bytes) {
      simple_mtx_unlock(&dev->state_mutex);
      dev->dispatch_table.UpdateDescriptorSetWithTemplate(
         dev->dispatch_handle, descriptorSet, descriptorUpdateTemplate, pData);
      return;
   }

   uint8_t *copy = malloc(m->max_bytes);
   memcpy(copy, pData, m->max_bytes);
   for (uint32_t i = 0; i < m->count; i++) {
      const VkDescriptorUpdateTemplateEntry *e = &m->entries[i];
      VkDescriptorType dt = e->descriptorType;
      size_t stride = e->stride ? e->stride :
         ((dt == VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER ||
           dt == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER)
             ? sizeof(VkBufferView)
             : sizeof(VkDescriptorImageInfo));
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
         } else if (dt == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER ||
                    dt == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE ||
                    dt == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE ||
                    dt == VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT) {
            VkDescriptorImageInfo *ii = (VkDescriptorImageInfo *)p;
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
   simple_mtx_unlock(&dev->state_mutex);

   dev->dispatch_table.UpdateDescriptorSetWithTemplate(
      dev->dispatch_handle, descriptorSet, descriptorUpdateTemplate, copy);
   free(copy);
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
                                           pInfo->srcImage, pInfo->srcImageLayout,
                                           pInfo->dstImage, pInfo->dstImageLayout, n, r);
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
                                           pInfo->srcImage, pInfo->srcImageLayout,
                                           pInfo->dstImage, pInfo->dstImageLayout,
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
                                              pInfo->srcImage, pInfo->srcImageLayout,
                                              pInfo->dstImage, pInfo->dstImageLayout, n, r);
   if (r != stack_r) free(r);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdCopyBufferToImage2(VkCommandBuffer commandBuffer, const VkCopyBufferToImageInfo2 *pInfo)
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
   cb->device->dispatch_table.CmdCopyBufferToImage(cb->dispatch_handle,
                                                   pInfo->srcBuffer, pInfo->dstImage,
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
                                                   pInfo->srcImage, pInfo->srcImageLayout,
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

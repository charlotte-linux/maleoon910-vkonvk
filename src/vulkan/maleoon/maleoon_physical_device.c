/*
 * Copyright © 2026 charlotte-linux / maleoon910-vkonvk contributors
 * SPDX-License-Identifier: MIT
 */

#include <sys/stat.h>
#include <sys/sysmacros.h>

#include "maleoon_private.h"
#include "maleoon_spirv.h"
#include "maleoon_entrypoints.h"
#include "maleoon_trampolines.h"
#include "vk_common_entrypoints.h"

/* Extensions provided by Mesa vk_wsi / maleoon-vkonvk (never passed to libhvgr.so) */
const struct vk_device_extension_table maleoon_emulated_device_extensions = {
   .KHR_swapchain = true,
   .KHR_swapchain_mutable_format = true,
   .KHR_incremental_present = true,
   .EXT_physical_device_drm = true,
   .EXT_external_memory_dma_buf = true,
   .EXT_image_drm_format_modifier = true,
   .KHR_dynamic_rendering = true,
   .EXT_robustness2 = true,
   .KHR_maintenance4 = true,
   .KHR_maintenance5 = true,
   .KHR_copy_commands2 = true,
   .EXT_provoking_vertex = true,
   .EXT_custom_border_color = true,
   .EXT_line_rasterization = true,
   .EXT_depth_clip_enable = true,
   .EXT_primitive_topology_list_restart = true,
   .EXT_vertex_attribute_divisor = true,
   .KHR_vertex_attribute_divisor = true,
   .EXT_transform_feedback = true,
   .KHR_dynamic_rendering_local_read = true,
   .EXT_image_robustness = true,
   .EXT_extended_dynamic_state = true,
   .EXT_extended_dynamic_state2 = true,
   .EXT_private_data = true,
   .KHR_format_feature_flags2 = true,
   .EXT_pipeline_creation_cache_control = true,
   .EXT_pipeline_creation_feedback = true,
   .EXT_subgroup_size_control = true,
   .EXT_texel_buffer_alignment = true,
   .EXT_tooling_info = true,
   .KHR_shader_non_semantic_info = true,
   .EXT_attachment_feedback_loop_layout = true,
   .EXT_non_seamless_cube_map = true,
   /* Vulkan 1.4 core promoted extensions */
   .KHR_index_type_uint8 = true,
   .KHR_global_priority = true,
   .KHR_line_rasterization = true,
   .KHR_load_store_op_none = true,
   .EXT_load_store_op_none = true,
   .KHR_map_memory2 = true,
   .KHR_maintenance6 = true,
   .KHR_push_descriptor = true,
   .KHR_shader_expect_assume = true,
   .KHR_shader_float_controls2 = true,
   .KHR_shader_subgroup_rotate = true,
};

/* Vendor extensions intentionally hidden (broken or unsupported under Zink/WSI) */
const struct vk_device_extension_table maleoon_filtered_device_extensions = {
   .KHR_vulkan_memory_model = true,
   .KHR_swapchain = true,
   .EXT_hdr_metadata = true,
   .GOOGLE_display_timing = true,
};

static bool
enable_gs_feature(const struct maleoon_physical_device *pdev)
{
   (void)pdev;
   const char *dis = getenv("MALEOON_DISABLE_GS");
   return !(dis && dis[0] && dis[0] != '0');
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
maleoon_wsi_proc_addr(VkPhysicalDevice physicalDevice, const char *pName)
{
   VK_FROM_HANDLE(vk_physical_device, pdevice, physicalDevice);
   return vk_instance_get_proc_addr_unchecked(pdevice->instance, pName);
}

static VkResult
maleoon_setup_device_extensions(struct maleoon_physical_device *pdev)
{
   uint32_t count = 0;
   VkResult r = pdev->dispatch_table.EnumerateDeviceExtensionProperties(
      pdev->dispatch_handle, NULL, &count, NULL);
   if (r != VK_SUCCESS)
      return r;

   VkExtensionProperties *props =
      vk_zalloc(&pdev->instance->vk.alloc, sizeof(*props) * (count + 1), 8,
                VK_SYSTEM_ALLOCATION_SCOPE_COMMAND);
   if (!props)
      return VK_ERROR_OUT_OF_HOST_MEMORY;

   r = pdev->dispatch_table.EnumerateDeviceExtensionProperties(
      pdev->dispatch_handle, NULL, &count, props);
   if (r != VK_SUCCESS && r != VK_INCOMPLETE) {
      vk_free(&pdev->instance->vk.alloc, props);
      return r;
   }

   pdev->vk.supported_extensions = maleoon_emulated_device_extensions;
   memset(&pdev->base_supported_extensions, 0, sizeof(pdev->base_supported_extensions));

   for (uint32_t i = 0; i < count; i++) {
      for (uint32_t idx = 0; idx < VK_DEVICE_EXTENSION_COUNT; idx++) {
         if (strcmp(vk_device_extensions[idx].extensionName, props[i].extensionName) == 0) {
            pdev->base_supported_extensions.extensions[idx] = true;
            if (!maleoon_filtered_device_extensions.extensions[idx])
               pdev->vk.supported_extensions.extensions[idx] = true;
            break;
         }
      }
   }

   vk_free(&pdev->instance->vk.alloc, props);
   return VK_SUCCESS;
}

VkResult
maleoon_enumerate_physical_devices(struct vk_instance *_instance)
{
   struct maleoon_instance *instance = (struct maleoon_instance *)_instance;
   VkPhysicalDevice vendor_pdevs[8];
   uint32_t count = ARRAY_SIZE(vendor_pdevs);

   VkResult result = instance->dispatch_table.EnumeratePhysicalDevices(
      instance->dispatch_handle, &count, vendor_pdevs);
   if (result != VK_SUCCESS && result != VK_INCOMPLETE)
      return result;

   for (uint32_t i = 0; i < count; i++) {
      struct maleoon_physical_device *pdev =
         vk_zalloc(&_instance->alloc, sizeof(*pdev), 8,
                   VK_SYSTEM_ALLOCATION_SCOPE_INSTANCE);
      if (!pdev)
         return VK_ERROR_OUT_OF_HOST_MEMORY;

      struct vk_physical_device_dispatch_table dispatch_table;
      vk_physical_device_dispatch_table_from_entrypoints(
         &dispatch_table, &maleoon_physical_device_entrypoints, true);
      vk_physical_device_dispatch_table_from_entrypoints(
         &dispatch_table, &wsi_physical_device_entrypoints, false);
      vk_physical_device_dispatch_table_from_entrypoints(
         &dispatch_table, &maleoon_physical_device_trampolines, false);

      result = vk_physical_device_init(&pdev->vk, &instance->vk,
                                       NULL, NULL, NULL,
                                       &dispatch_table);
      if (result != VK_SUCCESS) {
         vk_free(&_instance->alloc, pdev);
         return result;
      }

      pdev->instance = instance;
      pdev->dispatch_handle = vendor_pdevs[i];

      vk_physical_device_dispatch_table_load(&pdev->dispatch_table,
                                             maleoon_vendor_gipa(),
                                             instance->dispatch_handle);

      result = maleoon_setup_device_extensions(pdev);
      if (result != VK_SUCCESS) {
         vk_physical_device_finish(&pdev->vk);
         vk_free(&_instance->alloc, pdev);
         return result;
      }

      VkPhysicalDeviceProperties props = {0};
      pdev->dispatch_table.GetPhysicalDeviceProperties(pdev->dispatch_handle, &props);
      pdev->api_version = VK_MAKE_API_VERSION(0, 1, 4, 304);
      if (props.apiVersion > pdev->api_version)
         pdev->api_version = props.apiVersion;
      pdev->dispatch_table.GetPhysicalDeviceMemoryProperties(
         pdev->dispatch_handle, &pdev->memory_properties);

      result = wsi_device_init(&pdev->wsi_device,
                               maleoon_physical_device_to_handle(pdev),
                               maleoon_wsi_proc_addr,
                               &_instance->alloc,
                               -1, NULL,
                               &(struct wsi_device_options){ .sw_device = false });
      if (result != VK_SUCCESS) {
         vk_physical_device_finish(&pdev->vk);
         vk_free(&_instance->alloc, pdev);
         return result;
      }

      pdev->wsi_device.supports_modifiers = true;
      pdev->wsi_device.wants_linear = true;
      pdev->wsi_device.supports_scanout = true;
      /* Default WSI presentation to FIFO (VSync + wp_fifo_v1 on Wayland) unless
       * the caller explicitly sets MESA_VK_WSI_PRESENT_MODE.
       *
       * The proprietary hvgr kernel driver does not automatically attach
       * dma_resv read fences onto imported DMA-BUFs during vkQueueSubmit. Under
       * MAILBOX (which Zink Kopper selects for eglSwapInterval(0), e.g. Firefox
       * on Wayland), superseding frames trigger early wl_buffer.release before
       * the compositor's GPU batch reads the buffer, causing block/frame
       * flicker. FIFO activates wp_fifo_v1 barriers so buffers are latched in
       * strict VSync order without hiding MAILBOX from present mode queries. */
      if (pdev->wsi_device.override_present_mode == VK_PRESENT_MODE_MAX_ENUM_KHR)
         pdev->wsi_device.override_present_mode = VK_PRESENT_MODE_FIFO_KHR;
      pdev->vk.wsi_device = &pdev->wsi_device;

      list_addtail(&pdev->vk.link, &_instance->physical_devices.list);
      MLOG("Enumerated physical device #%u: %s (api=0x%x)", i, props.deviceName, pdev->api_version);
   }

   return VK_SUCCESS;
}

void
maleoon_destroy_physical_device(struct vk_physical_device *_pdevice)
{
   struct maleoon_physical_device *pdev = (struct maleoon_physical_device *)_pdevice;
   wsi_device_finish(&pdev->wsi_device, &pdev->instance->vk.alloc);
   vk_physical_device_finish(&pdev->vk);
   vk_free(&pdev->instance->vk.alloc, pdev);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_EnumerateDeviceExtensionProperties(VkPhysicalDevice physicalDevice,
                                           const char *pLayerName,
                                           uint32_t *pPropertyCount,
                                           VkExtensionProperties *pProperties)
{
   return vk_common_EnumerateDeviceExtensionProperties(physicalDevice,
                                                       pLayerName,
                                                       pPropertyCount,
                                                       pProperties);
}

static void
maleoon_patch_properties(const struct maleoon_physical_device *pdev,
                         VkPhysicalDeviceProperties *props)
{
   props->apiVersion = pdev->api_version;
   snprintf(props->deviceName, sizeof(props->deviceName),
            "Maleoon 910 (vkonvk)");
   /* Reserve 1 descriptor set (set 5) for TBDR subpassInput and 16 bytes
    * of push constants [240..255] for VS-BDA divisor/XFB aux metadata. */
   if (props->limits.maxBoundDescriptorSets > MALEOON_APP_MAX_BOUND_SETS)
      props->limits.maxBoundDescriptorSets = MALEOON_APP_MAX_BOUND_SETS;
   if (props->limits.maxPushConstantsSize > MALEOON_APP_MAX_PUSH_CONST_SIZE)
      props->limits.maxPushConstantsSize = MALEOON_APP_MAX_PUSH_CONST_SIZE;
   /* TBDR subpassInput dualSrcBlend supports attachment 0 */
   if (props->limits.maxFragmentDualSrcAttachments < 1)
      props->limits.maxFragmentDualSrcAttachments = 1;
   /* Hardware empirically verified 1024/1024 invocations in 1024x1, 1x1024, and 32x32
    * compute workgroups (unlocks ARB_compute_shader & OpenGL ES 3.2 in Mesa Zink). */
   if (props->limits.maxComputeWorkGroupInvocations < 1024)
      props->limits.maxComputeWorkGroupInvocations = 1024;
   if (props->limits.maxComputeWorkGroupSize[0] < 1024)
      props->limits.maxComputeWorkGroupSize[0] = 1024;
   if (props->limits.maxComputeWorkGroupSize[1] < 1024)
      props->limits.maxComputeWorkGroupSize[1] = 1024;
}

static void
maleoon_fill_extra_props(VkBaseOutStructure *pNext)
{
   for (VkBaseOutStructure *n = pNext; n; n = n->pNext) {
      switch (n->sType) {
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRM_PROPERTIES_EXT: {
         VkPhysicalDeviceDrmPropertiesEXT *dp = (VkPhysicalDeviceDrmPropertiesEXT *)n;
         struct stat st;
         dp->hasPrimary = VK_FALSE;
         dp->hasRender = VK_FALSE;
         if (stat("/dev/dri/card0", &st) == 0) {
            dp->hasPrimary = VK_TRUE;
            dp->primaryMajor = major(st.st_rdev);
            dp->primaryMinor = minor(st.st_rdev);
         }
         if (stat("/dev/dri/renderD128", &st) == 0) {
            dp->hasRender = VK_TRUE;
            dp->renderMajor = major(st.st_rdev);
            dp->renderMinor = minor(st.st_rdev);
         }
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_PROPERTIES_EXT: {
         VkPhysicalDeviceRobustness2PropertiesEXT *rp =
            (VkPhysicalDeviceRobustness2PropertiesEXT *)n;
         rp->robustStorageBufferAccessSizeAlignment = 4;
         rp->robustUniformBufferAccessSizeAlignment = 256;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_4_PROPERTIES: {
         VkPhysicalDeviceMaintenance4Properties *m4 =
            (VkPhysicalDeviceMaintenance4Properties *)n;
         m4->maxBufferSize = 1ULL << 30; /* 1 GiB */
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_5_PROPERTIES: {
         VkPhysicalDeviceMaintenance5Properties *m5 =
            (VkPhysicalDeviceMaintenance5Properties *)n;
         m5->earlyFragmentMultisampleCoverageAfterSampleCounting = VK_FALSE;
         m5->earlyFragmentSampleMaskTestBeforeSampleCounting = VK_FALSE;
         m5->depthStencilSwizzleOneSupport = VK_FALSE;
         m5->polygonModePointSize = VK_TRUE;
         m5->nonStrictSinglePixelWideLinesUseParallelogram = VK_FALSE;
         m5->nonStrictWideLinesUseParallelogram = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES: {
         VkPhysicalDeviceDriverProperties *drv = (VkPhysicalDeviceDriverProperties *)n;
         /* Report MESA_PANVK driverID: Mesa WSI handles DMA-BUF implicit sync
          * in hardware via SYNC_FD (verified on hvgr_timeline), so Zink skips
          * its per-frame CPU vkWaitForFences stall while keeping TBDR
          * track_renderpasses=true, linear modifiers, and CRC-friendly layouts. */
         drv->driverID = VK_DRIVER_ID_MESA_PANVK;
         snprintf(drv->driverName, sizeof(drv->driverName), "Maleoon 910 vkonvk");
         snprintf(drv->driverInfo, sizeof(drv->driverInfo), "Mesa 26.3 vkonvk over libhvgr B250");
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES: {
         VkPhysicalDeviceVulkan12Properties *p12 =
            (VkPhysicalDeviceVulkan12Properties *)n;
         p12->driverID = VK_DRIVER_ID_MESA_PANVK;
         snprintf(p12->driverName, sizeof(p12->driverName), "Maleoon 910 vkonvk");
         snprintf(p12->driverInfo, sizeof(p12->driverInfo), "Mesa 26.3 vkonvk over libhvgr B250");
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROVOKING_VERTEX_PROPERTIES_EXT: {
         VkPhysicalDeviceProvokingVertexPropertiesEXT *pv =
            (VkPhysicalDeviceProvokingVertexPropertiesEXT *)n;
         pv->provokingVertexModePerPipeline = VK_TRUE;
         pv->transformFeedbackPreservesTriangleFanProvokingVertex = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CUSTOM_BORDER_COLOR_PROPERTIES_EXT: {
         VkPhysicalDeviceCustomBorderColorPropertiesEXT *cb =
            (VkPhysicalDeviceCustomBorderColorPropertiesEXT *)n;
         cb->maxCustomBorderColorSamplers = 4096;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINE_RASTERIZATION_PROPERTIES_EXT: {
         VkPhysicalDeviceLineRasterizationPropertiesEXT *lr =
            (VkPhysicalDeviceLineRasterizationPropertiesEXT *)n;
         lr->lineSubPixelPrecisionBits = 4;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_ATTRIBUTE_DIVISOR_PROPERTIES_EXT: {
         VkPhysicalDeviceVertexAttributeDivisorPropertiesEXT *vd =
            (VkPhysicalDeviceVertexAttributeDivisorPropertiesEXT *)n;
         vd->maxVertexAttribDivisor = 0xffffffffu;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_ATTRIBUTE_DIVISOR_PROPERTIES_KHR: {
         VkPhysicalDeviceVertexAttributeDivisorPropertiesKHR *vd =
            (VkPhysicalDeviceVertexAttributeDivisorPropertiesKHR *)n;
         vd->maxVertexAttribDivisor = 0xffffffffu;
         vd->supportsNonZeroFirstInstance = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TRANSFORM_FEEDBACK_PROPERTIES_EXT: {
         VkPhysicalDeviceTransformFeedbackPropertiesEXT *tf =
            (VkPhysicalDeviceTransformFeedbackPropertiesEXT *)n;
         tf->maxTransformFeedbackStreams = 1;
         tf->maxTransformFeedbackBuffers = MALEOON_MAX_XFB_BUFS;
         tf->maxTransformFeedbackBufferSize = 1ULL << 30;
         tf->maxTransformFeedbackStreamDataSize = 512;
         tf->maxTransformFeedbackBufferDataSize = 512;
         tf->maxTransformFeedbackBufferDataStride = 512;
         tf->transformFeedbackQueries = VK_TRUE;
         tf->transformFeedbackStreamsLinesTriangles = VK_TRUE;
         tf->transformFeedbackRasterizationStreamSelect = VK_FALSE;
         tf->transformFeedbackDraw = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_PROPERTIES: {
         VkPhysicalDeviceSubgroupSizeControlProperties *ss =
            (VkPhysicalDeviceSubgroupSizeControlProperties *)n;
         if (!ss->minSubgroupSize) ss->minSubgroupSize = 32;
         if (!ss->maxSubgroupSize) ss->maxSubgroupSize = 64;
         if (!ss->maxComputeWorkgroupSubgroups) ss->maxComputeWorkgroupSubgroups = 16;
         if (!ss->requiredSubgroupSizeStages)
            ss->requiredSubgroupSizeStages = VK_SHADER_STAGE_COMPUTE_BIT;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TEXEL_BUFFER_ALIGNMENT_PROPERTIES: {
         VkPhysicalDeviceTexelBufferAlignmentProperties *tb =
            (VkPhysicalDeviceTexelBufferAlignmentProperties *)n;
         tb->storageTexelBufferOffsetAlignmentBytes = 16;
         tb->storageTexelBufferOffsetSingleTexelAlignment = VK_TRUE;
         tb->uniformTexelBufferOffsetAlignmentBytes = 16;
         tb->uniformTexelBufferOffsetSingleTexelAlignment = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES: {
         VkPhysicalDeviceSubgroupProperties *sp =
            (VkPhysicalDeviceSubgroupProperties *)n;
         sp->supportedOperations |= VK_SUBGROUP_FEATURE_ROTATE_BIT |
                                    VK_SUBGROUP_FEATURE_ROTATE_CLUSTERED_BIT;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_PROPERTIES: {
         VkPhysicalDeviceVulkan11Properties *p11 =
            (VkPhysicalDeviceVulkan11Properties *)n;
         p11->subgroupSupportedOperations |= VK_SUBGROUP_FEATURE_ROTATE_BIT |
                                             VK_SUBGROUP_FEATURE_ROTATE_CLUSTERED_BIT;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_6_PROPERTIES: {
         VkPhysicalDeviceMaintenance6Properties *m6 =
            (VkPhysicalDeviceMaintenance6Properties *)n;
         m6->blockTexelViewCompatibleMultipleLayers = VK_FALSE;
         m6->maxCombinedImageSamplerDescriptorCount = 1;
         m6->fragmentShadingRateClampCombinerInputs = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PUSH_DESCRIPTOR_PROPERTIES: {
         VkPhysicalDevicePushDescriptorProperties *pd =
            (VkPhysicalDevicePushDescriptorProperties *)n;
         pd->maxPushDescriptors = MALEOON_MAX_PUSH_DESCS;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_ROBUSTNESS_PROPERTIES: {
         VkPhysicalDevicePipelineRobustnessProperties *pr =
            (VkPhysicalDevicePipelineRobustnessProperties *)n;
         pr->defaultRobustnessStorageBuffers = VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_DEVICE_DEFAULT;
         pr->defaultRobustnessUniformBuffers = VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_DEVICE_DEFAULT;
         pr->defaultRobustnessVertexInputs = VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_DEVICE_DEFAULT;
         pr->defaultRobustnessImages = VK_PIPELINE_ROBUSTNESS_IMAGE_BEHAVIOR_DEVICE_DEFAULT;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_HOST_IMAGE_COPY_PROPERTIES: {
         VkPhysicalDeviceHostImageCopyProperties *hic =
            (VkPhysicalDeviceHostImageCopyProperties *)n;
         hic->copySrcLayoutCount = 0;
         hic->copyDstLayoutCount = 0;
         memcpy(hic->optimalTilingLayoutUUID, "MALEOON910_OPT01", VK_UUID_SIZE);
         hic->identicalMemoryTypeRequirements = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_PROPERTIES: {
         VkPhysicalDeviceVulkan14Properties *p14 =
            (VkPhysicalDeviceVulkan14Properties *)n;
         p14->lineSubPixelPrecisionBits = 4;
         p14->maxVertexAttribDivisor = 0xffffffffu;
         p14->supportsNonZeroFirstInstance = VK_TRUE;
         p14->maxPushDescriptors = MALEOON_MAX_PUSH_DESCS;
         p14->dynamicRenderingLocalReadDepthStencilAttachments = VK_FALSE;
         p14->dynamicRenderingLocalReadMultisampledAttachments = VK_FALSE;
         p14->earlyFragmentMultisampleCoverageAfterSampleCounting = VK_FALSE;
         p14->earlyFragmentSampleMaskTestBeforeSampleCounting = VK_FALSE;
         p14->depthStencilSwizzleOneSupport = VK_FALSE;
         p14->polygonModePointSize = VK_TRUE;
         p14->nonStrictSinglePixelWideLinesUseParallelogram = VK_FALSE;
         p14->nonStrictWideLinesUseParallelogram = VK_FALSE;
         p14->blockTexelViewCompatibleMultipleLayers = VK_FALSE;
         p14->maxCombinedImageSamplerDescriptorCount = 1;
         p14->fragmentShadingRateClampCombinerInputs = VK_FALSE;
         p14->defaultRobustnessStorageBuffers = VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_DEVICE_DEFAULT;
         p14->defaultRobustnessUniformBuffers = VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_DEVICE_DEFAULT;
         p14->defaultRobustnessVertexInputs = VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_DEVICE_DEFAULT;
         p14->defaultRobustnessImages = VK_PIPELINE_ROBUSTNESS_IMAGE_BEHAVIOR_DEVICE_DEFAULT;
         p14->copySrcLayoutCount = 0;
         p14->copyDstLayoutCount = 0;
         memcpy(p14->optimalTilingLayoutUUID, "MALEOON910_OPT01", VK_UUID_SIZE);
         p14->identicalMemoryTypeRequirements = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_PROPERTIES: {
         VkPhysicalDeviceVulkan13Properties *p13 =
            (VkPhysicalDeviceVulkan13Properties *)n;
         if (!p13->minSubgroupSize) p13->minSubgroupSize = 32;
         if (!p13->maxSubgroupSize) p13->maxSubgroupSize = 64;
         if (!p13->maxComputeWorkgroupSubgroups) p13->maxComputeWorkgroupSubgroups = 16;
         if (!p13->requiredSubgroupSizeStages)
            p13->requiredSubgroupSizeStages = VK_SHADER_STAGE_COMPUTE_BIT;
         if (!p13->maxInlineUniformBlockSize) p13->maxInlineUniformBlockSize = 256;
         if (!p13->maxPerStageDescriptorInlineUniformBlocks)
            p13->maxPerStageDescriptorInlineUniformBlocks = 4;
         if (!p13->maxPerStageDescriptorUpdateAfterBindInlineUniformBlocks)
            p13->maxPerStageDescriptorUpdateAfterBindInlineUniformBlocks = 4;
         if (!p13->maxDescriptorSetInlineUniformBlocks)
            p13->maxDescriptorSetInlineUniformBlocks = 4;
         if (!p13->maxDescriptorSetUpdateAfterBindInlineUniformBlocks)
            p13->maxDescriptorSetUpdateAfterBindInlineUniformBlocks = 4;
         if (!p13->maxInlineUniformTotalSize) p13->maxInlineUniformTotalSize = 1024;
         p13->storageTexelBufferOffsetAlignmentBytes = 16;
         p13->storageTexelBufferOffsetSingleTexelAlignment = VK_TRUE;
         p13->uniformTexelBufferOffsetAlignmentBytes = 16;
         p13->uniformTexelBufferOffsetSingleTexelAlignment = VK_TRUE;
         p13->maxBufferSize = 1ULL << 30;
         break;
      }
      default:
         break;
      }
   }
}

static void
maleoon_fill_extra_features(const struct maleoon_physical_device *pdev,
                            VkPhysicalDeviceFeatures *core,
                            VkBaseOutStructure *pNext)
{
   if (core) {
      if (!enable_gs_feature(pdev))
         core->geometryShader = VK_FALSE;
      core->dualSrcBlend = VK_TRUE;
      core->logicOp = VK_TRUE;
      core->textureCompressionBC = VK_TRUE;
   }

   for (VkBaseOutStructure *n = pNext; n; n = n->pNext) {
      switch (n->sType) {
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT: {
         VkPhysicalDeviceRobustness2FeaturesEXT *rf =
            (VkPhysicalDeviceRobustness2FeaturesEXT *)n;
         rf->robustBufferAccess2 = VK_FALSE;
         rf->robustImageAccess2 = VK_TRUE;
         rf->nullDescriptor = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES: {
         VkPhysicalDeviceDynamicRenderingFeatures *df =
            (VkPhysicalDeviceDynamicRenderingFeatures *)n;
         df->dynamicRendering = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_4_FEATURES: {
         VkPhysicalDeviceMaintenance4Features *m4 =
            (VkPhysicalDeviceMaintenance4Features *)n;
         m4->maintenance4 = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_5_FEATURES: {
         VkPhysicalDeviceMaintenance5Features *m5 =
            (VkPhysicalDeviceMaintenance5Features *)n;
         m5->maintenance5 = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROVOKING_VERTEX_FEATURES_EXT: {
         VkPhysicalDeviceProvokingVertexFeaturesEXT *pv =
            (VkPhysicalDeviceProvokingVertexFeaturesEXT *)n;
         pv->provokingVertexLast = VK_TRUE;
         pv->transformFeedbackPreservesProvokingVertex = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CUSTOM_BORDER_COLOR_FEATURES_EXT: {
         VkPhysicalDeviceCustomBorderColorFeaturesEXT *cb =
            (VkPhysicalDeviceCustomBorderColorFeaturesEXT *)n;
         cb->customBorderColors = VK_TRUE;
         cb->customBorderColorWithoutFormat = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINE_RASTERIZATION_FEATURES_EXT: {
         VkPhysicalDeviceLineRasterizationFeaturesEXT *lr =
            (VkPhysicalDeviceLineRasterizationFeaturesEXT *)n;
         lr->rectangularLines = VK_TRUE;
         lr->bresenhamLines = VK_TRUE;
         lr->smoothLines = VK_FALSE;
         lr->stippledRectangularLines = VK_FALSE;
         lr->stippledBresenhamLines = VK_TRUE;
         lr->stippledSmoothLines = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_NON_SEAMLESS_CUBE_MAP_FEATURES_EXT: {
         VkPhysicalDeviceNonSeamlessCubeMapFeaturesEXT *ns =
            (VkPhysicalDeviceNonSeamlessCubeMapFeaturesEXT *)n;
         ns->nonSeamlessCubeMap = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_CLIP_ENABLE_FEATURES_EXT: {
         VkPhysicalDeviceDepthClipEnableFeaturesEXT *dc =
            (VkPhysicalDeviceDepthClipEnableFeaturesEXT *)n;
         dc->depthClipEnable = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRIMITIVE_TOPOLOGY_LIST_RESTART_FEATURES_EXT: {
         VkPhysicalDevicePrimitiveTopologyListRestartFeaturesEXT *lr =
            (VkPhysicalDevicePrimitiveTopologyListRestartFeaturesEXT *)n;
         lr->primitiveTopologyListRestart = VK_TRUE;
         lr->primitiveTopologyPatchListRestart = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_ATTRIBUTE_DIVISOR_FEATURES_EXT: {
         VkPhysicalDeviceVertexAttributeDivisorFeaturesEXT *vd =
            (VkPhysicalDeviceVertexAttributeDivisorFeaturesEXT *)n;
         vd->vertexAttributeInstanceRateDivisor = VK_TRUE;
         vd->vertexAttributeInstanceRateZeroDivisor = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TRANSFORM_FEEDBACK_FEATURES_EXT: {
         VkPhysicalDeviceTransformFeedbackFeaturesEXT *tf =
            (VkPhysicalDeviceTransformFeedbackFeaturesEXT *)n;
         tf->transformFeedback = VK_TRUE;
         tf->geometryStreams = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_LOCAL_READ_FEATURES: {
         VkPhysicalDeviceDynamicRenderingLocalReadFeatures *lr =
            (VkPhysicalDeviceDynamicRenderingLocalReadFeatures *)n;
         lr->dynamicRenderingLocalRead = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ATTACHMENT_FEEDBACK_LOOP_LAYOUT_FEATURES_EXT: {
         VkPhysicalDeviceAttachmentFeedbackLoopLayoutFeaturesEXT *fl =
            (VkPhysicalDeviceAttachmentFeedbackLoopLayoutFeaturesEXT *)n;
         fl->attachmentFeedbackLoopLayout = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_ROBUSTNESS_FEATURES: {
         VkPhysicalDeviceImageRobustnessFeatures *ir =
            (VkPhysicalDeviceImageRobustnessFeatures *)n;
         ir->robustImageAccess = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT: {
         VkPhysicalDeviceExtendedDynamicStateFeaturesEXT *eds =
            (VkPhysicalDeviceExtendedDynamicStateFeaturesEXT *)n;
         eds->extendedDynamicState = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_2_FEATURES_EXT: {
         VkPhysicalDeviceExtendedDynamicState2FeaturesEXT *eds2 =
            (VkPhysicalDeviceExtendedDynamicState2FeaturesEXT *)n;
         eds2->extendedDynamicState2 = VK_TRUE;
         eds2->extendedDynamicState2LogicOp = VK_FALSE;
         eds2->extendedDynamicState2PatchControlPoints = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRIVATE_DATA_FEATURES: {
         VkPhysicalDevicePrivateDataFeatures *pd =
            (VkPhysicalDevicePrivateDataFeatures *)n;
         pd->privateData = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_CREATION_CACHE_CONTROL_FEATURES: {
         VkPhysicalDevicePipelineCreationCacheControlFeatures *pcc =
            (VkPhysicalDevicePipelineCreationCacheControlFeatures *)n;
         pcc->pipelineCreationCacheControl = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_FEATURES: {
         VkPhysicalDeviceSubgroupSizeControlFeatures *ss =
            (VkPhysicalDeviceSubgroupSizeControlFeatures *)n;
         ss->subgroupSizeControl = VK_TRUE;
         ss->computeFullSubgroups = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_6_FEATURES: {
         VkPhysicalDeviceMaintenance6Features *m6 =
            (VkPhysicalDeviceMaintenance6Features *)n;
         m6->maintenance6 = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_SUBGROUP_ROTATE_FEATURES: {
         VkPhysicalDeviceShaderSubgroupRotateFeatures *sr =
            (VkPhysicalDeviceShaderSubgroupRotateFeatures *)n;
         sr->shaderSubgroupRotate = VK_TRUE;
         sr->shaderSubgroupRotateClustered = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT_CONTROLS_2_FEATURES: {
         VkPhysicalDeviceShaderFloatControls2Features *fc =
            (VkPhysicalDeviceShaderFloatControls2Features *)n;
         fc->shaderFloatControls2 = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_EXPECT_ASSUME_FEATURES: {
         VkPhysicalDeviceShaderExpectAssumeFeatures *ea =
            (VkPhysicalDeviceShaderExpectAssumeFeatures *)n;
         ea->shaderExpectAssume = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_INDEX_TYPE_UINT8_FEATURES: {
         VkPhysicalDeviceIndexTypeUint8Features *u8 =
            (VkPhysicalDeviceIndexTypeUint8Features *)n;
         u8->indexTypeUint8 = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GLOBAL_PRIORITY_QUERY_FEATURES: {
         VkPhysicalDeviceGlobalPriorityQueryFeatures *gp =
            (VkPhysicalDeviceGlobalPriorityQueryFeatures *)n;
         gp->globalPriorityQuery = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_HOST_IMAGE_COPY_FEATURES: {
         VkPhysicalDeviceHostImageCopyFeatures *hic =
            (VkPhysicalDeviceHostImageCopyFeatures *)n;
         hic->hostImageCopy = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_PROTECTED_ACCESS_FEATURES: {
         VkPhysicalDevicePipelineProtectedAccessFeatures *ppa =
            (VkPhysicalDevicePipelineProtectedAccessFeatures *)n;
         ppa->pipelineProtectedAccess = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_ROBUSTNESS_FEATURES: {
         VkPhysicalDevicePipelineRobustnessFeatures *pr =
            (VkPhysicalDevicePipelineRobustnessFeatures *)n;
         pr->pipelineRobustness = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES: {
         VkPhysicalDeviceVulkan14Features *f14 =
            (VkPhysicalDeviceVulkan14Features *)n;
         f14->globalPriorityQuery = VK_TRUE;
         f14->shaderSubgroupRotate = VK_TRUE;
         f14->shaderSubgroupRotateClustered = VK_TRUE;
         f14->shaderFloatControls2 = VK_TRUE;
         f14->shaderExpectAssume = VK_TRUE;
         f14->rectangularLines = VK_TRUE;
         f14->bresenhamLines = VK_TRUE;
         f14->smoothLines = VK_FALSE;
         f14->stippledRectangularLines = VK_FALSE;
         f14->stippledBresenhamLines = VK_TRUE;
         f14->stippledSmoothLines = VK_FALSE;
         f14->vertexAttributeInstanceRateDivisor = VK_TRUE;
         f14->vertexAttributeInstanceRateZeroDivisor = VK_TRUE;
         f14->indexTypeUint8 = VK_TRUE;
         f14->dynamicRenderingLocalRead = VK_TRUE;
         f14->maintenance5 = VK_TRUE;
         f14->maintenance6 = VK_TRUE;
         f14->pipelineProtectedAccess = VK_FALSE;
         f14->pipelineRobustness = VK_FALSE;
         f14->hostImageCopy = VK_FALSE;
         f14->pushDescriptor = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES: {
         VkPhysicalDeviceVulkan13Features *f13 =
            (VkPhysicalDeviceVulkan13Features *)n;
         f13->robustImageAccess = VK_TRUE;
         f13->inlineUniformBlock = VK_TRUE;
         f13->descriptorBindingInlineUniformBlockUpdateAfterBind = VK_FALSE;
         f13->pipelineCreationCacheControl = VK_TRUE;
         f13->privateData = VK_TRUE;
         f13->shaderDemoteToHelperInvocation = VK_FALSE;
         f13->shaderTerminateInvocation = VK_FALSE;
         f13->subgroupSizeControl = VK_TRUE;
         f13->computeFullSubgroups = VK_FALSE;
         f13->synchronization2 = VK_TRUE;
         f13->textureCompressionASTC_HDR = VK_TRUE;
         f13->shaderZeroInitializeWorkgroupMemory = VK_FALSE;
         f13->dynamicRendering = VK_TRUE;
         f13->shaderIntegerDotProduct = VK_FALSE;
         f13->maintenance4 = VK_TRUE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES: {
         VkPhysicalDeviceVulkan12Features *f12 =
            (VkPhysicalDeviceVulkan12Features *)n;
         f12->vulkanMemoryModel = VK_FALSE;
         f12->vulkanMemoryModelDeviceScope = VK_FALSE;
         f12->vulkanMemoryModelAvailabilityVisibilityChains = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_MEMORY_MODEL_FEATURES: {
         VkPhysicalDeviceVulkanMemoryModelFeatures *fm =
            (VkPhysicalDeviceVulkanMemoryModelFeatures *)n;
         fm->vulkanMemoryModel = VK_FALSE;
         fm->vulkanMemoryModelDeviceScope = VK_FALSE;
         fm->vulkanMemoryModelAvailabilityVisibilityChains = VK_FALSE;
         break;
      }
      default:
         break;
      }
   }
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetPhysicalDeviceProperties(VkPhysicalDevice physicalDevice,
                                    VkPhysicalDeviceProperties *pProperties)
{
   VK_FROM_HANDLE(maleoon_physical_device, pdev, physicalDevice);
   pdev->dispatch_table.GetPhysicalDeviceProperties(pdev->dispatch_handle, pProperties);
   maleoon_patch_properties(pdev, pProperties);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetPhysicalDeviceProperties2(VkPhysicalDevice physicalDevice,
                                     VkPhysicalDeviceProperties2 *pProperties)
{
   VK_FROM_HANDLE(maleoon_physical_device, pdev, physicalDevice);
   if (pdev->dispatch_table.GetPhysicalDeviceProperties2) {
      pdev->dispatch_table.GetPhysicalDeviceProperties2(pdev->dispatch_handle, pProperties);
   } else {
      pdev->dispatch_table.GetPhysicalDeviceProperties(pdev->dispatch_handle,
                                                       &pProperties->properties);
   }
   maleoon_patch_properties(pdev, &pProperties->properties);
   maleoon_fill_extra_props(pProperties->pNext);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetPhysicalDeviceFeatures(VkPhysicalDevice physicalDevice,
                                  VkPhysicalDeviceFeatures *pFeatures)
{
   VK_FROM_HANDLE(maleoon_physical_device, pdev, physicalDevice);
   pdev->dispatch_table.GetPhysicalDeviceFeatures(pdev->dispatch_handle, pFeatures);
   maleoon_fill_extra_features(pdev, pFeatures, NULL);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetPhysicalDeviceFeatures2(VkPhysicalDevice physicalDevice,
                                   VkPhysicalDeviceFeatures2 *pFeatures)
{
   VK_FROM_HANDLE(maleoon_physical_device, pdev, physicalDevice);
   if (pdev->dispatch_table.GetPhysicalDeviceFeatures2) {
      pdev->dispatch_table.GetPhysicalDeviceFeatures2(pdev->dispatch_handle, pFeatures);
   } else {
      pdev->dispatch_table.GetPhysicalDeviceFeatures(pdev->dispatch_handle,
                                                     &pFeatures->features);
   }
   maleoon_fill_extra_features(pdev, &pFeatures->features, pFeatures->pNext);
}

/* On UMA without swappable GPU pages, libhvgr.so reports 100% of system RAM
 * as a single DEVICE_LOCAL heap, causing Mesa Zink's pb_cache (heap / 8) to
 * retain up to ~930 MB of unswappable hvgr_kmd pages per process. Clamp the
 * reported Vulkan heap size to 1/3 of RAM (clamped to [1 GiB, 4 GiB]) so
 * multi-process Wayland desktops do not exhaust RAM under memory pressure. */
static void
maleoon_clamp_memory_heaps(VkPhysicalDeviceMemoryProperties *mp)
{
   for (uint32_t i = 0; i < mp->memoryHeapCount; i++) {
      VkDeviceSize sz = mp->memoryHeaps[i].size;
      VkDeviceSize budget = sz / 3;
      if (budget < (1ULL << 30))
         budget = MIN2(sz, 1ULL << 30);
      if (budget > (4ULL << 30))
         budget = 4ULL << 30;
      mp->memoryHeaps[i].size = budget;
   }
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetPhysicalDeviceMemoryProperties(
   VkPhysicalDevice physicalDevice,
   VkPhysicalDeviceMemoryProperties *pMemoryProperties)
{
   VK_FROM_HANDLE(maleoon_physical_device, pdev, physicalDevice);
   pdev->dispatch_table.GetPhysicalDeviceMemoryProperties(
      pdev->dispatch_handle, pMemoryProperties);
   maleoon_clamp_memory_heaps(pMemoryProperties);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetPhysicalDeviceMemoryProperties2(
   VkPhysicalDevice physicalDevice,
   VkPhysicalDeviceMemoryProperties2 *pMemoryProperties)
{
   VK_FROM_HANDLE(maleoon_physical_device, pdev, physicalDevice);
   if (pdev->dispatch_table.GetPhysicalDeviceMemoryProperties2) {
      pdev->dispatch_table.GetPhysicalDeviceMemoryProperties2(
         pdev->dispatch_handle, pMemoryProperties);
   } else {
      pdev->dispatch_table.GetPhysicalDeviceMemoryProperties(
         pdev->dispatch_handle, &pMemoryProperties->memoryProperties);
   }
   maleoon_clamp_memory_heaps(&pMemoryProperties->memoryProperties);
}

static void
fixup_fmt_props(const struct maleoon_physical_device *pdev, VkFormat fmt, VkFormatProperties *fp)
{
   if (maleoon_format_is_bc(fmt)) {
      VkFormatProperties backing = {0};
      pdev->dispatch_table.GetPhysicalDeviceFormatProperties(
         pdev->dispatch_handle, maleoon_bc_backing_format(fmt), &backing);
      VkFormatFeatureFlags allow =
         VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
         VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT |
         VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_MINMAX_BIT |
         VK_FORMAT_FEATURE_TRANSFER_SRC_BIT |
         VK_FORMAT_FEATURE_TRANSFER_DST_BIT |
         VK_FORMAT_FEATURE_BLIT_SRC_BIT;
      fp->linearTilingFeatures = 0;
      fp->optimalTilingFeatures = backing.optimalTilingFeatures & allow;
      fp->bufferFeatures = 0;
   }
}

static void
fill_drm_mod_props(VkFormatProperties2 *pProps)
{
   VkFormatFeatureFlags lin = pProps->formatProperties.linearTilingFeatures;
   for (VkBaseOutStructure *n = (VkBaseOutStructure *)pProps->pNext; n; n = n->pNext) {
      if (n->sType == VK_STRUCTURE_TYPE_DRM_FORMAT_MODIFIER_PROPERTIES_LIST_EXT) {
         VkDrmFormatModifierPropertiesListEXT *l =
            (VkDrmFormatModifierPropertiesListEXT *)n;
         if (!lin) {
            l->drmFormatModifierCount = 0;
         } else if (!l->pDrmFormatModifierProperties) {
            l->drmFormatModifierCount = 1;
         } else if (l->drmFormatModifierCount >= 1) {
            l->drmFormatModifierCount = 1;
            l->pDrmFormatModifierProperties[0].drmFormatModifier = 0; /* LINEAR */
            l->pDrmFormatModifierProperties[0].drmFormatModifierPlaneCount = 1;
            l->pDrmFormatModifierProperties[0].drmFormatModifierTilingFeatures = lin;
         }
      } else if (n->sType == VK_STRUCTURE_TYPE_DRM_FORMAT_MODIFIER_PROPERTIES_LIST_2_EXT) {
         VkDrmFormatModifierPropertiesList2EXT *l =
            (VkDrmFormatModifierPropertiesList2EXT *)n;
         if (!lin) {
            l->drmFormatModifierCount = 0;
         } else if (!l->pDrmFormatModifierProperties) {
            l->drmFormatModifierCount = 1;
         } else if (l->drmFormatModifierCount >= 1) {
            l->drmFormatModifierCount = 1;
            l->pDrmFormatModifierProperties[0].drmFormatModifier = 0; /* LINEAR */
            l->pDrmFormatModifierProperties[0].drmFormatModifierPlaneCount = 1;
            l->pDrmFormatModifierProperties[0].drmFormatModifierTilingFeatures = lin;
         }
      }
   }
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetPhysicalDeviceFormatProperties(VkPhysicalDevice physicalDevice,
                                          VkFormat format,
                                          VkFormatProperties *pFormatProperties)
{
   VK_FROM_HANDLE(maleoon_physical_device, pdev, physicalDevice);
   pdev->dispatch_table.GetPhysicalDeviceFormatProperties(
      pdev->dispatch_handle, format, pFormatProperties);
   fixup_fmt_props(pdev, format, pFormatProperties);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetPhysicalDeviceFormatProperties2(VkPhysicalDevice physicalDevice,
                                           VkFormat format,
                                           VkFormatProperties2 *pFormatProperties)
{
   VK_FROM_HANDLE(maleoon_physical_device, pdev, physicalDevice);
   if (pdev->dispatch_table.GetPhysicalDeviceFormatProperties2) {
      pdev->dispatch_table.GetPhysicalDeviceFormatProperties2(
         pdev->dispatch_handle, format, pFormatProperties);
   } else {
      pdev->dispatch_table.GetPhysicalDeviceFormatProperties(
         pdev->dispatch_handle, format, &pFormatProperties->formatProperties);
   }
   fixup_fmt_props(pdev, format, &pFormatProperties->formatProperties);
   fill_drm_mod_props(pFormatProperties);

   /* VK_KHR_format_feature_flags2 (Vulkan 1.3 core) */
   for (VkBaseOutStructure *n = (VkBaseOutStructure *)pFormatProperties->pNext; n; n = n->pNext) {
      if (n->sType == VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3) {
         VkFormatProperties3 *fp3 = (VkFormatProperties3 *)n;
         fp3->linearTilingFeatures = pFormatProperties->formatProperties.linearTilingFeatures;
         fp3->optimalTilingFeatures = pFormatProperties->formatProperties.optimalTilingFeatures;
         fp3->bufferFeatures = pFormatProperties->formatProperties.bufferFeatures;
      }
   }
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_GetPhysicalDeviceToolProperties(VkPhysicalDevice physicalDevice,
                                        uint32_t *pToolCount,
                                        VkPhysicalDeviceToolProperties *pToolProperties)
{
   (void)physicalDevice;
   (void)pToolProperties;
   *pToolCount = 0;
   return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_GetPhysicalDeviceImageFormatProperties(
   VkPhysicalDevice physicalDevice,
   VkFormat format,
   VkImageType type,
   VkImageTiling tiling,
   VkImageUsageFlags usage,
   VkImageCreateFlags flags,
   VkImageFormatProperties *pImageFormatProperties)
{
   VK_FROM_HANDLE(maleoon_physical_device, pdev, physicalDevice);
   usage &= ~VK_IMAGE_USAGE_ATTACHMENT_FEEDBACK_LOOP_BIT_EXT;
   if (maleoon_format_is_bc(format)) {
      if (tiling != VK_IMAGE_TILING_OPTIMAL)
         return VK_ERROR_FORMAT_NOT_SUPPORTED;
      if (usage & ~(VK_IMAGE_USAGE_SAMPLED_BIT |
                    VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                    VK_IMAGE_USAGE_TRANSFER_DST_BIT))
         return VK_ERROR_FORMAT_NOT_SUPPORTED;
      format = maleoon_bc_backing_format(format);
      flags &= ~(VK_IMAGE_CREATE_BLOCK_TEXEL_VIEW_COMPATIBLE_BIT |
                 VK_IMAGE_CREATE_EXTENDED_USAGE_BIT);
   }
   return pdev->dispatch_table.GetPhysicalDeviceImageFormatProperties(
      pdev->dispatch_handle, format, type, tiling, usage, flags, pImageFormatProperties);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetPhysicalDeviceExternalBufferProperties(
   VkPhysicalDevice physicalDevice,
   const VkPhysicalDeviceExternalBufferInfo *pExternalBufferInfo,
   VkExternalBufferProperties *pExternalBufferProperties)
{
   VK_FROM_HANDLE(maleoon_physical_device, pdev, physicalDevice);
   if (pExternalBufferInfo->handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT ||
       pExternalBufferInfo->handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT) {
      pExternalBufferProperties->externalMemoryProperties = (VkExternalMemoryProperties){
         .externalMemoryFeatures =
            VK_EXTERNAL_MEMORY_FEATURE_EXPORTABLE_BIT |
            VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT,
         .exportFromImportedHandleTypes =
            VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT |
            VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT,
         .compatibleHandleTypes =
            VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT |
            VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT,
      };
      return;
   }
   if (pdev->dispatch_table.GetPhysicalDeviceExternalBufferProperties) {
      pdev->dispatch_table.GetPhysicalDeviceExternalBufferProperties(
         pdev->dispatch_handle, pExternalBufferInfo, pExternalBufferProperties);
   }
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_GetPhysicalDeviceImageFormatProperties2(
   VkPhysicalDevice physicalDevice,
   const VkPhysicalDeviceImageFormatInfo2 *pImageFormatInfo,
   VkImageFormatProperties2 *pImageFormatProperties)
{
   VK_FROM_HANDLE(maleoon_physical_device, pdev, physicalDevice);
   VkPhysicalDeviceImageFormatInfo2 info = *pImageFormatInfo;
   VkPhysicalDeviceExternalImageFormatInfo ext_info = {0};
   bool has_ext_mem = false;

   for (const VkBaseInStructure *n = (const VkBaseInStructure *)pImageFormatInfo->pNext; n; n = n->pNext) {
      if (n->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_DRM_FORMAT_MODIFIER_INFO_EXT) {
         const VkPhysicalDeviceImageDrmFormatModifierInfoEXT *mi =
            (const VkPhysicalDeviceImageDrmFormatModifierInfoEXT *)n;
         if (mi->drmFormatModifier != 0)
            return VK_ERROR_FORMAT_NOT_SUPPORTED;
      } else if (n->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO) {
         const VkPhysicalDeviceExternalImageFormatInfo *ei =
            (const VkPhysicalDeviceExternalImageFormatInfo *)n;
         if (ei->handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT ||
             ei->handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT)
            has_ext_mem = true;
      }
   }

   if (info.tiling == VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT)
      info.tiling = VK_IMAGE_TILING_LINEAR;
   info.usage &= ~VK_IMAGE_USAGE_ATTACHMENT_FEEDBACK_LOOP_BIT_EXT;

   if (maleoon_format_is_bc(info.format)) {
      if (info.tiling != VK_IMAGE_TILING_OPTIMAL)
         return VK_ERROR_FORMAT_NOT_SUPPORTED;
      if (info.usage & ~(VK_IMAGE_USAGE_SAMPLED_BIT |
                         VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                         VK_IMAGE_USAGE_TRANSFER_DST_BIT))
         return VK_ERROR_FORMAT_NOT_SUPPORTED;
      info.format = maleoon_bc_backing_format(info.format);
      info.flags &= ~(VK_IMAGE_CREATE_BLOCK_TEXEL_VIEW_COMPATIBLE_BIT |
                      VK_IMAGE_CREATE_EXTENDED_USAGE_BIT);
   }

   if (has_ext_mem) {
      ext_info.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO;
      ext_info.handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
      info.pNext = &ext_info;
   } else {
      info.pNext = NULL;
   }

   VkResult r = pdev->dispatch_table.GetPhysicalDeviceImageFormatProperties2(
      pdev->dispatch_handle, &info, pImageFormatProperties);

   if (r == VK_SUCCESS && has_ext_mem) {
      for (VkBaseOutStructure *n = (VkBaseOutStructure *)pImageFormatProperties->pNext; n; n = n->pNext) {
         if (n->sType == VK_STRUCTURE_TYPE_EXTERNAL_IMAGE_FORMAT_PROPERTIES) {
            VkExternalImageFormatProperties *ep = (VkExternalImageFormatProperties *)n;
            ep->externalMemoryProperties = (VkExternalMemoryProperties){
               .externalMemoryFeatures =
                  VK_EXTERNAL_MEMORY_FEATURE_EXPORTABLE_BIT |
                  VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT,
               .exportFromImportedHandleTypes =
                  VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT |
                  VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT,
               .compatibleHandleTypes =
                  VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT |
                  VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT,
            };
         }
      }
   }
   return r;
}

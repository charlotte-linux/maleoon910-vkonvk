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
      pdev->api_version = props.apiVersion ? props.apiVersion : VK_MAKE_API_VERSION(0, 1, 2, 250);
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
   (void)pdev;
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
         m5->polygonModePointSize = VK_FALSE;
         m5->nonStrictSinglePixelWideLinesUseParallelogram = VK_FALSE;
         m5->nonStrictWideLinesUseParallelogram = VK_FALSE;
         break;
      }
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES: {
         VkPhysicalDeviceDriverProperties *drv = (VkPhysicalDeviceDriverProperties *)n;
         snprintf(drv->driverName, sizeof(drv->driverName), "Maleoon 910 vkonvk");
         snprintf(drv->driverInfo, sizeof(drv->driverInfo), "Mesa 26.3 vkonvk over libhvgr B250");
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
   }

   for (VkBaseOutStructure *n = pNext; n; n = n->pNext) {
      switch (n->sType) {
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT: {
         VkPhysicalDeviceRobustness2FeaturesEXT *rf =
            (VkPhysicalDeviceRobustness2FeaturesEXT *)n;
         rf->robustBufferAccess2 = VK_FALSE;
         rf->robustImageAccess2 = VK_FALSE;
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
         lr->stippledBresenhamLines = VK_FALSE;
         lr->stippledSmoothLines = VK_FALSE;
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
      case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_ROBUSTNESS_FEATURES: {
         VkPhysicalDeviceImageRobustnessFeatures *ir =
            (VkPhysicalDeviceImageRobustnessFeatures *)n;
         ir->robustImageAccess = VK_TRUE;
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

static void
fixup_fmt_props(VkFormat fmt, VkFormatProperties *fp)
{
   /* Preserve native linear/optimal/buffer format properties for all formats
    * (including 10-bit A2R10G10B10 / A2B10G10R10 required by GLES 3.0+ and
    * Wayland WSI DRM_FORMAT_MOD_LINEAR swapchain negotiation). */
   (void)fmt;
   (void)fp;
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
   fixup_fmt_props(format, pFormatProperties);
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
   fixup_fmt_props(format, &pFormatProperties->formatProperties);
   fill_drm_mod_props(pFormatProperties);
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

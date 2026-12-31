/*
 * Copyright © 2026 charlotte-linux / maleoon910-vkonvk contributors
 * SPDX-License-Identifier: MIT
 */

#include <dlfcn.h>
#include <libgen.h>
#include <limits.h>
#include <unistd.h>

#include "maleoon_private.h"
#include "maleoon_entrypoints.h"
#include "vk_common_entrypoints.h"

const struct vk_instance_extension_table maleoon_instance_extensions = {
   .KHR_surface = true,
   .KHR_get_surface_capabilities2 = true,
   .EXT_surface_maintenance1 = true,
   .EXT_swapchain_colorspace = true,
   .EXT_headless_surface = true,
#ifdef VK_USE_PLATFORM_WAYLAND_KHR
   .KHR_wayland_surface = true,
#endif
#ifdef VK_USE_PLATFORM_XCB_KHR
   .KHR_xcb_surface = true,
#endif
#ifdef VK_USE_PLATFORM_XLIB_KHR
   .KHR_xlib_surface = true,
#endif
   .KHR_get_physical_device_properties2 = true,
   .KHR_external_memory_capabilities = true,
   .KHR_external_semaphore_capabilities = true,
   .KHR_external_fence_capabilities = true,
   .KHR_device_group_creation = true,
   .EXT_debug_utils = true,
   .EXT_debug_report = true,
};

static simple_mtx_t g_vendor_lock = SIMPLE_MTX_INITIALIZER;
static void *g_vendor_lib = NULL;
static PFN_vkGetInstanceProcAddr g_vendor_gipa = NULL;
static PFN_vkCreateInstance g_vendor_create_instance = NULL;
static PFN_vkEnumerateInstanceVersion g_vendor_enum_version = NULL;

bool
maleoon_debug_enabled(void)
{
   static int cached = -1;
   if (cached < 0) {
      const char *e = getenv("MALEOON_VK_DEBUG");
      cached = (e && e[0] && e[0] != '0') ? 1 : 0;
   }
   return cached != 0;
}

static const char *
resolve_vendor_hvgr_path(char *buf, size_t bufsz)
{
   const char *env_path = getenv("MALEOON_HVGR_SO");
   if (env_path && env_path[0])
      return env_path;

   Dl_info info;
   if (dladdr((void *)resolve_vendor_hvgr_path, &info) && info.dli_fname) {
      char tmp[PATH_MAX];
      snprintf(tmp, sizeof(tmp), "%s", info.dli_fname);
      snprintf(buf, bufsz, "%s/libhvgr.so", dirname(tmp));
      if (access(buf, R_OK) == 0)
         return buf;
   }

   static const char *const fallback_paths[] = {
      "/usr/lib64/maleoon910/libhvgr.so",
      "/usr/lib/aarch64-linux-gnu/maleoon910/libhvgr.so",
      "/usr/lib/maleoon910/libhvgr.so",
   };
   for (size_t i = 0; i < ARRAY_SIZE(fallback_paths); i++) {
      if (access(fallback_paths[i], R_OK) == 0)
         return fallback_paths[i];
   }
   return fallback_paths[0];
}

bool
maleoon_vendor_init(void)
{
   simple_mtx_lock(&g_vendor_lock);
   if (g_vendor_lib) {
      simple_mtx_unlock(&g_vendor_lock);
      return true;
   }

   /* Native BiSheng OPT=2 works cleanly once maleoon_spv_base_sanitize() strips
    * duplicate OpName/OpMemberName symbols (which caused the Phase 0 varying
    * aliasing bug). Keeping OPT=2 avoids catastrophic -O1 TLS register-spill
    * GPU memory blowups (multi-GB hvgr_kmd allocations on complex fragment
    * shaders) and unlocks +25–40% fragment shader throughput. Callers may still
    * pass CMPBE_SHIM_* explicitly for debugging. */

   char path_buf[PATH_MAX];
   const char *path = resolve_vendor_hvgr_path(path_buf, sizeof(path_buf));

   /* Pre-load sibling libmaleoon_cmpbe_shim_v200.so.15 by absolute path so glibc
    * resolves libhvgr.so's DT_NEEDED by DT_SONAME without requiring any global
    * /etc/ld.so.conf.d entry (which would shadow /usr/lib64/maleoon910/libhvgr.so)
    * or LD_LIBRARY_PATH (which is stripped under AT_SECURE=1 e.g. kwin_wayland). */
   {
      char dir_tmp[PATH_MAX];
      char shim_path[PATH_MAX];
      snprintf(dir_tmp, sizeof(dir_tmp), "%s", path);
      snprintf(shim_path, sizeof(shim_path), "%s/libmaleoon_cmpbe_shim_v200.so.15",
               dirname(dir_tmp));
      if (access(shim_path, R_OK) == 0) {
         void *shim = dlopen(shim_path, RTLD_LOCAL | RTLD_NOW | RTLD_NODELETE);
         if (!shim) {
            mesa_logw("maleoon-vkonvk: preload %s failed: %s", shim_path, dlerror());
         } else {
            MLOG("Preloaded cmpbe shim: %s", shim_path);
         }
      }
   }

   MLOG("Loading vendor backend: %s", path);

   g_vendor_lib = dlopen(path, RTLD_LOCAL | RTLD_DEEPBIND | RTLD_NOW | RTLD_NODELETE);
   if (!g_vendor_lib) {
      mesa_loge("maleoon-vkonvk: dlopen(%s) failed: %s", path, dlerror());
      simple_mtx_unlock(&g_vendor_lock);
      return false;
   }

   g_vendor_gipa = (PFN_vkGetInstanceProcAddr)dlsym(g_vendor_lib, "vk_icdGetInstanceProcAddr");
   if (!g_vendor_gipa)
      g_vendor_gipa = (PFN_vkGetInstanceProcAddr)dlsym(g_vendor_lib, "vkGetInstanceProcAddr");

   if (!g_vendor_gipa) {
      mesa_loge("maleoon-vkonvk: vk_icdGetInstanceProcAddr missing in %s", path);
      dlclose(g_vendor_lib);
      g_vendor_lib = NULL;
      simple_mtx_unlock(&g_vendor_lock);
      return false;
   }

   g_vendor_create_instance =
      (PFN_vkCreateInstance)g_vendor_gipa(NULL, "vkCreateInstance");
   g_vendor_enum_version =
      (PFN_vkEnumerateInstanceVersion)g_vendor_gipa(NULL, "vkEnumerateInstanceVersion");

   simple_mtx_unlock(&g_vendor_lock);
   return g_vendor_create_instance != NULL;
}

PFN_vkGetInstanceProcAddr
maleoon_vendor_gipa(void)
{
   return g_vendor_gipa;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_EnumerateInstanceVersion(uint32_t *pApiVersion)
{
   if (!maleoon_vendor_init())
      return vk_error(NULL, VK_ERROR_INCOMPATIBLE_DRIVER);

   uint32_t ver = VK_MAKE_API_VERSION(0, 1, 4, 304);
   if (g_vendor_enum_version) {
      uint32_t v = 0;
      if (g_vendor_enum_version(&v) == VK_SUCCESS && v > ver)
         ver = v;
   }
   *pApiVersion = ver;
   return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_EnumerateInstanceExtensionProperties(const char *pLayerName,
                                             uint32_t *pPropertyCount,
                                             VkExtensionProperties *pProperties)
{
   if (pLayerName)
      return vk_error(NULL, VK_ERROR_LAYER_NOT_PRESENT);

   return vk_enumerate_instance_extension_properties(&maleoon_instance_extensions,
                                                     pPropertyCount,
                                                     pProperties);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateInstance(const VkInstanceCreateInfo *pCreateInfo,
                       const VkAllocationCallbacks *pAllocator,
                       VkInstance *pInstance)
{
   if (!maleoon_vendor_init())
      return vk_error(NULL, VK_ERROR_INCOMPATIBLE_DRIVER);

   struct maleoon_instance *instance =
      vk_zalloc2(vk_default_allocator(), pAllocator, sizeof(*instance), 8,
                 VK_SYSTEM_ALLOCATION_SCOPE_INSTANCE);
   if (!instance)
      return vk_error(NULL, VK_ERROR_OUT_OF_HOST_MEMORY);

   struct vk_instance_dispatch_table dispatch_table;
   vk_instance_dispatch_table_from_entrypoints(
      &dispatch_table, &maleoon_instance_entrypoints, true);
   vk_instance_dispatch_table_from_entrypoints(
      &dispatch_table, &wsi_instance_entrypoints, false);

   VkResult result = vk_instance_init(&instance->vk,
                                      &maleoon_instance_extensions,
                                      &dispatch_table,
                                      pCreateInfo,
                                      pAllocator ? pAllocator : vk_default_allocator());
   if (result != VK_SUCCESS) {
      vk_free2(vk_default_allocator(), pAllocator, instance);
      return vk_error(NULL, result);
   }

   instance->vk.physical_devices.enumerate = maleoon_enumerate_physical_devices;
   instance->vk.physical_devices.destroy = maleoon_destroy_physical_device;

   /* Create minimal vendor VkInstance without any vendor WSI/display extensions */
   static const char *vendor_inst_exts[] = {
      "VK_KHR_get_physical_device_properties2",
      "VK_KHR_external_memory_capabilities",
      "VK_KHR_external_semaphore_capabilities",
      "VK_KHR_external_fence_capabilities",
   };
   VkApplicationInfo app_info = {
      .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
      .pApplicationName = instance->vk.app_info.app_name ? instance->vk.app_info.app_name : "maleoon-vkonvk",
      .applicationVersion = instance->vk.app_info.app_version,
      .pEngineName = instance->vk.app_info.engine_name ? instance->vk.app_info.engine_name : "maleoon-vkonvk",
      .engineVersion = instance->vk.app_info.engine_version,
      .apiVersion = VK_MAKE_API_VERSION(0, 1, 2, 0),
   };
   VkInstanceCreateInfo vendor_ci = {
      .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
      .pApplicationInfo = &app_info,
      .enabledExtensionCount = ARRAY_SIZE(vendor_inst_exts),
      .ppEnabledExtensionNames = vendor_inst_exts,
   };

   result = g_vendor_create_instance(&vendor_ci, NULL, &instance->dispatch_handle);
   if (result != VK_SUCCESS) {
      /* Retry with zero extensions if vendor rejected any */
      vendor_ci.enabledExtensionCount = 0;
      vendor_ci.ppEnabledExtensionNames = NULL;
      result = g_vendor_create_instance(&vendor_ci, NULL, &instance->dispatch_handle);
   }
   if (result != VK_SUCCESS) {
      vk_instance_finish(&instance->vk);
      vk_free2(vk_default_allocator(), pAllocator, instance);
      return vk_error(NULL, result);
   }

   vk_instance_dispatch_table_load(&instance->dispatch_table,
                                   g_vendor_gipa,
                                   instance->dispatch_handle);

   *pInstance = maleoon_instance_to_handle(instance);
   MLOG("CreateInstance ok (vendor=%p)", (void *)instance->dispatch_handle);
   return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyInstance(VkInstance _instance,
                        const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_instance, instance, _instance);
   if (!instance)
      return;

   vk_instance_finish(&instance->vk);
   if (instance->dispatch_handle && instance->dispatch_table.DestroyInstance)
      instance->dispatch_table.DestroyInstance(instance->dispatch_handle, NULL);

   vk_free2(vk_default_allocator(), pAllocator, instance);
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
maleoon_GetInstanceProcAddr(VkInstance _instance, const char *pName)
{
   VK_FROM_HANDLE(maleoon_instance, instance, _instance);
   return vk_instance_get_proc_addr(instance ? &instance->vk : NULL,
                                    &maleoon_instance_entrypoints,
                                    pName);
}

PUBLIC VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
vk_icdGetInstanceProcAddr(VkInstance instance, const char *pName)
{
   return maleoon_GetInstanceProcAddr(instance, pName);
}

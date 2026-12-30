#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void *VkInstance;
typedef void *VkPhysicalDevice;
typedef void *VkDevice;
typedef void *VkCommandPool;
typedef void *VkCommandBuffer;
typedef void *(*PFN_vkGetInstanceProcAddr)(VkInstance, const char *);
typedef void *(*PFN_vkGetDeviceProcAddr)(VkDevice, const char *);

int main(void) {
	const char *hvgr_path = getenv("MALEOON_PHASE0_HVGR_SO");
	if (!hvgr_path || !hvgr_path[0])
		hvgr_path = "./work/libhvgr.so";

	void *h = dlopen(hvgr_path, RTLD_LOCAL | RTLD_DEEPBIND | RTLD_NOW);
	if (!h) {
		fprintf(stderr, "dlopen(%s) failed: %s\n", hvgr_path, dlerror());
		return 1;
	}

	PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(h, "vk_icdGetInstanceProcAddr");
	if (!gipa) gipa = (PFN_vkGetInstanceProcAddr)dlsym(h, "vkGetInstanceProcAddr");
	if (!gipa) { fprintf(stderr, "no gipa\n"); return 1; }

	/* Create minimal Vulkan 1.2 instance */
	struct {
		uint32_t sType; const void *pNext;
		const char *app; uint32_t appv; const char *eng; uint32_t engv;
		uint32_t apiVersion;
	} app = { 0, NULL, "probe", 1, "probe", 1, (1u<<22)|(2u<<12) };
	struct {
		uint32_t sType; const void *pNext; uint32_t flags;
		const void *pApp;
		uint32_t layerCnt; const char *const *layers;
		uint32_t extCnt; const char *const *exts;
	} ici = { 1, NULL, 0, &app, 0, NULL, 0, NULL };

	int (*pCreateInstance)(const void *, const void *, VkInstance *) = gipa(NULL, "vkCreateInstance");
	VkInstance inst = NULL;
	int r = pCreateInstance(&ici, NULL, &inst);
	printf("vkCreateInstance = %d, inst=%p\n", r, inst);
	if (r != 0) return 1;

	int (*pEnumPdevs)(VkInstance, uint32_t *, VkPhysicalDevice *) = gipa(inst, "vkEnumeratePhysicalDevices");
	uint32_t n = 4; VkPhysicalDevice pdevs[4];
	r = pEnumPdevs(inst, &n, pdevs);
	printf("vkEnumeratePhysicalDevices = %d, count=%u\n", r, n);
	if (r != 0 || n == 0) return 1;
	VkPhysicalDevice pdev = pdevs[0];

	/* Check what GetPhysicalDeviceFeatures2 / Properties2 returns for hidden feature structs */
	void (*pGetFeats2)(VkPhysicalDevice, void *) = gipa(inst, "vkGetPhysicalDeviceFeatures2");
	void (*pGetProps2)(VkPhysicalDevice, void *) = gipa(inst, "vkGetPhysicalDeviceProperties2");

	struct { uint32_t sType; void *pNext; uint32_t xfb; uint32_t geomStreams; } f_xfb = { 1000028000, NULL, 0xdead, 0xdead };
	struct { uint32_t sType; void *pNext; uint32_t dynRend; } f_dr = { 1000044003, &f_xfb, 0xdead };
	struct { uint32_t sType; void *pNext; uint32_t eds1; } f_eds1 = { 1000267000, &f_dr, 0xdead };
	struct { uint32_t sType; void *pNext; uint32_t eds2; uint32_t eds2Logic; uint32_t eds2Patch; } f_eds2 = { 1000377000, &f_eds1, 0xdead, 0xdead, 0xdead };
	struct { uint32_t sType; void *pNext; uint32_t maint4; } f_m4 = { 1000413000, &f_eds2, 0xdead };
	struct { uint32_t sType; void *pNext; uint32_t rect; uint32_t bres; uint32_t smooth; uint32_t srect; uint32_t sbres; uint32_t ssmooth; } f_lr = { 1000259000, &f_m4, 0xdead, 0xdead, 0xdead, 0xdead, 0xdead, 0xdead };
	struct { uint32_t sType; void *pNext; uint32_t vdiv; uint32_t vdiv0; } f_vd = { 1000190002, &f_lr, 0xdead, 0xdead };
	struct { uint32_t sType; void *pNext; uint32_t feats[55]; } f_root = { 1000059000, &f_vd, {0} };
	if (pGetFeats2) {
		pGetFeats2(pdev, &f_root);
		printf("=== Hidden VkPhysicalDeviceFeatures2 probe (0xdead = untouched/unrecognized) ===\n");
		printf("  VK_EXT_transform_feedback      : xfb=0x%x geomStreams=0x%x\n", f_xfb.xfb, f_xfb.geomStreams);
		printf("  VK_KHR_dynamic_rendering       : dynamicRendering=0x%x\n", f_dr.dynRend);
		printf("  VK_EXT_extended_dynamic_state  : eds1=0x%x\n", f_eds1.eds1);
		printf("  VK_EXT_extended_dynamic_state2 : eds2=0x%x logic=0x%x patch=0x%x\n", f_eds2.eds2, f_eds2.eds2Logic, f_eds2.eds2Patch);
		printf("  VK_KHR_maintenance4            : maintenance4=0x%x\n", f_m4.maint4);
		printf("  VK_EXT_line_rasterization      : rect=0x%x bres=0x%x smooth=0x%x\n", f_lr.rect, f_lr.bres, f_lr.smooth);
		printf("  VK_EXT_vertex_attrib_divisor   : inst=0x%x zero=0x%x\n", f_vd.vdiv, f_vd.vdiv0);
	}

	struct { uint32_t sType; void *pNext; uint32_t maxStreams; uint32_t maxBuffers; uint64_t maxBufSize; uint32_t maxDataSize; uint32_t maxStride; uint32_t maxBufDataSum; uint32_t queries; uint32_t streamsLines; uint32_t rastSelect; uint32_t draw; } p_xfb = { 1000028001, NULL, 0xdead, 0xdead, 0xdead, 0xdead, 0xdead, 0xdead, 0xdead, 0xdead, 0xdead, 0xdead };
	struct { uint32_t sType; void *pNext; uint32_t props[256]; } p_root = { 1000059001, &p_xfb, {0} };
	if (pGetProps2) {
		pGetProps2(pdev, &p_root);
		printf("  XFB props: maxStreams=0x%x maxBuffers=0x%x maxBufSize=0x%lx maxStride=0x%x draw=0x%x\n",
			p_xfb.maxStreams, p_xfb.maxBuffers, (unsigned long)p_xfb.maxBufSize, p_xfb.maxStride, p_xfb.draw);
	}

	/* Create device & check vkGetDeviceProcAddr vs dlsym */
	float prio = 1.0f;
	struct { uint32_t sType; const void *pNext; uint32_t flags; uint32_t qfi; uint32_t qcnt; const float *pPrio; } qci = { 2, NULL, 0, 0, 1, &prio };
	struct { uint32_t sType; const void *pNext; uint32_t flags; uint32_t qciCnt; const void *pQci; uint32_t lCnt; const void *pL; uint32_t eCnt; const char *const *pE; const void *pF; } dci = { 3, NULL, 0, 1, &qci, 0, NULL, 0, NULL, NULL };
	int (*pCreateDevice)(VkPhysicalDevice, const void *, const void *, VkDevice *) = gipa(inst, "vkCreateDevice");
	VkDevice dev = NULL;

	/* Try enabling hidden extensions directly to see if vkCreateDevice accepts or returns VK_ERROR_EXTENSION_NOT_PRESENT (-7) */
	const char *hidden_exts[] = {
		"VK_EXT_transform_feedback",
		"VK_KHR_dynamic_rendering",
		"VK_EXT_extended_dynamic_state",
		"VK_EXT_extended_dynamic_state2",
		"VK_EXT_line_rasterization",
		"VK_KHR_maintenance4",
		"VK_KHR_copy_commands2",
		"VK_EXT_private_data",
	};
	printf("=== Test vkCreateDevice accepting hidden extensions ===\n");
	for (size_t i = 0; i < sizeof(hidden_exts)/sizeof(hidden_exts[0]); i++) {
		const char *ex[1] = { hidden_exts[i] };
		dci.eCnt = 1; dci.pE = ex;
		VkDevice td = NULL;
		int dr = pCreateDevice(pdev, &dci, NULL, &td);
		printf("  enable %-34s -> VkResult=%d (%s)\n", hidden_exts[i], dr, dr == 0 ? "ACCEPTED!" : "rejected");
		if (dr == 0 && td) {
			void (*pDestroyDevice)(VkDevice, const void *) = gipa(inst, "vkDestroyDevice");
			pDestroyDevice(td, NULL);
		}
	}

	/* Create plain device and inspect vkGetDeviceProcAddr for hidden functions */
	dci.eCnt = 0; dci.pE = NULL;
	r = pCreateDevice(pdev, &dci, NULL, &dev);
	if (r == 0 && dev) {
		PFN_vkGetDeviceProcAddr gdpa = gipa(inst, "vkGetDeviceProcAddr");
		const char *fns[] = {
			"vkCmdBeginTransformFeedbackEXT",
			"vkCmdEndTransformFeedbackEXT",
			"vkCmdBindTransformFeedbackBuffersEXT",
			"vkCmdBeginRendering",
			"vkCmdBeginRenderingKHR",
			"vkCmdSetCullModeEXT",
			"vkCmdSetLineStippleEXT",
			"vkCmdCopyBuffer2KHR",
		};
		printf("=== vkGetDeviceProcAddr vs dlsym on plain VkDevice ===\n");
		for (size_t i = 0; i < sizeof(fns)/sizeof(fns[0]); i++) {
			printf("  %-38s gdpa=%p dlsym=%p\n", fns[i], gdpa(dev, fns[i]), dlsym(h, fns[i]));
		}
		void (*pDestroyDevice)(VkDevice, const void *) = gipa(inst, "vkDestroyDevice");
		pDestroyDevice(dev, NULL);
	}
	void (*pDestroyInstance)(VkInstance, const void *) = gipa(inst, "vkDestroyInstance");
	pDestroyInstance(inst, NULL);
	return 0;
}

#define _GNU_SOURCE
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

typedef uint32_t VkFlags;
typedef uint64_t VkFlags64;
typedef uint32_t VkBool32;
typedef uint64_t VkDeviceSize;
typedef int32_t  VkResult;
typedef void*    VkInstance;
typedef void*    VkPhysicalDevice;
typedef void*    VkDevice;
typedef void*    VkCommandBuffer;
typedef uint64_t VkDeviceMemory;
typedef uint64_t VkImage;
typedef uint64_t VkImageView;
typedef uint64_t VkBuffer;
typedef uint64_t VkBufferView;
typedef uint64_t VkSampler;
typedef uint64_t VkDescriptorSet;
typedef uint64_t VkDescriptorUpdateTemplate;
typedef uint64_t VkShaderModule;
typedef uint64_t VkPipeline;
typedef uint64_t VkPipelineLayout;
typedef uint64_t VkPipelineCache;
typedef uint64_t VkRenderPass;
typedef uint64_t VkFramebuffer;
typedef void (*PFN_vkVoidFunction)(void);

#define VK_SUCCESS 0
#define VK_INCOMPLETE 5
#define VK_ERROR_INITIALIZATION_FAILED (-3)
#define VK_ERROR_FORMAT_NOT_SUPPORTED (-11)
#define VK_TRUE 1
#define VK_FALSE 0
#define VK_ATTACHMENT_UNUSED (~0u)
#define VK_MAX_EXTENSION_NAME_SIZE 256

#define VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO 1
#define VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO 3
#define VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO 5
#define VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO 12
#define VK_STRUCTURE_TYPE_BUFFER_VIEW_CREATE_INFO 13
#define VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO 14
#define VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO 15
#define VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO 16
#define VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO 18
#define VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO 28
#define VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO 29
#define VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO 31
#define VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET 35
#define VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO 37
#define VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO 38
#define VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO 43
#define VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO 47
#define VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO 48
#define VK_STRUCTURE_TYPE_RENDERING_INFO_KHR 1000044000
#define VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO_KHR 1000044001
#define VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR 1000044002
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES_KHR 1000044003
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2 1000059001
#define VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2 1000059002
#define VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2 1000059003
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2 1000059004
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO 1000071000
#define VK_STRUCTURE_TYPE_EXTERNAL_IMAGE_FORMAT_PROPERTIES 1000071001
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_BUFFER_INFO 1000071002
#define VK_STRUCTURE_TYPE_EXTERNAL_BUFFER_PROPERTIES 1000071003
#define VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO 1000072000
#define VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO 1000072001
#define VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO 1000072002
#define VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR 1000074000
#define VK_STRUCTURE_TYPE_MEMORY_FD_PROPERTIES_KHR 1000074001
#define VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR 1000074002
#define VK_STRUCTURE_TYPE_DRM_FORMAT_MODIFIER_PROPERTIES_LIST_EXT 1000158000
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_DRM_FORMAT_MODIFIER_INFO_EXT 1000158002
#define VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_LIST_CREATE_INFO_EXT 1000158003
#define VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_EXPLICIT_CREATE_INFO_EXT 1000158004
#define VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_PROPERTIES_EXT 1000158005
#define VK_STRUCTURE_TYPE_DRM_FORMAT_MODIFIER_PROPERTIES_LIST_2_EXT 1000158006
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT 1000286000
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_PROPERTIES_EXT 1000286001
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRM_PROPERTIES_EXT 1000353000
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_5_FEATURES_KHR 1000470000
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_5_PROPERTIES_KHR 1000470001
#define VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO_KHR 1000470005
#define VK_STRUCTURE_TYPE_BUFFER_USAGE_FLAGS_2_CREATE_INFO_KHR 1000470006

#define VK_IMAGE_TILING_OPTIMAL 0
#define VK_IMAGE_TILING_LINEAR  1
#define VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT 1000158000

#define VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT   0x00000001u
#define VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT 0x00000200u
#define VK_EXTERNAL_MEMORY_FEATURE_EXPORTABLE_BIT      0x00000002u
#define VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT      0x00000004u

typedef struct VkBaseInStructure { uint32_t sType; const struct VkBaseInStructure *pNext; } VkBaseInStructure;
typedef struct VkBaseOutStructure { uint32_t sType; struct VkBaseOutStructure *pNext; } VkBaseOutStructure;

typedef PFN_vkVoidFunction (*PFN_vkGetInstanceProcAddr)(VkInstance, const char*);
typedef PFN_vkVoidFunction (*PFN_vkGetDeviceProcAddr)(VkDevice, const char*);
typedef PFN_vkVoidFunction (*PFN_GetPhysicalDeviceProcAddr)(VkInstance, const char*);

typedef struct {
	uint32_t sType;
	const void *pNext;
	int function;
	union {
		struct VkLayerInstanceLink_ {
			struct VkLayerInstanceLink_ *pNext;
			PFN_vkGetInstanceProcAddr pfnNextGetInstanceProcAddr;
			PFN_GetPhysicalDeviceProcAddr pfnNextGetPhysicalDeviceProcAddr;
		} *pLayerInfo;
		void *pad;
	} u;
} VkLayerInstanceCreateInfo;

typedef struct {
	uint32_t sType;
	const void *pNext;
	int function;
	union {
		struct VkLayerDeviceLink_ {
			struct VkLayerDeviceLink_ *pNext;
			PFN_vkGetInstanceProcAddr pfnNextGetInstanceProcAddr;
			PFN_vkGetDeviceProcAddr pfnNextGetDeviceProcAddr;
		} *pLayerInfo;
		void *pad;
	} u;
} VkLayerDeviceCreateInfo;

typedef struct {
	uint32_t sType;
	uint32_t loaderLayerInterfaceVersion;
	PFN_vkGetInstanceProcAddr pfnGetInstanceProcAddr;
	PFN_vkGetDeviceProcAddr pfnGetDeviceProcAddr;
	PFN_GetPhysicalDeviceProcAddr pfnGetPhysicalDeviceProcAddr;
} VkNegotiateLayerInterface;

typedef struct { char extensionName[VK_MAX_EXTENSION_NAME_SIZE]; uint32_t specVersion; } VkExtensionProperties;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; const void *pApplicationInfo; uint32_t enabledLayerCount; const char *const *ppEnabledLayerNames; uint32_t enabledExtensionCount; const char *const *ppEnabledExtensionNames; } VkInstanceCreateInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; uint32_t queueCreateInfoCount; const void *pQueueCreateInfos; uint32_t enabledLayerCount; const char *const *ppEnabledLayerNames; uint32_t enabledExtensionCount; const char *const *ppEnabledExtensionNames; const void *pEnabledFeatures; } VkDeviceCreateInfo;

typedef struct { uint32_t sType; void *pNext; VkBool32 hasPrimary; VkBool32 hasRender; int64_t primaryMajor; int64_t primaryMinor; int64_t renderMajor; int64_t renderMinor; } VkPhysicalDeviceDrmPropertiesEXT;
typedef struct { uint32_t sType; void *pNext; VkBool32 robustBufferAccess2; VkBool32 robustImageAccess2; VkBool32 nullDescriptor; } VkPhysicalDeviceRobustness2FeaturesEXT;
typedef struct { uint32_t sType; void *pNext; VkDeviceSize robustStorageBufferAccessSizeAlignment; VkDeviceSize robustUniformBufferAccessSizeAlignment; } VkPhysicalDeviceRobustness2PropertiesEXT;
typedef struct { uint32_t sType; void *pNext; VkBool32 dynamicRendering; } VkPhysicalDeviceDynamicRenderingFeaturesKHR;
typedef struct { uint32_t sType; void *pNext; VkBool32 maintenance5; } VkPhysicalDeviceMaintenance5FeaturesKHR;
typedef struct { uint32_t sType; void *pNext; VkBool32 f[6]; } VkPhysicalDeviceMaintenance5PropertiesKHR;
typedef struct { uint32_t sType; const void *pNext; uint64_t flags; } VkFlags2CreateInfo;

typedef struct { VkFlags linearTilingFeatures; VkFlags optimalTilingFeatures; VkFlags bufferFeatures; } VkFormatProperties;
typedef struct { uint32_t sType; void *pNext; VkFormatProperties formatProperties; } VkFormatProperties2;
typedef struct { uint64_t drmFormatModifier; uint32_t drmFormatModifierPlaneCount; VkFlags drmFormatModifierTilingFeatures; } VkDrmFormatModifierPropertiesEXT;
typedef struct { uint32_t sType; void *pNext; uint32_t drmFormatModifierCount; VkDrmFormatModifierPropertiesEXT *pDrmFormatModifierProperties; } VkDrmFormatModifierPropertiesListEXT;
typedef struct { uint64_t drmFormatModifier; uint32_t drmFormatModifierPlaneCount; VkFlags64 drmFormatModifierTilingFeatures; } VkDrmFormatModifierProperties2EXT;
typedef struct { uint32_t sType; void *pNext; uint32_t drmFormatModifierCount; VkDrmFormatModifierProperties2EXT *pDrmFormatModifierProperties; } VkDrmFormatModifierPropertiesList2EXT;
typedef struct { uint32_t sType; const void *pNext; uint64_t drmFormatModifier; uint32_t sharingMode; uint32_t queueFamilyIndexCount; const uint32_t *pQueueFamilyIndices; } VkPhysicalDeviceImageDrmFormatModifierInfoEXT;
typedef struct { uint32_t sType; void *pNext; uint64_t drmFormatModifier; } VkImageDrmFormatModifierPropertiesEXT;

typedef struct { uint32_t externalMemoryFeatures; uint32_t exportFromImportedHandleTypes; uint32_t compatibleHandleTypes; } VkExternalMemoryProperties;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; VkFlags usage; uint32_t handleType; } VkPhysicalDeviceExternalBufferInfo;
typedef struct { uint32_t sType; void *pNext; VkExternalMemoryProperties externalMemoryProperties; } VkExternalBufferProperties;
typedef struct { uint32_t sType; const void *pNext; uint32_t handleType; } VkPhysicalDeviceExternalImageFormatInfo;
typedef struct { uint32_t sType; void *pNext; VkExternalMemoryProperties externalMemoryProperties; } VkExternalImageFormatProperties;
typedef struct { uint32_t sType; const void *pNext; uint32_t format; uint32_t type; uint32_t tiling; VkFlags usage; VkFlags flags; } VkPhysicalDeviceImageFormatInfo2;
typedef struct { uint32_t width, height, depth; } VkExtent3D;
typedef struct { int32_t x, y; } VkOffset2D;
typedef struct { uint32_t width, height; } VkExtent2D;
typedef struct { VkOffset2D offset; VkExtent2D extent; } VkRect2D;
typedef struct { VkExtent3D maxExtent; uint32_t maxMipLevels; uint32_t maxArrayLayers; VkFlags sampleCounts; VkDeviceSize maxResourceSize; } VkImageFormatProperties;
typedef struct { uint32_t sType; void *pNext; VkImageFormatProperties imageFormatProperties; } VkImageFormatProperties2;

typedef struct { uint32_t sType; const void *pNext; uint32_t handleTypes; } VkExternalMemoryBufferCreateInfo;
typedef struct { uint32_t sType; const void *pNext; uint32_t handleTypes; } VkExternalMemoryImageCreateInfo;
typedef struct { uint32_t sType; const void *pNext; uint32_t handleTypes; } VkExportMemoryAllocateInfo;
typedef struct { uint32_t sType; const void *pNext; uint32_t handleType; int fd; } VkImportMemoryFdInfoKHR;
typedef struct { uint32_t sType; void *pNext; uint32_t memoryTypeBits; } VkMemoryFdPropertiesKHR;
typedef struct { uint32_t sType; const void *pNext; VkDeviceMemory memory; uint32_t handleType; } VkMemoryGetFdInfoKHR;
typedef struct { uint32_t sType; const void *pNext; VkDeviceSize allocationSize; uint32_t memoryTypeIndex; } VkMemoryAllocateInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; VkDeviceSize size; VkFlags usage; uint32_t sharingMode; uint32_t queueFamilyIndexCount; const uint32_t *pQueueFamilyIndices; } VkBufferCreateInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; uint32_t imageType; uint32_t format; VkExtent3D extent; uint32_t mipLevels; uint32_t arrayLayers; uint32_t samples; uint32_t tiling; VkFlags usage; uint32_t sharingMode; uint32_t queueFamilyIndexCount; const uint32_t *pQueueFamilyIndices; uint32_t initialLayout; } VkImageCreateInfo;
typedef struct { VkDeviceSize size; VkDeviceSize alignment; uint32_t memoryTypeBits; } VkMemoryRequirements;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; VkBuffer buffer; uint32_t format; VkDeviceSize offset; VkDeviceSize range; } VkBufferViewCreateInfo;
typedef struct { uint32_t r, g, b, a; } VkComponentMapping;
typedef struct { VkFlags aspectMask; uint32_t baseMipLevel; uint32_t levelCount; uint32_t baseArrayLayer; uint32_t layerCount; } VkImageSubresourceRange;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; VkImage image; uint32_t viewType; uint32_t format; VkComponentMapping components; VkImageSubresourceRange subresourceRange; } VkImageViewCreateInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; uint32_t magFilter, minFilter, mipmapMode, addressModeU, addressModeV, addressModeW; float mipLodBias; VkBool32 anisotropyEnable; float maxAnisotropy; VkBool32 compareEnable; uint32_t compareOp; float minLod, maxLod; uint32_t borderColor; VkBool32 unnormalizedCoordinates; } VkSamplerCreateInfo;

typedef struct { VkSampler sampler; VkImageView imageView; uint32_t imageLayout; } VkDescriptorImageInfo;
typedef struct { VkBuffer buffer; VkDeviceSize offset; VkDeviceSize range; } VkDescriptorBufferInfo;
typedef struct {
	uint32_t sType; const void *pNext; VkDescriptorSet dstSet; uint32_t dstBinding;
	uint32_t dstArrayElement; uint32_t descriptorCount; uint32_t descriptorType;
	const VkDescriptorImageInfo *pImageInfo;
	const VkDescriptorBufferInfo *pBufferInfo;
	const VkBufferView *pTexelBufferView;
} VkWriteDescriptorSet;

typedef struct {
	uint32_t dstBinding; uint32_t dstArrayElement; uint32_t descriptorCount;
	uint32_t descriptorType; size_t offset; size_t stride;
} VkDescriptorUpdateTemplateEntry;
typedef struct {
	uint32_t sType; const void *pNext; VkFlags flags;
	uint32_t descriptorUpdateEntryCount;
	const VkDescriptorUpdateTemplateEntry *pDescriptorUpdateEntries;
	uint32_t templateType; uint64_t descriptorSetLayout;
	uint32_t pipelineBindPoint; VkPipelineLayout pipelineLayout; uint32_t set;
} VkDescriptorUpdateTemplateCreateInfo;

typedef struct { uint32_t sType; const void *pNext; VkFlags flags; size_t codeSize; const uint32_t *pCode; } VkShaderModuleCreateInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; uint32_t stage; VkShaderModule module; const char *pName; const void *pSpecializationInfo; } VkPipelineShaderStageCreateInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; uint32_t rasterizationSamples; } VkPipelineMultisampleStateCreateInfo_Head;
typedef struct {
	uint32_t sType; const void *pNext; VkFlags flags; uint32_t stageCount;
	const VkPipelineShaderStageCreateInfo *pStages;
	const void *pVertexInputState; const void *pInputAssemblyState;
	const void *pTessellationState; const void *pViewportState;
	const void *pRasterizationState; const void *pMultisampleState;
	const void *pDepthStencilState; const void *pColorBlendState;
	const void *pDynamicState;
	VkPipelineLayout layout; VkRenderPass renderPass; uint32_t subpass;
	VkPipeline basePipelineHandle; int32_t basePipelineIndex;
} VkGraphicsPipelineCreateInfo;
typedef struct {
	uint32_t sType; const void *pNext; VkFlags flags;
	VkPipelineShaderStageCreateInfo stage; VkPipelineLayout layout;
	VkPipeline basePipelineHandle; int32_t basePipelineIndex;
} VkComputePipelineCreateInfo;
typedef struct {
	uint32_t sType; const void *pNext; uint32_t viewMask;
	uint32_t colorAttachmentCount; const uint32_t *pColorAttachmentFormats;
	uint32_t depthAttachmentFormat; uint32_t stencilAttachmentFormat;
} VkPipelineRenderingCreateInfo;

typedef union { float float32[4]; int32_t int32[4]; uint32_t uint32[4]; } VkClearColorValue;
typedef struct { float depth; uint32_t stencil; } VkClearDepthStencilValue;
typedef union { VkClearColorValue color; VkClearDepthStencilValue depthStencil; } VkClearValue;
typedef struct {
	uint32_t sType; const void *pNext; VkImageView imageView; uint32_t imageLayout;
	uint32_t resolveMode; VkImageView resolveImageView; uint32_t resolveImageLayout;
	uint32_t loadOp; uint32_t storeOp; VkClearValue clearValue;
} VkRenderingAttachmentInfo;
typedef struct {
	uint32_t sType; const void *pNext; VkFlags flags;
	VkRect2D renderArea; uint32_t layerCount; uint32_t viewMask;
	uint32_t colorAttachmentCount; const VkRenderingAttachmentInfo *pColorAttachments;
	const VkRenderingAttachmentInfo *pDepthAttachment;
	const VkRenderingAttachmentInfo *pStencilAttachment;
} VkRenderingInfo;

typedef struct {
	VkFlags flags; uint32_t format; uint32_t samples;
	uint32_t loadOp; uint32_t storeOp; uint32_t stencilLoadOp; uint32_t stencilStoreOp;
	uint32_t initialLayout; uint32_t finalLayout;
} VkAttachmentDescription;
typedef struct { uint32_t attachment; uint32_t layout; } VkAttachmentReference;
typedef struct {
	VkFlags flags; uint32_t pipelineBindPoint;
	uint32_t inputAttachmentCount; const VkAttachmentReference *pInputAttachments;
	uint32_t colorAttachmentCount; const VkAttachmentReference *pColorAttachments;
	const VkAttachmentReference *pResolveAttachments;
	const VkAttachmentReference *pDepthStencilAttachment;
	uint32_t preserveAttachmentCount; const uint32_t *pPreserveAttachments;
} VkSubpassDescription;
typedef struct {
	uint32_t sType; const void *pNext; VkFlags flags;
	uint32_t attachmentCount; const VkAttachmentDescription *pAttachments;
	uint32_t subpassCount; const VkSubpassDescription *pSubpasses;
	uint32_t dependencyCount; const void *pDependencies;
} VkRenderPassCreateInfo;
typedef struct {
	uint32_t sType; const void *pNext; VkFlags flags;
	VkRenderPass renderPass; uint32_t attachmentCount; const VkImageView *pAttachments;
	uint32_t width; uint32_t height; uint32_t layers;
} VkFramebufferCreateInfo;
typedef struct {
	uint32_t sType; const void *pNext;
	VkRenderPass renderPass; VkFramebuffer framebuffer;
	VkRect2D renderArea; uint32_t clearValueCount; const VkClearValue *pClearValues;
} VkRenderPassBeginInfo;

static int g_dbg = -1;
static int dbg_on(void) {
	if (g_dbg < 0) g_dbg = (getenv("MALEOON_ZINK_LAYER_DEBUG") != NULL);
	return g_dbg;
}
#define DLOG(fmt, ...) do { if (dbg_on()) fprintf(stderr, "[MALEOON-VK-LAYER] " fmt "\n", ##__VA_ARGS__); } while (0)

/* Resource trackers per device */
#define MAX_IMGS 2048
#define MAX_VIEWS 4096
#define MAX_RPS 512
#define MAX_FBS 512
#define MAX_TMPLS 512

typedef struct { VkImage img; uint32_t format, samples, width, height; } ImgMeta;
typedef struct { VkImageView view; VkImage img; uint32_t format, samples, width, height; } ViewMeta;
typedef struct {
	uint32_t n_color;
	uint32_t c_fmt[8];
	uint32_t c_samp[8];
	uint32_t c_load[8];
	uint32_t c_store[8];
	uint32_t c_lay[8];
	uint32_t ds_fmt;
	uint32_t ds_samp;
	uint32_t d_load, d_store, s_load, s_store;
	uint32_t ds_lay;
} RpKey;
typedef struct { RpKey key; VkRenderPass rp; } RpCacheEntry;
typedef struct {
	VkRenderPass rp;
	uint32_t n_att;
	VkImageView views[9];
	uint32_t width, height, layers;
	VkFramebuffer fb;
} FbCacheEntry;
typedef struct {
	VkDescriptorUpdateTemplate tmpl;
	uint32_t count;
	VkDescriptorUpdateTemplateEntry *entries;
	size_t max_bytes;
} TmplMeta;

typedef struct {
	void *key;
	PFN_vkGetInstanceProcAddr next_gipa;
	VkResult (*DestroyInstance)(VkInstance, const void*);
	VkResult (*EnumerateDeviceExtensionProperties)(VkPhysicalDevice, const char*, uint32_t*, VkExtensionProperties*);
	void (*GetPhysicalDeviceProperties)(VkPhysicalDevice, void*);
	void (*GetPhysicalDeviceProperties2)(VkPhysicalDevice, VkBaseOutStructure*);
	void (*GetPhysicalDeviceProperties2KHR)(VkPhysicalDevice, VkBaseOutStructure*);
	void (*GetPhysicalDeviceFeatures2)(VkPhysicalDevice, VkBaseOutStructure*);
	void (*GetPhysicalDeviceFeatures2KHR)(VkPhysicalDevice, VkBaseOutStructure*);
	void (*GetPhysicalDeviceFormatProperties)(VkPhysicalDevice, uint32_t, VkFormatProperties*);
	void (*GetPhysicalDeviceFormatProperties2)(VkPhysicalDevice, uint32_t, VkFormatProperties2*);
	void (*GetPhysicalDeviceFormatProperties2KHR)(VkPhysicalDevice, uint32_t, VkFormatProperties2*);
	void (*GetPhysicalDeviceExternalBufferProperties)(VkPhysicalDevice, const VkPhysicalDeviceExternalBufferInfo*, VkExternalBufferProperties*);
	void (*GetPhysicalDeviceExternalBufferPropertiesKHR)(VkPhysicalDevice, const VkPhysicalDeviceExternalBufferInfo*, VkExternalBufferProperties*);
	VkResult (*GetPhysicalDeviceImageFormatProperties2)(VkPhysicalDevice, const VkPhysicalDeviceImageFormatInfo2*, VkImageFormatProperties2*);
	VkResult (*GetPhysicalDeviceImageFormatProperties2KHR)(VkPhysicalDevice, const VkPhysicalDeviceImageFormatInfo2*, VkImageFormatProperties2*);
} InstTable;

typedef struct {
	void *key;
	VkDevice dev;
	PFN_vkGetDeviceProcAddr next_gdpa;
	pthread_mutex_t mu;
	void (*DestroyDevice)(VkDevice, const void*);
	VkResult (*CreateImage)(VkDevice, const VkImageCreateInfo*, const void*, VkImage*);
	void (*DestroyImage)(VkDevice, VkImage, const void*);
	VkResult (*CreateImageView)(VkDevice, const VkImageViewCreateInfo*, const void*, VkImageView*);
	void (*DestroyImageView)(VkDevice, VkImageView, const void*);
	VkResult (*CreateBuffer)(VkDevice, const VkBufferCreateInfo*, const void*, VkBuffer*);
	VkResult (*AllocateMemory)(VkDevice, const VkMemoryAllocateInfo*, const void*, VkDeviceMemory*);
	VkResult (*GetMemoryFdKHR)(VkDevice, const VkMemoryGetFdInfoKHR*, int*);
	VkResult (*GetMemoryFdPropertiesKHR)(VkDevice, uint32_t, int, VkMemoryFdPropertiesKHR*);
	void (*UpdateDescriptorSets)(VkDevice, uint32_t, const VkWriteDescriptorSet*, uint32_t, const void*);
	VkResult (*CreateDescriptorUpdateTemplate)(VkDevice, const VkDescriptorUpdateTemplateCreateInfo*, const void*, VkDescriptorUpdateTemplate*);
	VkResult (*CreateDescriptorUpdateTemplateKHR)(VkDevice, const VkDescriptorUpdateTemplateCreateInfo*, const void*, VkDescriptorUpdateTemplate*);
	void (*DestroyDescriptorUpdateTemplate)(VkDevice, VkDescriptorUpdateTemplate, const void*);
	void (*DestroyDescriptorUpdateTemplateKHR)(VkDevice, VkDescriptorUpdateTemplate, const void*);
	void (*UpdateDescriptorSetWithTemplate)(VkDevice, VkDescriptorSet, VkDescriptorUpdateTemplate, const void*);
	void (*UpdateDescriptorSetWithTemplateKHR)(VkDevice, VkDescriptorSet, VkDescriptorUpdateTemplate, const void*);
	VkResult (*CreateShaderModule)(VkDevice, const VkShaderModuleCreateInfo*, const void*, VkShaderModule*);
	void (*DestroyShaderModule)(VkDevice, VkShaderModule, const void*);
	VkResult (*CreateGraphicsPipelines)(VkDevice, VkPipelineCache, uint32_t, const VkGraphicsPipelineCreateInfo*, const void*, VkPipeline*);
	VkResult (*CreateComputePipelines)(VkDevice, VkPipelineCache, uint32_t, const VkComputePipelineCreateInfo*, const void*, VkPipeline*);
	VkResult (*CreateRenderPass)(VkDevice, const VkRenderPassCreateInfo*, const void*, VkRenderPass*);
	void (*DestroyRenderPass)(VkDevice, VkRenderPass, const void*);
	VkResult (*CreateFramebuffer)(VkDevice, const VkFramebufferCreateInfo*, const void*, VkFramebuffer*);
	void (*DestroyFramebuffer)(VkDevice, VkFramebuffer, const void*);
	void (*CmdBeginRenderPass)(VkCommandBuffer, const VkRenderPassBeginInfo*, uint32_t);
	void (*CmdEndRenderPass)(VkCommandBuffer);
	void (*CmdBindIndexBuffer)(VkCommandBuffer, VkBuffer, VkDeviceSize, uint32_t);
	void (*CmdBindVertexBuffers)(VkCommandBuffer, uint32_t, uint32_t, const VkBuffer*, const VkDeviceSize*);
	void (*CmdBindVertexBuffers2)(VkCommandBuffer, uint32_t, uint32_t, const VkBuffer*, const VkDeviceSize*, const VkDeviceSize*, const VkDeviceSize*);
	void (*CmdBindVertexBuffers2EXT)(VkCommandBuffer, uint32_t, uint32_t, const VkBuffer*, const VkDeviceSize*, const VkDeviceSize*, const VkDeviceSize*);
	void (*GetImageSubresourceLayout)(VkDevice, VkImage, const void*, void*);

	/* Dummy resources for nullDescriptor emulation */
	VkBuffer dummy_buf;
	VkDeviceMemory dummy_buf_mem;
	VkBufferView dummy_buf_view;
	VkImage dummy_img;
	VkDeviceMemory dummy_img_mem;
	VkImageView dummy_img_view;
	VkSampler dummy_sampler;

	/* Caches for dynamic_rendering & template nullDescriptor */
	ImgMeta imgs[MAX_IMGS];
	ViewMeta views[MAX_VIEWS];
	RpCacheEntry rps[MAX_RPS];
	uint32_t n_rps;
	FbCacheEntry fbs[MAX_FBS];
	uint32_t n_fbs;
	TmplMeta tmpls[MAX_TMPLS];
} DevTable;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static InstTable g_insts[16];
static DevTable  g_devs[32];

static inline void *dispatch_key(void *obj) { return *(void **)obj; }

static InstTable *find_inst(void *obj) {
	void *k = dispatch_key(obj);
	pthread_mutex_lock(&g_lock);
	for (int i = 0; i < 16; i++)
		if (g_insts[i].key == k) { pthread_mutex_unlock(&g_lock); return &g_insts[i]; }
	pthread_mutex_unlock(&g_lock);
	return NULL;
}
static DevTable *find_dev(void *obj) {
	void *k = dispatch_key(obj);
	pthread_mutex_lock(&g_lock);
	for (int i = 0; i < 32; i++)
		if (g_devs[i].key == k) { pthread_mutex_unlock(&g_lock); return &g_devs[i]; }
	pthread_mutex_unlock(&g_lock);
	return NULL;
}

static const VkExtensionProperties g_extra_exts[] = {
	{ "VK_EXT_physical_device_drm", 1 },
	{ "VK_EXT_external_memory_dma_buf", 1 },
	{ "VK_EXT_image_drm_format_modifier", 2 },
	{ "VK_EXT_robustness2", 1 },
	{ "VK_KHR_dynamic_rendering", 1 },
	{ "VK_KHR_maintenance5", 1 },
};

static bool is_hidden_ext(const char *name) {
	return strcmp(name, "VK_KHR_vulkan_memory_model") == 0;
}
static bool is_extra_ext(const char *name) {
	for (size_t i = 0; i < sizeof(g_extra_exts)/sizeof(g_extra_exts[0]); i++)
		if (strcmp(name, g_extra_exts[i].extensionName) == 0) return true;
	return false;
}

static VkResult layer_CreateInstance(const VkInstanceCreateInfo *pCreateInfo, const void *pAlloc, VkInstance *pInstance) {
	VkLayerInstanceCreateInfo *lci = (VkLayerInstanceCreateInfo *)pCreateInfo->pNext;
	while (lci && !(lci->sType == VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO && lci->function == 0))
		lci = (VkLayerInstanceCreateInfo *)lci->pNext;
	if (!lci || !lci->u.pLayerInfo) return VK_ERROR_INITIALIZATION_FAILED;

	PFN_vkGetInstanceProcAddr next_gipa = lci->u.pLayerInfo->pfnNextGetInstanceProcAddr;
	lci->u.pLayerInfo = lci->u.pLayerInfo->pNext;

	VkResult (*next_create)(const VkInstanceCreateInfo*, const void*, VkInstance*) =
		(void*)next_gipa(NULL, "vkCreateInstance");
	VkResult r = next_create(pCreateInfo, pAlloc, pInstance);
	if (r != VK_SUCCESS) return r;

	pthread_mutex_lock(&g_lock);
	for (int i = 0; i < 16; i++) {
		if (!g_insts[i].key) {
			InstTable *t = &g_insts[i];
			memset(t, 0, sizeof(*t));
			t->key = dispatch_key(*pInstance);
			t->next_gipa = next_gipa;
			t->DestroyInstance = (void*)next_gipa(*pInstance, "vkDestroyInstance");
			t->EnumerateDeviceExtensionProperties = (void*)next_gipa(*pInstance, "vkEnumerateDeviceExtensionProperties");
			t->GetPhysicalDeviceProperties = (void*)next_gipa(*pInstance, "vkGetPhysicalDeviceProperties");
			t->GetPhysicalDeviceProperties2 = (void*)next_gipa(*pInstance, "vkGetPhysicalDeviceProperties2");
			t->GetPhysicalDeviceProperties2KHR = (void*)next_gipa(*pInstance, "vkGetPhysicalDeviceProperties2KHR");
			t->GetPhysicalDeviceFeatures2 = (void*)next_gipa(*pInstance, "vkGetPhysicalDeviceFeatures2");
			t->GetPhysicalDeviceFeatures2KHR = (void*)next_gipa(*pInstance, "vkGetPhysicalDeviceFeatures2KHR");
			t->GetPhysicalDeviceFormatProperties = (void*)next_gipa(*pInstance, "vkGetPhysicalDeviceFormatProperties");
			t->GetPhysicalDeviceFormatProperties2 = (void*)next_gipa(*pInstance, "vkGetPhysicalDeviceFormatProperties2");
			t->GetPhysicalDeviceFormatProperties2KHR = (void*)next_gipa(*pInstance, "vkGetPhysicalDeviceFormatProperties2KHR");
			t->GetPhysicalDeviceExternalBufferProperties = (void*)next_gipa(*pInstance, "vkGetPhysicalDeviceExternalBufferProperties");
			t->GetPhysicalDeviceExternalBufferPropertiesKHR = (void*)next_gipa(*pInstance, "vkGetPhysicalDeviceExternalBufferPropertiesKHR");
			t->GetPhysicalDeviceImageFormatProperties2 = (void*)next_gipa(*pInstance, "vkGetPhysicalDeviceImageFormatProperties2");
			t->GetPhysicalDeviceImageFormatProperties2KHR = (void*)next_gipa(*pInstance, "vkGetPhysicalDeviceImageFormatProperties2KHR");
			break;
		}
	}
	pthread_mutex_unlock(&g_lock);
	DLOG("CreateInstance ok");
	return VK_SUCCESS;
}

static void layer_DestroyInstance(VkInstance instance, const void *pAlloc) {
	if (!instance) return;
	InstTable *t = find_inst(instance);
	if (t && t->DestroyInstance) t->DestroyInstance(instance, pAlloc);
	if (t) { pthread_mutex_lock(&g_lock); t->key = NULL; pthread_mutex_unlock(&g_lock); }
}

static VkResult layer_EnumerateDeviceExtensionProperties(VkPhysicalDevice pdev, const char *pLayerName, uint32_t *pCount, VkExtensionProperties *pProps) {
	if (pLayerName && strcmp(pLayerName, "VK_LAYER_MALEOON_zink") == 0) {
		uint32_t n = sizeof(g_extra_exts)/sizeof(g_extra_exts[0]);
		if (!pProps) { *pCount = n; return VK_SUCCESS; }
		uint32_t c = *pCount < n ? *pCount : n;
		memcpy(pProps, g_extra_exts, c * sizeof(VkExtensionProperties));
		*pCount = c;
		return c < n ? VK_INCOMPLETE : VK_SUCCESS;
	}
	InstTable *t = find_inst(pdev);
	if (!t || !t->EnumerateDeviceExtensionProperties) return VK_ERROR_INITIALIZATION_FAILED;

	uint32_t down_cnt = 0;
	VkResult r = t->EnumerateDeviceExtensionProperties(pdev, pLayerName, &down_cnt, NULL);
	if (r != VK_SUCCESS) return r;

	VkExtensionProperties *down = calloc(down_cnt + 1, sizeof(*down));
	if (!down) return VK_ERROR_INITIALIZATION_FAILED;
	r = t->EnumerateDeviceExtensionProperties(pdev, pLayerName, &down_cnt, down);
	if (r != VK_SUCCESS && r != VK_INCOMPLETE) { free(down); return r; }

	uint32_t kept = 0;
	for (uint32_t i = 0; i < down_cnt; i++) {
		if (!pLayerName && is_hidden_ext(down[i].extensionName)) continue;
		down[kept++] = down[i];
	}
	down_cnt = kept;

	uint32_t extra_n = 0;
	VkExtensionProperties extra[8];
	if (!pLayerName) {
		for (size_t e = 0; e < sizeof(g_extra_exts)/sizeof(g_extra_exts[0]); e++) {
			bool found = false;
			for (uint32_t i = 0; i < down_cnt; i++)
				if (strcmp(down[i].extensionName, g_extra_exts[e].extensionName) == 0) { found = true; break; }
			if (!found) extra[extra_n++] = g_extra_exts[e];
		}
	}

	uint32_t total = down_cnt + extra_n;
	if (!pProps) { *pCount = total; free(down); return VK_SUCCESS; }
	uint32_t out = 0;
	for (uint32_t i = 0; i < down_cnt && out < *pCount; i++) pProps[out++] = down[i];
	for (uint32_t i = 0; i < extra_n && out < *pCount; i++) pProps[out++] = extra[i];
	free(down);
	*pCount = out;
	return out < total ? VK_INCOMPLETE : VK_SUCCESS;
}

static void fill_extra_props(VkBaseOutStructure *pNext) {
	for (VkBaseOutStructure *n = pNext; n; n = n->pNext) {
		if (n->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRM_PROPERTIES_EXT) {
			VkPhysicalDeviceDrmPropertiesEXT *dp = (VkPhysicalDeviceDrmPropertiesEXT *)n;
			struct stat st;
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
		} else if (n->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_PROPERTIES_EXT) {
			VkPhysicalDeviceRobustness2PropertiesEXT *rp = (VkPhysicalDeviceRobustness2PropertiesEXT *)n;
			rp->robustStorageBufferAccessSizeAlignment = 4;
			rp->robustUniformBufferAccessSizeAlignment = 256;
		} else if (n->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_5_PROPERTIES_KHR) {
			VkPhysicalDeviceMaintenance5PropertiesKHR *mp = (VkPhysicalDeviceMaintenance5PropertiesKHR *)n;
			memset(mp->f, 0, sizeof(mp->f));
		}
	}
}

static void fill_extra_features(VkBaseOutStructure *pNext) {
	for (VkBaseOutStructure *n = pNext; n; n = n->pNext) {
		if (n->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT) {
			VkPhysicalDeviceRobustness2FeaturesEXT *rf = (VkPhysicalDeviceRobustness2FeaturesEXT *)n;
			rf->robustBufferAccess2 = VK_FALSE;
			rf->robustImageAccess2 = VK_FALSE;
			rf->nullDescriptor = VK_TRUE;
		} else if (n->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES_KHR) {
			VkPhysicalDeviceDynamicRenderingFeaturesKHR *df = (VkPhysicalDeviceDynamicRenderingFeaturesKHR *)n;
			df->dynamicRendering = VK_TRUE;
		} else if (n->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_5_FEATURES_KHR) {
			VkPhysicalDeviceMaintenance5FeaturesKHR *mf = (VkPhysicalDeviceMaintenance5FeaturesKHR *)n;
			mf->maintenance5 = VK_TRUE;
		} else if (n->sType == 51) { /* VkPhysicalDeviceVulkan12Features: disable vulkanMemoryModel (indices 39,40,41) */
			uint32_t *f12 = (uint32_t *)((uint8_t *)n + 16);
			f12[39] = 0; f12[40] = 0; f12[41] = 0;
		} else if (n->sType == 1000211000) { /* VkPhysicalDeviceVulkanMemoryModelFeatures */
			uint32_t *fm = (uint32_t *)((uint8_t *)n + 16);
			fm[0] = 0; fm[1] = 0; fm[2] = 0;
		}
	}
}

static void layer_GetPhysicalDeviceFeatures2(VkPhysicalDevice pdev, VkBaseOutStructure *pFeats) {
	InstTable *t = find_inst(pdev);
	if (t && t->GetPhysicalDeviceFeatures2) t->GetPhysicalDeviceFeatures2(pdev, pFeats);
	((uint32_t *)((uint8_t *)pFeats + 16))[4] = 0; /* disable geometryShader to avoid Zink's provoking-vertex GS */
	fill_extra_features(pFeats->pNext);
}
static void layer_GetPhysicalDeviceFeatures2KHR(VkPhysicalDevice pdev, VkBaseOutStructure *pFeats) {
	InstTable *t = find_inst(pdev);
	if (t && t->GetPhysicalDeviceFeatures2KHR) t->GetPhysicalDeviceFeatures2KHR(pdev, pFeats);
	else if (t && t->GetPhysicalDeviceFeatures2) t->GetPhysicalDeviceFeatures2(pdev, pFeats);
	((uint32_t *)((uint8_t *)pFeats + 16))[4] = 0; /* disable geometryShader to avoid Zink's provoking-vertex GS */
	fill_extra_features(pFeats->pNext);
}
static void layer_GetPhysicalDeviceProperties(VkPhysicalDevice pdev, void *pProps) {
	InstTable *t = find_inst(pdev);
	if (t && t->GetPhysicalDeviceProperties) t->GetPhysicalDeviceProperties(pdev, pProps);
}
static void layer_GetPhysicalDeviceProperties2(VkPhysicalDevice pdev, VkBaseOutStructure *pProps) {
	InstTable *t = find_inst(pdev);
	if (t && t->GetPhysicalDeviceProperties2) t->GetPhysicalDeviceProperties2(pdev, pProps);
	fill_extra_props(pProps->pNext);
}
static void layer_GetPhysicalDeviceProperties2KHR(VkPhysicalDevice pdev, VkBaseOutStructure *pProps) {
	InstTable *t = find_inst(pdev);
	if (t && t->GetPhysicalDeviceProperties2KHR) t->GetPhysicalDeviceProperties2KHR(pdev, pProps);
	else if (t && t->GetPhysicalDeviceProperties2) t->GetPhysicalDeviceProperties2(pdev, pProps);
	fill_extra_props(pProps->pNext);
}

static void fill_drm_mod_props(VkFormatProperties2 *pProps) {
	VkFlags lin = pProps->formatProperties.linearTilingFeatures;
	for (VkBaseOutStructure *n = pProps->pNext; n; n = n->pNext) {
		if (n->sType == VK_STRUCTURE_TYPE_DRM_FORMAT_MODIFIER_PROPERTIES_LIST_EXT) {
			VkDrmFormatModifierPropertiesListEXT *l = (VkDrmFormatModifierPropertiesListEXT *)n;
			if (lin == 0) { l->drmFormatModifierCount = 0; continue; }
			if (!l->pDrmFormatModifierProperties) l->drmFormatModifierCount = 1;
			else if (l->drmFormatModifierCount >= 1) {
				l->drmFormatModifierCount = 1;
				l->pDrmFormatModifierProperties[0].drmFormatModifier = 0;
				l->pDrmFormatModifierProperties[0].drmFormatModifierPlaneCount = 1;
				l->pDrmFormatModifierProperties[0].drmFormatModifierTilingFeatures = lin;
			}
		} else if (n->sType == VK_STRUCTURE_TYPE_DRM_FORMAT_MODIFIER_PROPERTIES_LIST_2_EXT) {
			VkDrmFormatModifierPropertiesList2EXT *l = (VkDrmFormatModifierPropertiesList2EXT *)n;
			if (lin == 0) { l->drmFormatModifierCount = 0; continue; }
			if (!l->pDrmFormatModifierProperties) l->drmFormatModifierCount = 1;
			else if (l->drmFormatModifierCount >= 1) {
				l->drmFormatModifierCount = 1;
				l->pDrmFormatModifierProperties[0].drmFormatModifier = 0;
				l->pDrmFormatModifierProperties[0].drmFormatModifierPlaneCount = 1;
				l->pDrmFormatModifierProperties[0].drmFormatModifierTilingFeatures = lin;
			}
		}
	}
}
static void fixup_fmt_props(uint32_t fmt, VkFormatProperties *fp) {
	if (fmt == 58 || fmt == 64) {
		fp->linearTilingFeatures = 0;
		fp->optimalTilingFeatures = 0;
	}
}
static void layer_GetPhysicalDeviceFormatProperties(VkPhysicalDevice pdev, uint32_t fmt, VkFormatProperties *pProps) {
	InstTable *t = find_inst(pdev);
	if (t && t->GetPhysicalDeviceFormatProperties) t->GetPhysicalDeviceFormatProperties(pdev, fmt, pProps);
	fixup_fmt_props(fmt, pProps);
}
static void layer_GetPhysicalDeviceFormatProperties2(VkPhysicalDevice pdev, uint32_t fmt, VkFormatProperties2 *pProps) {
	InstTable *t = find_inst(pdev);
	if (t && t->GetPhysicalDeviceFormatProperties2) t->GetPhysicalDeviceFormatProperties2(pdev, fmt, pProps);
	fixup_fmt_props(fmt, &pProps->formatProperties);
	fill_drm_mod_props(pProps);
}
static void layer_GetPhysicalDeviceFormatProperties2KHR(VkPhysicalDevice pdev, uint32_t fmt, VkFormatProperties2 *pProps) {
	InstTable *t = find_inst(pdev);
	if (t && t->GetPhysicalDeviceFormatProperties2KHR) t->GetPhysicalDeviceFormatProperties2KHR(pdev, fmt, pProps);
	else if (t && t->GetPhysicalDeviceFormatProperties2) t->GetPhysicalDeviceFormatProperties2(pdev, fmt, pProps);
	fixup_fmt_props(fmt, &pProps->formatProperties);
	fill_drm_mod_props(pProps);
}

static void layer_GetPhysicalDeviceExternalBufferProperties(VkPhysicalDevice pdev, const VkPhysicalDeviceExternalBufferInfo *pInfo, VkExternalBufferProperties *pProps) {
	InstTable *t = find_inst(pdev);
	if (pInfo->handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT ||
	    pInfo->handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT) {
		pProps->externalMemoryProperties.externalMemoryFeatures =
			VK_EXTERNAL_MEMORY_FEATURE_EXPORTABLE_BIT | VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT;
		pProps->externalMemoryProperties.exportFromImportedHandleTypes =
			VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT | VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
		pProps->externalMemoryProperties.compatibleHandleTypes =
			VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT | VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
		return;
	}
	if (t && t->GetPhysicalDeviceExternalBufferProperties)
		t->GetPhysicalDeviceExternalBufferProperties(pdev, pInfo, pProps);
}

static VkResult layer_GetPhysicalDeviceImageFormatProperties2_common(
	VkPhysicalDevice pdev, const VkPhysicalDeviceImageFormatInfo2 *pInfo,
	VkImageFormatProperties2 *pProps, bool khr)
{
	InstTable *t = find_inst(pdev);
	VkPhysicalDeviceImageFormatInfo2 info = *pInfo;
	VkPhysicalDeviceExternalImageFormatInfo ext_info;
	bool has_ext_mem = false;
	for (const VkBaseInStructure *n = pInfo->pNext; n; n = n->pNext) {
		if (n->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_DRM_FORMAT_MODIFIER_INFO_EXT) {
			const VkPhysicalDeviceImageDrmFormatModifierInfoEXT *mi = (const void *)n;
			if (mi->drmFormatModifier != 0) return VK_ERROR_FORMAT_NOT_SUPPORTED;
		} else if (n->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO) {
			const VkPhysicalDeviceExternalImageFormatInfo *ei = (const void *)n;
			if (ei->handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT ||
			    ei->handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT)
				has_ext_mem = true;
		}
	}
	if (info.tiling == VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT) info.tiling = VK_IMAGE_TILING_LINEAR;
	if (has_ext_mem) {
		ext_info.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO;
		ext_info.pNext = NULL;
		ext_info.handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
		info.pNext = &ext_info;
	} else {
		info.pNext = NULL;
	}
	VkResult r = (khr && t->GetPhysicalDeviceImageFormatProperties2KHR)
		? t->GetPhysicalDeviceImageFormatProperties2KHR(pdev, &info, pProps)
		: t->GetPhysicalDeviceImageFormatProperties2(pdev, &info, pProps);
	if (r == VK_SUCCESS && has_ext_mem) {
		for (VkBaseOutStructure *n = pProps->pNext; n; n = n->pNext) {
			if (n->sType == VK_STRUCTURE_TYPE_EXTERNAL_IMAGE_FORMAT_PROPERTIES) {
				VkExternalImageFormatProperties *ep = (void *)n;
				ep->externalMemoryProperties.externalMemoryFeatures =
					VK_EXTERNAL_MEMORY_FEATURE_EXPORTABLE_BIT | VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT;
				ep->externalMemoryProperties.exportFromImportedHandleTypes =
					VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT | VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
				ep->externalMemoryProperties.compatibleHandleTypes =
					VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT | VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
			}
		}
	}
	return r;
}
static VkResult layer_GetPhysicalDeviceImageFormatProperties2(VkPhysicalDevice pdev, const VkPhysicalDeviceImageFormatInfo2 *pInfo, VkImageFormatProperties2 *pProps) {
	return layer_GetPhysicalDeviceImageFormatProperties2_common(pdev, pInfo, pProps, false);
}
static VkResult layer_GetPhysicalDeviceImageFormatProperties2KHR(VkPhysicalDevice pdev, const VkPhysicalDeviceImageFormatInfo2 *pInfo, VkImageFormatProperties2 *pProps) {
	return layer_GetPhysicalDeviceImageFormatProperties2_common(pdev, pInfo, pProps, true);
}

static VkResult layer_CreateDevice(VkPhysicalDevice pdev, const VkDeviceCreateInfo *pCreateInfo, const void *pAlloc, VkDevice *pDevice) {
	VkLayerDeviceCreateInfo *lci = (VkLayerDeviceCreateInfo *)pCreateInfo->pNext;
	while (lci && !(lci->sType == VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO && lci->function == 0))
		lci = (VkLayerDeviceCreateInfo *)lci->pNext;
	if (!lci || !lci->u.pLayerInfo) return VK_ERROR_INITIALIZATION_FAILED;

	PFN_vkGetInstanceProcAddr next_gipa = lci->u.pLayerInfo->pfnNextGetInstanceProcAddr;
	PFN_vkGetDeviceProcAddr next_gdpa = lci->u.pLayerInfo->pfnNextGetDeviceProcAddr;
	lci->u.pLayerInfo = lci->u.pLayerInfo->pNext;

	VkDeviceCreateInfo dci = *pCreateInfo;
	const char **exts = calloc(pCreateInfo->enabledExtensionCount + 3, sizeof(char*));
	uint32_t out_n = 0;
	bool has_extmem = false, has_extmem_fd = false;
	for (uint32_t i = 0; i < pCreateInfo->enabledExtensionCount; i++) {
		const char *e = pCreateInfo->ppEnabledExtensionNames[i];
		if (is_extra_ext(e)) continue;
		if (strcmp(e, "VK_KHR_external_memory") == 0) has_extmem = true;
		if (strcmp(e, "VK_KHR_external_memory_fd") == 0) has_extmem_fd = true;
		exts[out_n++] = e;
	}
	if (!has_extmem) exts[out_n++] = "VK_KHR_external_memory";
	if (!has_extmem_fd) exts[out_n++] = "VK_KHR_external_memory_fd";
	dci.enabledExtensionCount = out_n;
	dci.ppEnabledExtensionNames = exts;

	struct { VkBaseOutStructure *prev; VkBaseOutStructure *node; } unlinked[8];
	int n_unlinked = 0;
	while (dci.pNext &&
	       (((const VkBaseInStructure *)dci.pNext)->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT ||
	        ((const VkBaseInStructure *)dci.pNext)->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES_KHR ||
	        ((const VkBaseInStructure *)dci.pNext)->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_5_FEATURES_KHR))
		dci.pNext = ((const VkBaseInStructure *)dci.pNext)->pNext;
	for (VkBaseOutStructure *cur = (VkBaseOutStructure *)dci.pNext; cur && cur->pNext; ) {
		uint32_t st = cur->pNext->sType;
		if ((st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT ||
		     st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES_KHR ||
		     st == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_5_FEATURES_KHR) && n_unlinked < 8) {
			unlinked[n_unlinked].prev = cur;
			unlinked[n_unlinked].node = cur->pNext;
			n_unlinked++;
			cur->pNext = cur->pNext->pNext;
		} else {
			cur = cur->pNext;
		}
	}

	VkResult (*next_create)(VkPhysicalDevice, const VkDeviceCreateInfo*, const void*, VkDevice*) =
		(void*)next_gipa(NULL, "vkCreateDevice");
	VkResult r = next_create(pdev, &dci, pAlloc, pDevice);
	for (int i = n_unlinked - 1; i >= 0; i--) unlinked[i].prev->pNext = unlinked[i].node;
	free(exts);
	if (r != VK_SUCCESS) { DLOG("CreateDevice failed: %d", r); return r; }

	pthread_mutex_lock(&g_lock);
	DevTable *created_t = NULL;
	for (int i = 0; i < 32; i++) {
		if (!g_devs[i].key) {
			DevTable *t = &g_devs[i];
			memset(t, 0, sizeof(*t));
			pthread_mutex_init(&t->mu, NULL);
			t->key = dispatch_key(*pDevice);
			t->dev = *pDevice;
			t->next_gdpa = next_gdpa;
			t->DestroyDevice = (void*)next_gdpa(*pDevice, "vkDestroyDevice");
			t->CreateImage = (void*)next_gdpa(*pDevice, "vkCreateImage");
			t->DestroyImage = (void*)next_gdpa(*pDevice, "vkDestroyImage");
			t->CreateImageView = (void*)next_gdpa(*pDevice, "vkCreateImageView");
			t->DestroyImageView = (void*)next_gdpa(*pDevice, "vkDestroyImageView");
			t->CreateBuffer = (void*)next_gdpa(*pDevice, "vkCreateBuffer");
			t->AllocateMemory = (void*)next_gdpa(*pDevice, "vkAllocateMemory");
			t->GetMemoryFdKHR = (void*)next_gdpa(*pDevice, "vkGetMemoryFdKHR");
			t->GetMemoryFdPropertiesKHR = (void*)next_gdpa(*pDevice, "vkGetMemoryFdPropertiesKHR");
			t->UpdateDescriptorSets = (void*)next_gdpa(*pDevice, "vkUpdateDescriptorSets");
			t->CreateDescriptorUpdateTemplate = (void*)next_gdpa(*pDevice, "vkCreateDescriptorUpdateTemplate");
			t->CreateDescriptorUpdateTemplateKHR = (void*)next_gdpa(*pDevice, "vkCreateDescriptorUpdateTemplateKHR");
			t->DestroyDescriptorUpdateTemplate = (void*)next_gdpa(*pDevice, "vkDestroyDescriptorUpdateTemplate");
			t->DestroyDescriptorUpdateTemplateKHR = (void*)next_gdpa(*pDevice, "vkDestroyDescriptorUpdateTemplateKHR");
			t->UpdateDescriptorSetWithTemplate = (void*)next_gdpa(*pDevice, "vkUpdateDescriptorSetWithTemplate");
			t->UpdateDescriptorSetWithTemplateKHR = (void*)next_gdpa(*pDevice, "vkUpdateDescriptorSetWithTemplateKHR");
			t->CreateShaderModule = (void*)next_gdpa(*pDevice, "vkCreateShaderModule");
			t->DestroyShaderModule = (void*)next_gdpa(*pDevice, "vkDestroyShaderModule");
			t->CreateGraphicsPipelines = (void*)next_gdpa(*pDevice, "vkCreateGraphicsPipelines");
			t->CreateComputePipelines = (void*)next_gdpa(*pDevice, "vkCreateComputePipelines");
			t->CreateRenderPass = (void*)next_gdpa(*pDevice, "vkCreateRenderPass");
			t->DestroyRenderPass = (void*)next_gdpa(*pDevice, "vkDestroyRenderPass");
			t->CreateFramebuffer = (void*)next_gdpa(*pDevice, "vkCreateFramebuffer");
			t->DestroyFramebuffer = (void*)next_gdpa(*pDevice, "vkDestroyFramebuffer");
			t->CmdBeginRenderPass = (void*)next_gdpa(*pDevice, "vkCmdBeginRenderPass");
			t->CmdEndRenderPass = (void*)next_gdpa(*pDevice, "vkCmdEndRenderPass");
			t->CmdBindIndexBuffer = (void*)next_gdpa(*pDevice, "vkCmdBindIndexBuffer");
			t->CmdBindVertexBuffers = (void*)next_gdpa(*pDevice, "vkCmdBindVertexBuffers");
			t->CmdBindVertexBuffers2 = (void*)next_gdpa(*pDevice, "vkCmdBindVertexBuffers2");
			t->CmdBindVertexBuffers2EXT = (void*)next_gdpa(*pDevice, "vkCmdBindVertexBuffers2EXT");
			t->GetImageSubresourceLayout = (void*)next_gdpa(*pDevice, "vkGetImageSubresourceLayout");
			created_t = t;
			break;
		}
	}
	pthread_mutex_unlock(&g_lock);

	if (created_t) {
		VkDevice dev = *pDevice;
		void (*GetBufReq)(VkDevice, VkBuffer, VkMemoryRequirements*) = (void*)next_gdpa(dev, "vkGetBufferMemoryRequirements");
		VkResult (*BindBuf)(VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize) = (void*)next_gdpa(dev, "vkBindBufferMemory");
		VkResult (*CreateBufView)(VkDevice, const VkBufferViewCreateInfo*, const void*, VkBufferView*) = (void*)next_gdpa(dev, "vkCreateBufferView");
		void (*GetImgReq)(VkDevice, VkImage, VkMemoryRequirements*) = (void*)next_gdpa(dev, "vkGetImageMemoryRequirements");
		VkResult (*BindImg)(VkDevice, VkImage, VkDeviceMemory, VkDeviceSize) = (void*)next_gdpa(dev, "vkBindImageMemory");
		VkResult (*CreateSampler)(VkDevice, const VkSamplerCreateInfo*, const void*, VkSampler*) = (void*)next_gdpa(dev, "vkCreateSampler");
		VkResult (*MapMem)(VkDevice, VkDeviceMemory, VkDeviceSize, VkDeviceSize, VkFlags, void**) = (void*)next_gdpa(dev, "vkMapMemory");
		void (*UnmapMem)(VkDevice, VkDeviceMemory) = (void*)next_gdpa(dev, "vkUnmapMemory");

		VkBufferCreateInfo bci = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = 4096, .usage = 0x3Eu };
		if (created_t->CreateBuffer(dev, &bci, NULL, &created_t->dummy_buf) == VK_SUCCESS) {
			VkMemoryRequirements mr = {0};
			GetBufReq(dev, created_t->dummy_buf, &mr);
			VkMemoryAllocateInfo mai = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size, .memoryTypeIndex = 0 };
			if (created_t->AllocateMemory(dev, &mai, NULL, &created_t->dummy_buf_mem) == VK_SUCCESS) {
				void *p = NULL;
				if (MapMem && MapMem(dev, created_t->dummy_buf_mem, 0, mr.size, 0, &p) == VK_SUCCESS && p) {
					memset(p, 0, mr.size); UnmapMem(dev, created_t->dummy_buf_mem);
				}
				BindBuf(dev, created_t->dummy_buf, created_t->dummy_buf_mem, 0);
				VkBufferViewCreateInfo bvci = { .sType = VK_STRUCTURE_TYPE_BUFFER_VIEW_CREATE_INFO, .buffer = created_t->dummy_buf, .format = 37, .offset = 0, .range = 4096 };
				if (CreateBufView) CreateBufView(dev, &bvci, NULL, &created_t->dummy_buf_view);
			}
		}
		VkImageCreateInfo ici = {
			.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = 1, .format = 37,
			.extent = {1, 1, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = 1,
			.tiling = VK_IMAGE_TILING_LINEAR, .usage = 0x1Eu
		};
		if (created_t->CreateImage(dev, &ici, NULL, &created_t->dummy_img) == VK_SUCCESS) {
			VkMemoryRequirements mr = {0};
			GetImgReq(dev, created_t->dummy_img, &mr);
			VkMemoryAllocateInfo mai = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size, .memoryTypeIndex = 0 };
			if (created_t->AllocateMemory(dev, &mai, NULL, &created_t->dummy_img_mem) == VK_SUCCESS) {
				void *p = NULL;
				if (MapMem && MapMem(dev, created_t->dummy_img_mem, 0, mr.size, 0, &p) == VK_SUCCESS && p) {
					memset(p, 0, mr.size); UnmapMem(dev, created_t->dummy_img_mem);
				}
				BindImg(dev, created_t->dummy_img, created_t->dummy_img_mem, 0);
				VkImageViewCreateInfo ivci = {
					.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = created_t->dummy_img,
					.viewType = 1, .format = 37, .subresourceRange = {1, 0, 1, 0, 1}
				};
				created_t->CreateImageView(dev, &ivci, NULL, &created_t->dummy_img_view);
			}
		}
		if (CreateSampler) {
			VkSamplerCreateInfo sci = { .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, .maxLod = 1.0f };
			CreateSampler(dev, &sci, NULL, &created_t->dummy_sampler);
		}
		DLOG("CreateDevice ok");
	}
	return VK_SUCCESS;
}

static void layer_DestroyDevice(VkDevice dev, const void *pAlloc) {
	if (!dev) return;
	DevTable *t = find_dev(dev);
	if (t) {
		for (uint32_t i = 0; i < t->n_fbs; i++)
			if (t->fbs[i].fb && t->DestroyFramebuffer) t->DestroyFramebuffer(dev, t->fbs[i].fb, NULL);
		for (uint32_t i = 0; i < t->n_rps; i++)
			if (t->rps[i].rp && t->DestroyRenderPass) t->DestroyRenderPass(dev, t->rps[i].rp, NULL);
		for (int i = 0; i < MAX_TMPLS; i++) {
			free(t->tmpls[i].entries);
			t->tmpls[i].entries = NULL;
		}
		if (t->DestroyDevice) t->DestroyDevice(dev, pAlloc);
		pthread_mutex_lock(&g_lock); t->key = NULL; pthread_mutex_unlock(&g_lock);
	}
}

static uint32_t translate_ht(uint32_t ht) {
	if (ht & VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT) {
		ht &= ~VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
		ht |= VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
	}
	return ht;
}

static VkResult layer_CreateImage(VkDevice dev, const VkImageCreateInfo *pCreateInfo, const void *pAlloc, VkImage *pImage) {
	DevTable *t = find_dev(dev);
	VkImageCreateInfo ci = *pCreateInfo;
	VkExternalMemoryImageCreateInfo emi;
	bool need_rewrite = (ci.tiling == VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT);
	for (const VkBaseInStructure *n = ci.pNext; n; n = n->pNext) {
		if (n->sType == VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO ||
		    n->sType == VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_LIST_CREATE_INFO_EXT ||
		    n->sType == VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_EXPLICIT_CREATE_INFO_EXT)
			need_rewrite = true;
	}
	VkResult r;
	if (!need_rewrite) {
		r = t->CreateImage(dev, pCreateInfo, pAlloc, pImage);
	} else {
		if (ci.tiling == VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT) ci.tiling = VK_IMAGE_TILING_LINEAR;
		struct { uint8_t buf[256]; } copies[8];
		int ncopies = 0;
		const void *head = NULL;
		VkBaseOutStructure **tail = (VkBaseOutStructure **)&head;
		for (const VkBaseInStructure *n = pCreateInfo->pNext; n; n = n->pNext) {
			if (n->sType == VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_LIST_CREATE_INFO_EXT ||
			    n->sType == VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_EXPLICIT_CREATE_INFO_EXT)
				continue;
			if (n->sType == VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO) {
				emi = *(const VkExternalMemoryImageCreateInfo *)n;
				emi.pNext = NULL;
				emi.handleTypes = translate_ht(emi.handleTypes);
				*tail = (VkBaseOutStructure *)&emi;
				tail = &((VkBaseOutStructure *)&emi)->pNext;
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
		r = t->CreateImage(dev, &ci, pAlloc, pImage);
	}
	if (r == VK_SUCCESS && pImage && *pImage) {
		if (need_rewrite)
			DLOG("CreateImage(ext/mod) fmt=%u %ux%u tiling=%u->%u usage=0x%x img=%llx",
			     pCreateInfo->format, pCreateInfo->extent.width, pCreateInfo->extent.height,
			     pCreateInfo->tiling, ci.tiling, pCreateInfo->usage, (unsigned long long)*pImage);
		pthread_mutex_lock(&t->mu);
		for (int i = 0; i < MAX_IMGS; i++) {
			if (!t->imgs[i].img) {
				t->imgs[i].img = *pImage;
				t->imgs[i].format = pCreateInfo->format;
				t->imgs[i].samples = pCreateInfo->samples ? pCreateInfo->samples : 1;
				t->imgs[i].width = pCreateInfo->extent.width;
				t->imgs[i].height = pCreateInfo->extent.height;
				break;
			}
		}
		pthread_mutex_unlock(&t->mu);
	}
	return r;
}

static void layer_DestroyImage(VkDevice dev, VkImage image, const void *pAlloc) {
	DevTable *t = find_dev(dev);
	if (t && image) {
		pthread_mutex_lock(&t->mu);
		for (int i = 0; i < MAX_IMGS; i++)
			if (t->imgs[i].img == image) { t->imgs[i].img = 0; break; }
		pthread_mutex_unlock(&t->mu);
	}
	if (t && t->DestroyImage) t->DestroyImage(dev, image, pAlloc);
}

static VkResult layer_CreateImageView(VkDevice dev, const VkImageViewCreateInfo *pInfo, const void *pAlloc, VkImageView *pView) {
	DevTable *t = find_dev(dev);
	VkResult r = t->CreateImageView(dev, pInfo, pAlloc, pView);
	if (r == VK_SUCCESS && pView && *pView) {
		pthread_mutex_lock(&t->mu);
		uint32_t samples = 1, w = 1, h = 1;
		for (int i = 0; i < MAX_IMGS; i++) {
			if (t->imgs[i].img == pInfo->image) {
				samples = t->imgs[i].samples;
				w = t->imgs[i].width >> pInfo->subresourceRange.baseMipLevel;
				h = t->imgs[i].height >> pInfo->subresourceRange.baseMipLevel;
				if (!w) w = 1; if (!h) h = 1;
				break;
			}
		}
		for (int i = 0; i < MAX_VIEWS; i++) {
			if (!t->views[i].view) {
				t->views[i].view = *pView;
				t->views[i].img = pInfo->image;
				t->views[i].format = pInfo->format;
				t->views[i].samples = samples;
				t->views[i].width = w;
				t->views[i].height = h;
				break;
			}
		}
		pthread_mutex_unlock(&t->mu);
	}
	return r;
}

static void layer_DestroyImageView(VkDevice dev, VkImageView view, const void *pAlloc) {
	DevTable *t = find_dev(dev);
	if (t && view) {
		pthread_mutex_lock(&t->mu);
		for (int i = 0; i < MAX_VIEWS; i++)
			if (t->views[i].view == view) { t->views[i].view = 0; break; }
		/* Evict any cached framebuffers referencing this destroyed imageView */
		for (uint32_t i = 0; i < t->n_fbs; ) {
			bool hit = false;
			for (uint32_t j = 0; j < t->fbs[i].n_att; j++)
				if (t->fbs[i].views[j] == view) { hit = true; break; }
			if (hit) {
				if (t->fbs[i].fb && t->DestroyFramebuffer)
					t->DestroyFramebuffer(dev, t->fbs[i].fb, NULL);
				t->fbs[i] = t->fbs[--t->n_fbs];
			} else i++;
		}
		pthread_mutex_unlock(&t->mu);
	}
	if (t && t->DestroyImageView) t->DestroyImageView(dev, view, pAlloc);
}

static VkResult layer_CreateBuffer(VkDevice dev, const VkBufferCreateInfo *pCreateInfo, const void *pAlloc, VkBuffer *pBuffer) {
	DevTable *t = find_dev(dev);
	VkBufferCreateInfo ci = *pCreateInfo;
	VkExternalMemoryBufferCreateInfo emb;
	bool need = false;
	bool has_emb = false;
	for (const VkBaseInStructure *n = ci.pNext; n; n = n->pNext) {
		if (n->sType == VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO) {
			emb = *(const VkExternalMemoryBufferCreateInfo *)n;
			has_emb = true;
			if (emb.handleTypes & VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT) need = true;
		} else if (n->sType == VK_STRUCTURE_TYPE_BUFFER_USAGE_FLAGS_2_CREATE_INFO_KHR) {
			ci.usage |= (VkFlags)((const VkFlags2CreateInfo *)n)->flags;
			need = true;
		}
	}
	if (!need) return t->CreateBuffer(dev, pCreateInfo, pAlloc, pBuffer);
	if (has_emb) {
		emb.handleTypes = translate_ht(emb.handleTypes);
		emb.pNext = NULL;
		ci.pNext = &emb;
	} else {
		ci.pNext = NULL;
	}
	return t->CreateBuffer(dev, &ci, pAlloc, pBuffer);
}

static VkResult layer_AllocateMemory(VkDevice dev, const VkMemoryAllocateInfo *pAllocInfo, const void *pAlloc, VkDeviceMemory *pMem) {
	DevTable *t = find_dev(dev);
	bool need = false;
	for (const VkBaseInStructure *n = pAllocInfo->pNext; n; n = n->pNext) {
		if (n->sType == VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO) {
			if (((const VkExportMemoryAllocateInfo *)n)->handleTypes & VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT) need = true;
		} else if (n->sType == VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR) {
			if (((const VkImportMemoryFdInfoKHR *)n)->handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT) need = true;
		}
	}
	if (!need) return t->AllocateMemory(dev, pAllocInfo, pAlloc, pMem);

	VkMemoryAllocateInfo ai = *pAllocInfo;
	struct { uint8_t buf[64]; } copies[8];
	int ncopies = 0;
	const void *head = NULL;
	VkBaseOutStructure **tail = (VkBaseOutStructure **)&head;
	for (const VkBaseInStructure *n = pAllocInfo->pNext; n && ncopies < 8; n = n->pNext) {
		memcpy(copies[ncopies].buf, n, 48);
		VkBaseOutStructure *c = (VkBaseOutStructure *)copies[ncopies].buf;
		c->pNext = NULL;
		if (c->sType == VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO)
			((VkExportMemoryAllocateInfo *)c)->handleTypes = translate_ht(((VkExportMemoryAllocateInfo *)c)->handleTypes);
		else if (c->sType == VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR)
			((VkImportMemoryFdInfoKHR *)c)->handleType = translate_ht(((VkImportMemoryFdInfoKHR *)c)->handleType);
		*tail = c; tail = &c->pNext; ncopies++;
	}
	ai.pNext = head;
	return t->AllocateMemory(dev, &ai, pAlloc, pMem);
}

static VkResult layer_GetMemoryFdKHR(VkDevice dev, const VkMemoryGetFdInfoKHR *pInfo, int *pFd) {
	DevTable *t = find_dev(dev);
	VkMemoryGetFdInfoKHR info = *pInfo;
	info.handleType = translate_ht(info.handleType);
	VkResult r = t->GetMemoryFdKHR(dev, &info, pFd);
	static int call_n = 0;
	call_n++;
	if (r == VK_SUCCESS && pFd && *pFd >= 0 && dbg_on() && (call_n == 1 || call_n == 15 || call_n == 30)) {
		uint32_t *m = mmap(NULL, 462848, PROT_READ, MAP_SHARED, *pFd, 0);
		if (m != MAP_FAILED) {
			int nz = 0, nrgb = 0;
			uint32_t sample0 = m[0], sample_mid = m[150 * 384 + 150];
			for (int i = 0; i < 300 * 384; i++) {
				if (m[i]) nz++;
				if (m[i] & 0x00ffffffu) nrgb++;
			}
			DLOG("DMA-BUF[%d] fd=%d nz=%d nrgb=%d p0=0x%08x pmid=0x%08x", call_n, *pFd, nz, nrgb, sample0, sample_mid);
			munmap(m, 462848);
		} else {
			DLOG("DMA-BUF[%d] fd=%d mmap failed", call_n, *pFd);
		}
	}
	return r;
}
static VkResult layer_GetMemoryFdPropertiesKHR(VkDevice dev, uint32_t handleType, int fd, VkMemoryFdPropertiesKHR *pProps) {
	DevTable *t = find_dev(dev);
	if (handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT) {
		pProps->memoryTypeBits = 0x3;
		return VK_SUCCESS;
	}
	if (t && t->GetMemoryFdPropertiesKHR)
		return t->GetMemoryFdPropertiesKHR(dev, handleType, fd, pProps);
	pProps->memoryTypeBits = 0x3;
	return VK_SUCCESS;
}
static VkResult layer_GetImageDrmFormatModifierPropertiesEXT(VkDevice dev, VkImage image, VkImageDrmFormatModifierPropertiesEXT *pProps) {
	(void)dev; (void)image;
	pProps->drmFormatModifier = 0;
	return VK_SUCCESS;
}

/* ---------------- Dynamic Rendering <-> VkRenderPass translation ---------------- */
static VkRenderPass get_or_create_rp(DevTable *t, const RpKey *k) {
	pthread_mutex_lock(&t->mu);
	for (uint32_t i = 0; i < t->n_rps; i++) {
		if (memcmp(&t->rps[i].key, k, sizeof(*k)) == 0) {
			VkRenderPass rp = t->rps[i].rp;
			pthread_mutex_unlock(&t->mu);
			return rp;
		}
	}
	pthread_mutex_unlock(&t->mu);

	VkAttachmentDescription atts[9];
	VkAttachmentReference crefs[8];
	VkAttachmentReference dsref;
	uint32_t n_att = 0;
	for (uint32_t i = 0; i < k->n_color && i < 8; i++) {
		if (k->c_fmt[i] == 0) {
			crefs[i].attachment = VK_ATTACHMENT_UNUSED;
			crefs[i].layout = 2;
		} else {
			atts[n_att] = (VkAttachmentDescription){
				.flags = 0,
				.format = k->c_fmt[i],
				.samples = k->c_samp[i] ? k->c_samp[i] : 1,
				.loadOp = k->c_load[i],
				.storeOp = k->c_store[i],
				.stencilLoadOp = 2, /* DONT_CARE */
				.stencilStoreOp = 1, /* DONT_CARE */
				.initialLayout = k->c_lay[i] ? k->c_lay[i] : 2, /* COLOR_ATTACHMENT_OPTIMAL */
				.finalLayout = k->c_lay[i] ? k->c_lay[i] : 2,
			};
			crefs[i].attachment = n_att;
			crefs[i].layout = k->c_lay[i] ? k->c_lay[i] : 2;
			n_att++;
		}
	}
	bool has_ds = (k->ds_fmt != 0);
	if (has_ds) {
		atts[n_att] = (VkAttachmentDescription){
			.flags = 0,
			.format = k->ds_fmt,
			.samples = k->ds_samp ? k->ds_samp : 1,
			.loadOp = k->d_load,
			.storeOp = k->d_store,
			.stencilLoadOp = k->s_load,
			.stencilStoreOp = k->s_store,
			.initialLayout = k->ds_lay ? k->ds_lay : 3, /* DEPTH_STENCIL_ATTACHMENT_OPTIMAL */
			.finalLayout = k->ds_lay ? k->ds_lay : 3,
		};
		dsref.attachment = n_att;
		dsref.layout = k->ds_lay ? k->ds_lay : 3;
		n_att++;
	}

	VkSubpassDescription sp = {
		.flags = 0, .pipelineBindPoint = 0,
		.colorAttachmentCount = k->n_color,
		.pColorAttachments = k->n_color ? crefs : NULL,
		.pDepthStencilAttachment = has_ds ? &dsref : NULL,
	};
	VkRenderPassCreateInfo rpci = {
		.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
		.attachmentCount = n_att,
		.pAttachments = n_att ? atts : NULL,
		.subpassCount = 1,
		.pSubpasses = &sp,
	};
	VkRenderPass rp = 0;
	VkResult r = t->CreateRenderPass(t->dev, &rpci, NULL, &rp);
	if (r != VK_SUCCESS) {
		DLOG("CreateRenderPass failed: %d (n_att=%u)", r, n_att);
		return 0;
	}
	pthread_mutex_lock(&t->mu);
	if (t->n_rps < MAX_RPS) {
		t->rps[t->n_rps].key = *k;
		t->rps[t->n_rps].rp = rp;
		t->n_rps++;
	}
	pthread_mutex_unlock(&t->mu);
	return rp;
}

static VkFramebuffer get_or_create_fb(DevTable *t, VkRenderPass rp, uint32_t n_att, const VkImageView *views, uint32_t w, uint32_t h, uint32_t layers) {
	pthread_mutex_lock(&t->mu);
	for (uint32_t i = 0; i < t->n_fbs; i++) {
		FbCacheEntry *e = &t->fbs[i];
		if (e->rp == rp && e->n_att == n_att && e->width == w && e->height == h && e->layers == layers &&
		    memcmp(e->views, views, n_att * sizeof(VkImageView)) == 0) {
			VkFramebuffer fb = e->fb;
			pthread_mutex_unlock(&t->mu);
			return fb;
		}
	}
	pthread_mutex_unlock(&t->mu);

	VkFramebufferCreateInfo fbci = {
		.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
		.renderPass = rp,
		.attachmentCount = n_att,
		.pAttachments = n_att ? views : NULL,
		.width = w ? w : 1,
		.height = h ? h : 1,
		.layers = layers ? layers : 1,
	};
	VkFramebuffer fb = 0;
	VkResult r = t->CreateFramebuffer(t->dev, &fbci, NULL, &fb);
	if (r != VK_SUCCESS) {
		DLOG("CreateFramebuffer failed: %d (w=%u h=%u n_att=%u)", r, w, h, n_att);
		return 0;
	}
	pthread_mutex_lock(&t->mu);
	if (t->n_fbs == MAX_FBS) {
		if (t->fbs[0].fb && t->DestroyFramebuffer) t->DestroyFramebuffer(t->dev, t->fbs[0].fb, NULL);
		memmove(&t->fbs[0], &t->fbs[1], (MAX_FBS - 1) * sizeof(FbCacheEntry));
		t->n_fbs--;
	}
	FbCacheEntry *e = &t->fbs[t->n_fbs++];
	e->rp = rp; e->n_att = n_att; e->width = w; e->height = h; e->layers = layers; e->fb = fb;
	memcpy(e->views, views, n_att * sizeof(VkImageView));
	pthread_mutex_unlock(&t->mu);
	return fb;
}

static bool lookup_view(DevTable *t, VkImageView view, ViewMeta *out) {
	pthread_mutex_lock(&t->mu);
	for (int i = 0; i < MAX_VIEWS; i++) {
		if (t->views[i].view == view) {
			*out = t->views[i];
			pthread_mutex_unlock(&t->mu);
			return true;
		}
	}
	pthread_mutex_unlock(&t->mu);
	return false;
}

static void layer_CmdBeginRenderingKHR(VkCommandBuffer cmd, const VkRenderingInfo *pInfo) {
	DLOG("CmdBeginRenderingKHR enter cmd=%p ncolor=%u", cmd, pInfo ? pInfo->colorAttachmentCount : 0);
	DevTable *t = find_dev(cmd);
	if (!t || !pInfo) return;
	RpKey k;
	memset(&k, 0, sizeof(k));
	VkImageView views[9];
	VkClearValue clears[9];
	memset(clears, 0, sizeof(clears));
	uint32_t n_att = 0;
	uint32_t fb_w = (uint32_t)(pInfo->renderArea.offset.x + (int32_t)pInfo->renderArea.extent.width);
	uint32_t fb_h = (uint32_t)(pInfo->renderArea.offset.y + (int32_t)pInfo->renderArea.extent.height);

	k.n_color = pInfo->colorAttachmentCount > 8 ? 8 : pInfo->colorAttachmentCount;
	for (uint32_t i = 0; i < k.n_color; i++) {
		const VkRenderingAttachmentInfo *a = &pInfo->pColorAttachments[i];
		if (!a->imageView) { k.c_fmt[i] = 0; continue; }
		ViewMeta vm = {0};
		if (!lookup_view(t, a->imageView, &vm)) {
			DLOG("CmdBeginRenderingKHR: unknown color view %llx", (unsigned long long)a->imageView);
			vm.format = 37; vm.samples = 1; vm.width = fb_w; vm.height = fb_h;
		}
		k.c_fmt[i] = vm.format;
		k.c_samp[i] = vm.samples;
		k.c_load[i] = a->loadOp;
		k.c_store[i] = a->storeOp;
		k.c_lay[i] = a->imageLayout;
		views[n_att] = a->imageView;
		clears[n_att] = a->clearValue;
		if (vm.width > fb_w) fb_w = vm.width;
		if (vm.height > fb_h) fb_h = vm.height;
		n_att++;
	}

	const VkRenderingAttachmentInfo *da = pInfo->pDepthAttachment;
	const VkRenderingAttachmentInfo *sa = pInfo->pStencilAttachment;
	if ((da && da->imageView) || (sa && sa->imageView)) {
		VkImageView dv = (da && da->imageView) ? da->imageView : sa->imageView;
		ViewMeta vm = {0};
		if (!lookup_view(t, dv, &vm)) { vm.format = 129; vm.samples = 1; vm.width = fb_w; vm.height = fb_h; }
		k.ds_fmt = vm.format;
		k.ds_samp = vm.samples;
		k.d_load = (da && da->imageView) ? da->loadOp : 2;
		k.d_store = (da && da->imageView) ? da->storeOp : 1;
		k.s_load = (sa && sa->imageView) ? sa->loadOp : 2;
		k.s_store = (sa && sa->imageView) ? sa->storeOp : 1;
		k.ds_lay = (da && da->imageView) ? da->imageLayout : sa->imageLayout;
		views[n_att] = dv;
		clears[n_att].depthStencil.depth = (da && da->imageView) ? da->clearValue.depthStencil.depth : 1.0f;
		clears[n_att].depthStencil.stencil = (sa && sa->imageView) ? sa->clearValue.depthStencil.stencil : 0;
		if (vm.width > fb_w) fb_w = vm.width;
		if (vm.height > fb_h) fb_h = vm.height;
		n_att++;
	}

	VkRenderPass rp = get_or_create_rp(t, &k);
	if (!rp) return;
	VkFramebuffer fb = get_or_create_fb(t, rp, n_att, views, fb_w, fb_h, pInfo->layerCount ? pInfo->layerCount : 1);
	if (!fb) return;

	VkRenderPassBeginInfo rpbi = {
		.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
		.renderPass = rp,
		.framebuffer = fb,
		.renderArea = pInfo->renderArea,
		.clearValueCount = n_att,
		.pClearValues = n_att ? clears : NULL,
	};
	DLOG("CmdBeginRenderingKHR -> rp=%llx fb=%llx (%ux%u c0:fmt=%u,ld=%u,st=%u,lay=%u ds:fmt=%u,dld=%u,dst=%u,lay=%u)",
	     (unsigned long long)rp, (unsigned long long)fb, fb_w, fb_h,
	     k.c_fmt[0], k.c_load[0], k.c_store[0], k.c_lay[0],
	     k.ds_fmt, k.d_load, k.d_store, k.ds_lay);
	t->CmdBeginRenderPass(cmd, &rpbi, 0 /* INLINE */);
}

static void layer_CmdEndRenderingKHR(VkCommandBuffer cmd) {
	DLOG("CmdEndRenderingKHR");
	DevTable *t = find_dev(cmd);
	if (t && t->CmdEndRenderPass) t->CmdEndRenderPass(cmd);
}

/* ---------------- SPIR-V varying widening (float/vec2/vec3 -> vec4) ----------------
 * Workaround for Huawei BiSheng GPU compiler (libbishenggpucompiler_v200.so.15) bug:
 * non-vec4 float varyings (Location-decorated VS Output / FS Input) compile to 0
 * and can corrupt neighboring FS outputs. Widening them to vec4 in SPIR-V fixes it.
 */
static uint32_t *widen_spirv_varyings(const uint32_t *in, size_t nwords, size_t *out_nwords) {
	if (nwords < 5 || in[0] != 0x07230203u) return NULL;
	uint32_t bound = in[3];
	if (bound == 0 || bound > 65536) return NULL;

	/* Pass 1: find execution model, float32/vec2/vec3/vec4 types, pointers, decorated Locations */
	int exec_model = -1; /* 0=Vertex, 4=Fragment */
	uint32_t f32_id = 0, vec4_id = 0;
	uint32_t ptr_in_vec4 = 0, ptr_out_vec4 = 0;
	uint8_t *vec_comps = calloc(bound, 1); /* 1=f32, 2=vec2, 3=vec3, 4=vec4 */
	uint32_t *ptr_elem = calloc(bound, sizeof(uint32_t));
	uint32_t *ptr_sc = calloc(bound, sizeof(uint32_t));
	uint8_t *has_loc = calloc(bound, 1);
	uint8_t *has_builtin = calloc(bound, 1);
	uint8_t *var_widen = calloc(bound, 1); /* 1, 2, or 3 = original component count */
	uint32_t *var_orig_type = calloc(bound, sizeof(uint32_t));
	uint32_t *var_sc = calloc(bound, sizeof(uint32_t));
	size_t types_end = 5;

	for (size_t i = 5; i < nwords; ) {
		uint32_t wc = in[i] >> 16, op = in[i] & 0xffffu;
		if (wc == 0 || i + wc > nwords) break;
		if (op == 15 && wc >= 2) exec_model = (int)in[i + 1]; /* OpEntryPoint */
		else if (op == 71 && wc >= 3 && in[i + 1] < bound) { /* OpDecorate */
			if (in[i + 2] == 30) has_loc[in[i + 1]] = 1;
			if (in[i + 2] == 11) has_builtin[in[i + 1]] = 1;
		} else if (op == 22 && wc == 3 && in[i + 2] == 32 && in[i + 1] < bound) { /* OpTypeFloat 32 */
			f32_id = in[i + 1];
			vec_comps[f32_id] = 1;
		} else if (op == 23 && wc == 4 && in[i + 1] < bound) { /* OpTypeVector */
			if (in[i + 2] == f32_id && in[i + 3] >= 2 && in[i + 3] <= 4) {
				vec_comps[in[i + 1]] = (uint8_t)in[i + 3];
				if (in[i + 3] == 4) vec4_id = in[i + 1];
			}
		} else if (op == 32 && wc == 4 && in[i + 1] < bound) { /* OpTypePointer */
			ptr_sc[in[i + 1]] = in[i + 2];
			ptr_elem[in[i + 1]] = in[i + 3];
			if (vec4_id && in[i + 3] == vec4_id) {
				if (in[i + 2] == 1) ptr_in_vec4 = in[i + 1];
				if (in[i + 2] == 3) ptr_out_vec4 = in[i + 1];
			}
		} else if (op == 59 && wc >= 4 && in[i + 2] < bound) { /* OpVariable */
			uint32_t ptype = in[i + 1], vid = in[i + 2], sc = in[i + 3];
			if (ptype < bound && ((exec_model == 0 && sc == 3) || (exec_model == 4 && sc == 1))) {
				uint32_t et = ptr_elem[ptype];
				if (has_loc[vid] && !has_builtin[vid] && et < bound && vec_comps[et] >= 1 && vec_comps[et] <= 3) {
					var_widen[vid] = vec_comps[et];
					var_orig_type[vid] = et;
					var_sc[vid] = sc;
				}
			}
		}
		if (op == 54 && types_end == 5) types_end = i; /* first OpFunction */
		i += wc;
	}

	bool any = false;
	if (f32_id && (exec_model == 0 || exec_model == 4)) {
		for (uint32_t id = 0; id < bound; id++) if (var_widen[id]) { any = true; break; }
	}
	if (!any) {
		free(vec_comps); free(ptr_elem); free(ptr_sc); free(has_loc);
		free(has_builtin); free(var_widen); free(var_orig_type); free(var_sc);
		return NULL;
	}

	/* Allocate any missing %vec4 / %ptr_vec4 types */
	uint32_t next_id = bound;
	bool emit_vec4 = false, emit_ptr_in = false, emit_ptr_out = false;
	if (!vec4_id) { vec4_id = next_id++; emit_vec4 = true; }
	if (exec_model == 4 && !ptr_in_vec4) { ptr_in_vec4 = next_id++; emit_ptr_in = true; }
	if (exec_model == 0 && !ptr_out_vec4) { ptr_out_vec4 = next_id++; emit_ptr_out = true; }

	/* Emit rewritten SPIR-V: place new types & widened OpVariables at types_end (after all OpType*, before OpFunction) */
	size_t cap = nwords * 2 + 128;
	uint32_t *out = malloc(cap * sizeof(uint32_t));
	size_t o = 0;
	for (size_t k = 0; k < 5; k++) out[o++] = in[k];

	for (size_t i = 5; i < nwords; ) {
		if (i == types_end) {
			if (emit_vec4) {
				out[o++] = (4u << 16) | 23u; out[o++] = vec4_id; out[o++] = f32_id; out[o++] = 4u;
			}
			if (emit_ptr_in) {
				out[o++] = (4u << 16) | 32u; out[o++] = ptr_in_vec4; out[o++] = 1u; out[o++] = vec4_id;
			}
			if (emit_ptr_out) {
				out[o++] = (4u << 16) | 32u; out[o++] = ptr_out_vec4; out[o++] = 3u; out[o++] = vec4_id;
			}
			for (uint32_t vid = 0; vid < bound; vid++) {
				if (var_widen[vid]) {
					out[o++] = (4u << 16) | 59u;
					out[o++] = (var_sc[vid] == 3) ? ptr_out_vec4 : ptr_in_vec4;
					out[o++] = vid;
					out[o++] = var_sc[vid];
				}
			}
		}
		uint32_t wc = in[i] >> 16, op = in[i] & 0xffffu;
		if (wc == 0 || i + wc > nwords) break;
		if (o + wc + 32 > cap) { cap *= 2; out = realloc(out, cap * sizeof(uint32_t)); }

		if (op == 59 && wc >= 4 && in[i + 2] < bound && var_widen[in[i + 2]]) {
			/* Skip original OpVariable (re-emitted at types_end with ptr_vec4) */
		} else if (op == 62 && wc >= 3 && in[i + 1] < bound && var_widen[in[i + 1]]) {
			/* OpStore <var> <val> [mem_operands] -> widen <val> to vec4 first */
			uint32_t vid = in[i + 1], val = in[i + 2], comps = var_widen[vid];
			uint32_t tmp = next_id++;
			if (comps == 1) {
				out[o++] = (7u << 16) | 80u; out[o++] = vec4_id; out[o++] = tmp;
				out[o++] = val; out[o++] = val; out[o++] = val; out[o++] = val;
			} else if (comps == 2) {
				out[o++] = (9u << 16) | 79u; out[o++] = vec4_id; out[o++] = tmp;
				out[o++] = val; out[o++] = val; out[o++] = 0; out[o++] = 1; out[o++] = 0; out[o++] = 1;
			} else {
				out[o++] = (9u << 16) | 79u; out[o++] = vec4_id; out[o++] = tmp;
				out[o++] = val; out[o++] = val; out[o++] = 0; out[o++] = 1; out[o++] = 2; out[o++] = 0;
			}
			out[o++] = in[i]; out[o++] = vid; out[o++] = tmp;
			for (uint32_t k = 3; k < wc; k++) out[o++] = in[i + k];
		} else if (op == 61 && wc >= 4 && in[i + 3] < bound && var_widen[in[i + 3]]) {
			/* OpLoad <origType> <res> <var> [mem_operands] -> load vec4 then narrow to <origType> */
			uint32_t orig_t = in[i + 1], res = in[i + 2], vid = in[i + 3], comps = var_widen[vid];
			uint32_t tmp = next_id++;
			out[o++] = in[i]; out[o++] = vec4_id; out[o++] = tmp; out[o++] = vid;
			for (uint32_t k = 4; k < wc; k++) out[o++] = in[i + k];
			if (comps == 1) {
				out[o++] = (5u << 16) | 81u; out[o++] = orig_t; out[o++] = res; out[o++] = tmp; out[o++] = 0;
			} else if (comps == 2) {
				out[o++] = (7u << 16) | 79u; out[o++] = orig_t; out[o++] = res;
				out[o++] = tmp; out[o++] = tmp; out[o++] = 0; out[o++] = 1;
			} else {
				out[o++] = (8u << 16) | 79u; out[o++] = orig_t; out[o++] = res;
				out[o++] = tmp; out[o++] = tmp; out[o++] = 0; out[o++] = 1; out[o++] = 2;
			}
		} else {
			for (uint32_t k = 0; k < wc; k++) out[o++] = in[i + k];
		}
		i += wc;
	}
	out[3] = next_id;
	*out_nwords = o;
	free(vec_comps); free(ptr_elem); free(ptr_sc); free(has_loc);
	free(has_builtin); free(var_widen); free(var_orig_type); free(var_sc);
	DLOG("Widened non-vec4 SPIR-V varyings (model=%d words %zu->%zu bound %u->%u)", exec_model, nwords, o, bound, next_id);
	return out;
}

static VkResult layer_CreateShaderModule(VkDevice dev, const VkShaderModuleCreateInfo *pInfo, const void *pAlloc, VkShaderModule *pMod) {
	DevTable *t = find_dev(dev);
	if (pInfo && pInfo->pCode && (pInfo->codeSize >= 20)) {
		size_t nw = pInfo->codeSize / 4;
		uint32_t *buf = malloc((nw + 8) * sizeof(uint32_t));
		size_t o = 0;
		for (size_t k = 0; k < 5; k++) buf[o++] = pInfo->pCode[k];
		/* Test: strip OpDecorate <id> Index 0 (dec=32) which is dualSrcBlend-only */
		for (size_t i = 5; i < nw; ) {
			uint32_t wc = pInfo->pCode[i] >> 16, op = pInfo->pCode[i] & 0xffffu;
			if (wc == 0 || i + wc > nw) break;
			if (op == 71 && wc == 4 && pInfo->pCode[i + 2] == 32 && pInfo->pCode[i + 3] == 0) {
				i += wc;
				continue;
			}
			for (uint32_t k = 0; k < wc; k++) buf[o++] = pInfo->pCode[i + k];
			i += wc;
		}
		VkShaderModuleCreateInfo ci = *pInfo;
		ci.codeSize = o * 4;
		ci.pCode = buf;
		VkResult r = t->CreateShaderModule(dev, &ci, pAlloc, pMod);
		free(buf);
		return r;
	}
	return t->CreateShaderModule(dev, pInfo, pAlloc, pMod);
}

/* Strip inline VkShaderModuleCreateInfo (maintenance5) into temporary VkShaderModule */
static VkShaderModule materialize_inline_shader(DevTable *t, VkPipelineShaderStageCreateInfo *st) {
	if (st->module != 0) return 0;
	const VkShaderModuleCreateInfo *smci = NULL;
	for (const VkBaseInStructure *n = st->pNext; n; n = n->pNext) {
		if (n->sType == VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO) {
			smci = (const VkShaderModuleCreateInfo *)n;
			break;
		}
	}
	if (!smci) return 0;
	VkShaderModule mod = 0;
	VkShaderModuleCreateInfo clean = *smci;
	clean.pNext = NULL;
	VkResult r = layer_CreateShaderModule(t->dev, &clean, NULL, &mod);
	if (r != VK_SUCCESS) {
		DLOG("CreateShaderModule (inline maint5) failed: %d (codeSize=%zu)", r, smci->codeSize);
		return 0;
	}
	st->module = mod;
	/* Unlink SMCI from st->pNext (usually it's the only node) */
	if (st->pNext == smci) st->pNext = smci->pNext;
	return mod;
}

static VkResult layer_CreateGraphicsPipelines(VkDevice dev, VkPipelineCache cache, uint32_t count, const VkGraphicsPipelineCreateInfo *pInfos, const void *pAlloc, VkPipeline *pPipes) {
	DLOG("CreateGraphicsPipelines enter count=%u", count);
	DevTable *t = find_dev(dev);
	VkGraphicsPipelineCreateInfo *cis = calloc(count, sizeof(*cis));
	VkPipelineShaderStageCreateInfo **stage_arrs = calloc(count, sizeof(void*));
	VkShaderModule temp_mods[64];
	int n_temp_mods = 0;

	for (uint32_t i = 0; i < count; i++) {
		cis[i] = pInfos[i];
		/* Extract VkPipelineRenderingCreateInfo & VkPipelineCreateFlags2CreateInfo */
		const VkPipelineRenderingCreateInfo *pri = NULL;
		for (const VkBaseInStructure *n = cis[i].pNext; n; n = n->pNext) {
			if (n->sType == VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR)
				pri = (const VkPipelineRenderingCreateInfo *)n;
			else if (n->sType == VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO_KHR)
				cis[i].flags |= (VkFlags)((const VkFlags2CreateInfo *)n)->flags;
		}
		if (cis[i].renderPass == 0 && pri) {
			RpKey k;
			memset(&k, 0, sizeof(k));
			uint32_t samples = 1;
			if (cis[i].pMultisampleState) {
				const VkPipelineMultisampleStateCreateInfo_Head *ms = cis[i].pMultisampleState;
				if (ms->rasterizationSamples) samples = ms->rasterizationSamples;
			}
			k.n_color = pri->colorAttachmentCount > 8 ? 8 : pri->colorAttachmentCount;
			for (uint32_t c = 0; c < k.n_color; c++) {
				k.c_fmt[c] = pri->pColorAttachmentFormats[c];
				k.c_samp[c] = samples;
				k.c_load[c] = 0; k.c_store[c] = 0; k.c_lay[c] = 2;
			}
			uint32_t dsf = pri->depthAttachmentFormat ? pri->depthAttachmentFormat : pri->stencilAttachmentFormat;
			if (dsf) {
				k.ds_fmt = dsf; k.ds_samp = samples;
				k.d_load = 0; k.d_store = 0; k.s_load = 0; k.s_store = 0; k.ds_lay = 3;
			}
			cis[i].renderPass = get_or_create_rp(t, &k);
			cis[i].subpass = 0;
		}
		/* Clear pNext of emulated structs (if pNext only contains pri / flags2) */
		if (cis[i].pNext) {
			const VkBaseInStructure *n = cis[i].pNext;
			while (n && (n->sType == VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR ||
			             n->sType == VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO_KHR))
				n = n->pNext;
			cis[i].pNext = n;
		}
		/* Materialize inline shader modules */
		if (cis[i].stageCount && cis[i].pStages) {
			stage_arrs[i] = calloc(cis[i].stageCount, sizeof(VkPipelineShaderStageCreateInfo));
			memcpy(stage_arrs[i], cis[i].pStages, cis[i].stageCount * sizeof(VkPipelineShaderStageCreateInfo));
			for (uint32_t s = 0; s < cis[i].stageCount; s++) {
				DLOG("  stage[%u] stage=0x%x mod=%llx pNext=%p", s, stage_arrs[i][s].stage, (unsigned long long)stage_arrs[i][s].module, stage_arrs[i][s].pNext);
				for (const VkBaseInStructure *sn = stage_arrs[i][s].pNext; sn; sn = sn->pNext)
					DLOG("    stage pNext sType=%u", sn->sType);
				VkShaderModule m = materialize_inline_shader(t, &stage_arrs[i][s]);
				DLOG("    -> materialized mod=%llx (final mod=%llx)", (unsigned long long)m, (unsigned long long)stage_arrs[i][s].module);
				if (m && n_temp_mods < 64) temp_mods[n_temp_mods++] = m;
			}
			cis[i].pStages = stage_arrs[i];
		}
		DLOG("  pNext=%p flags=0x%x rp=%llx layout=%llx", cis[i].pNext, cis[i].flags, (unsigned long long)cis[i].renderPass, (unsigned long long)cis[i].layout);
		for (const VkBaseInStructure *pn = cis[i].pNext; pn; pn = pn->pNext)
			DLOG("    pipe pNext sType=%u", pn->sType);
	}

	DLOG("CreateGraphicsPipelines calling next=%p rp0=%llx", (void*)t->CreateGraphicsPipelines, (unsigned long long)cis[0].renderPass);
	if (cis[0].pVertexInputState && dbg_on()) {
		const uint32_t *vi = (const uint32_t *)cis[0].pVertexInputState;
		/* sType(0), pNext(8), flags(16), bindCnt(20), pBinds(24), attrCnt(32), pAttrs(40) */
		uint32_t bcnt = vi[5];
		const uint32_t *binds = *(const uint32_t *const *)((const uint8_t *)vi + 24);
		uint32_t acnt = vi[8];
		const uint32_t *attrs = *(const uint32_t *const *)((const uint8_t *)vi + 40);
		for (uint32_t b = 0; b < bcnt; b++)
			DLOG("  VI bind[%u]: binding=%u stride=%u rate=%u", b, binds[b*3], binds[b*3+1], binds[b*3+2]);
		for (uint32_t a = 0; a < acnt; a++)
			DLOG("  VI attr[%u]: loc=%u binding=%u fmt=%u off=%u", a, attrs[a*4], attrs[a*4+1], attrs[a*4+2], attrs[a*4+3]);
	}
	if (cis[0].pDynamicState && dbg_on()) {
		const uint32_t *ds = (const uint32_t *)cis[0].pDynamicState;
		uint32_t dcnt = ds[5];
		const uint32_t *darr = *(const uint32_t *const *)((const uint8_t *)ds + 24);
		for (uint32_t d = 0; d < dcnt; d++)
			DLOG("  DynState[%u] = %u", d, darr[d]);
	}
	VkResult r = t->CreateGraphicsPipelines(dev, cache, count, cis, pAlloc, pPipes);
	DLOG("CreateGraphicsPipelines returned %d", r);
	for (int i = 0; i < n_temp_mods; i++) t->DestroyShaderModule(dev, temp_mods[i], NULL);
	for (uint32_t i = 0; i < count; i++) free(stage_arrs[i]);
	free(stage_arrs);
	free(cis);
	return r;
}

static VkResult layer_CreateComputePipelines(VkDevice dev, VkPipelineCache cache, uint32_t count, const VkComputePipelineCreateInfo *pInfos, const void *pAlloc, VkPipeline *pPipes) {
	DevTable *t = find_dev(dev);
	VkComputePipelineCreateInfo *cis = calloc(count, sizeof(*cis));
	VkShaderModule temp_mods[32];
	int n_temp_mods = 0;
	for (uint32_t i = 0; i < count; i++) {
		cis[i] = pInfos[i];
		for (const VkBaseInStructure *n = cis[i].pNext; n; n = n->pNext)
			if (n->sType == VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO_KHR)
				cis[i].flags |= (VkFlags)((const VkFlags2CreateInfo *)n)->flags;
		if (cis[i].pNext && ((const VkBaseInStructure *)cis[i].pNext)->sType == VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO_KHR)
			cis[i].pNext = ((const VkBaseInStructure *)cis[i].pNext)->pNext;
		VkShaderModule m = materialize_inline_shader(t, &cis[i].stage);
		if (m && n_temp_mods < 32) temp_mods[n_temp_mods++] = m;
	}
	VkResult r = t->CreateComputePipelines(dev, cache, count, cis, pAlloc, pPipes);
	for (int i = 0; i < n_temp_mods; i++) t->DestroyShaderModule(dev, temp_mods[i], NULL);
	free(cis);
	return r;
}

/* ---------------- nullDescriptor emulation (Direct + Templates) ---------------- */
static void layer_UpdateDescriptorSets(VkDevice dev, uint32_t writeCount, const VkWriteDescriptorSet *pWrites, uint32_t copyCount, const void *pCopies) {
	DevTable *t = find_dev(dev);
	if (!writeCount || !pWrites) { t->UpdateDescriptorSets(dev, writeCount, pWrites, copyCount, pCopies); return; }
	bool has_null = false;
	for (uint32_t i = 0; i < writeCount && !has_null; i++) {
		const VkWriteDescriptorSet *w = &pWrites[i];
		uint32_t dt = w->descriptorType;
		if ((dt == 6 || dt == 7 || dt == 8 || dt == 9) && w->pBufferInfo) {
			for (uint32_t j = 0; j < w->descriptorCount; j++) if (w->pBufferInfo[j].buffer == 0) { has_null = true; break; }
		} else if ((dt == 1 || dt == 2 || dt == 3 || dt == 10) && w->pImageInfo) {
			for (uint32_t j = 0; j < w->descriptorCount; j++) if (w->pImageInfo[j].imageView == 0 || (dt == 1 && w->pImageInfo[j].sampler == 0)) { has_null = true; break; }
		} else if ((dt == 4 || dt == 5) && w->pTexelBufferView) {
			for (uint32_t j = 0; j < w->descriptorCount; j++) if (w->pTexelBufferView[j] == 0) { has_null = true; break; }
		}
	}
	if (!has_null) { t->UpdateDescriptorSets(dev, writeCount, pWrites, copyCount, pCopies); return; }

	VkWriteDescriptorSet *nw = calloc(writeCount, sizeof(*nw));
	void **to_free = calloc(writeCount, sizeof(void*));
	uint32_t nf = 0;
	for (uint32_t i = 0; i < writeCount; i++) {
		nw[i] = pWrites[i];
		uint32_t dt = nw[i].descriptorType, cnt = nw[i].descriptorCount;
		if ((dt == 6 || dt == 7 || dt == 8 || dt == 9) && nw[i].pBufferInfo) {
			VkDescriptorBufferInfo *bi = calloc(cnt, sizeof(*bi));
			memcpy(bi, nw[i].pBufferInfo, cnt * sizeof(*bi));
			for (uint32_t j = 0; j < cnt; j++)
				if (bi[j].buffer == 0) { bi[j].buffer = t->dummy_buf; bi[j].offset = 0; bi[j].range = 64; }
			nw[i].pBufferInfo = bi; to_free[nf++] = bi;
		} else if ((dt == 1 || dt == 2 || dt == 3 || dt == 10) && nw[i].pImageInfo) {
			VkDescriptorImageInfo *ii = calloc(cnt, sizeof(*ii));
			memcpy(ii, nw[i].pImageInfo, cnt * sizeof(*ii));
			for (uint32_t j = 0; j < cnt; j++) {
				if (ii[j].imageView == 0) { ii[j].imageView = t->dummy_img_view; ii[j].imageLayout = 1; }
				if (dt == 1 && ii[j].sampler == 0) ii[j].sampler = t->dummy_sampler;
			}
			nw[i].pImageInfo = ii; to_free[nf++] = ii;
		} else if ((dt == 4 || dt == 5) && nw[i].pTexelBufferView) {
			VkBufferView *bv = calloc(cnt, sizeof(*bv));
			memcpy(bv, nw[i].pTexelBufferView, cnt * sizeof(*bv));
			for (uint32_t j = 0; j < cnt; j++) if (bv[j] == 0) bv[j] = t->dummy_buf_view;
			nw[i].pTexelBufferView = bv; to_free[nf++] = bv;
		}
	}
	t->UpdateDescriptorSets(dev, writeCount, nw, copyCount, pCopies);
	for (uint32_t i = 0; i < nf; i++) free(to_free[i]);
	free(to_free); free(nw);
}

static VkResult layer_CreateDescriptorUpdateTemplate_common(VkDevice dev, const VkDescriptorUpdateTemplateCreateInfo *pInfo, const void *pAlloc, VkDescriptorUpdateTemplate *pTmpl, bool khr) {
	DevTable *t = find_dev(dev);
	VkResult r = (khr && t->CreateDescriptorUpdateTemplateKHR)
		? t->CreateDescriptorUpdateTemplateKHR(dev, pInfo, pAlloc, pTmpl)
		: t->CreateDescriptorUpdateTemplate(dev, pInfo, pAlloc, pTmpl);
	if (r == VK_SUCCESS && pTmpl && *pTmpl && pInfo->descriptorUpdateEntryCount) {
		size_t max_b = 0;
		for (uint32_t i = 0; i < pInfo->descriptorUpdateEntryCount; i++) {
			const VkDescriptorUpdateTemplateEntry *e = &pInfo->pDescriptorUpdateEntries[i];
			size_t elem = (e->descriptorType == 4 || e->descriptorType == 5) ? sizeof(VkBufferView) : 24;
			size_t stride = e->stride ? e->stride : elem;
			size_t end = e->offset + (size_t)(e->descriptorCount > 0 ? e->descriptorCount - 1 : 0) * stride + elem;
			if (end > max_b) max_b = end;
		}
		pthread_mutex_lock(&t->mu);
		for (int i = 0; i < MAX_TMPLS; i++) {
			if (!t->tmpls[i].tmpl) {
				t->tmpls[i].tmpl = *pTmpl;
				t->tmpls[i].count = pInfo->descriptorUpdateEntryCount;
				t->tmpls[i].entries = calloc(pInfo->descriptorUpdateEntryCount, sizeof(VkDescriptorUpdateTemplateEntry));
				memcpy(t->tmpls[i].entries, pInfo->pDescriptorUpdateEntries, pInfo->descriptorUpdateEntryCount * sizeof(VkDescriptorUpdateTemplateEntry));
				t->tmpls[i].max_bytes = max_b;
				break;
			}
		}
		pthread_mutex_unlock(&t->mu);
	}
	return r;
}
static VkResult layer_CreateDescriptorUpdateTemplate(VkDevice dev, const VkDescriptorUpdateTemplateCreateInfo *pInfo, const void *pAlloc, VkDescriptorUpdateTemplate *pTmpl) {
	return layer_CreateDescriptorUpdateTemplate_common(dev, pInfo, pAlloc, pTmpl, false);
}
static VkResult layer_CreateDescriptorUpdateTemplateKHR(VkDevice dev, const VkDescriptorUpdateTemplateCreateInfo *pInfo, const void *pAlloc, VkDescriptorUpdateTemplate *pTmpl) {
	return layer_CreateDescriptorUpdateTemplate_common(dev, pInfo, pAlloc, pTmpl, true);
}
static void layer_DestroyDescriptorUpdateTemplate_common(VkDevice dev, VkDescriptorUpdateTemplate tmpl, const void *pAlloc, bool khr) {
	DevTable *t = find_dev(dev);
	if (t && tmpl) {
		pthread_mutex_lock(&t->mu);
		for (int i = 0; i < MAX_TMPLS; i++) {
			if (t->tmpls[i].tmpl == tmpl) {
				t->tmpls[i].tmpl = 0; free(t->tmpls[i].entries); t->tmpls[i].entries = NULL; break;
			}
		}
		pthread_mutex_unlock(&t->mu);
	}
	if (khr && t && t->DestroyDescriptorUpdateTemplateKHR) t->DestroyDescriptorUpdateTemplateKHR(dev, tmpl, pAlloc);
	else if (t && t->DestroyDescriptorUpdateTemplate) t->DestroyDescriptorUpdateTemplate(dev, tmpl, pAlloc);
}
static void layer_DestroyDescriptorUpdateTemplate(VkDevice dev, VkDescriptorUpdateTemplate tmpl, const void *pAlloc) {
	layer_DestroyDescriptorUpdateTemplate_common(dev, tmpl, pAlloc, false);
}
static void layer_DestroyDescriptorUpdateTemplateKHR(VkDevice dev, VkDescriptorUpdateTemplate tmpl, const void *pAlloc) {
	layer_DestroyDescriptorUpdateTemplate_common(dev, tmpl, pAlloc, true);
}

static void layer_UpdateDescriptorSetWithTemplate_common(VkDevice dev, VkDescriptorSet set, VkDescriptorUpdateTemplate tmpl, const void *pData, bool khr) {
	DLOG("UpdateDescriptorSetWithTemplate khr=%d", khr);
	DevTable *t = find_dev(dev);
	void (*fn)(VkDevice, VkDescriptorSet, VkDescriptorUpdateTemplate, const void*) =
		(khr && t->UpdateDescriptorSetWithTemplateKHR) ? t->UpdateDescriptorSetWithTemplateKHR : t->UpdateDescriptorSetWithTemplate;
	if (!pData) { fn(dev, set, tmpl, pData); return; }

	pthread_mutex_lock(&t->mu);
	TmplMeta *m = NULL;
	for (int i = 0; i < MAX_TMPLS; i++) if (t->tmpls[i].tmpl == tmpl) { m = &t->tmpls[i]; break; }
	if (!m || !m->max_bytes) { pthread_mutex_unlock(&t->mu); fn(dev, set, tmpl, pData); return; }
	uint8_t *copy = malloc(m->max_bytes);
	memcpy(copy, pData, m->max_bytes);
	for (uint32_t i = 0; i < m->count; i++) {
		const VkDescriptorUpdateTemplateEntry *e = &m->entries[i];
		uint32_t dt = e->descriptorType;
		size_t stride = e->stride ? e->stride : ((dt == 4 || dt == 5) ? 8 : 24);
		for (uint32_t j = 0; j < e->descriptorCount; j++) {
			uint8_t *p = copy + e->offset + (size_t)j * stride;
			if (dt == 6 || dt == 7 || dt == 8 || dt == 9) {
				VkDescriptorBufferInfo *bi = (VkDescriptorBufferInfo *)p;
				if (bi->buffer == 0) { bi->buffer = t->dummy_buf; bi->offset = 0; bi->range = 64; }
				DLOG("  Tmpl bind=%u dt=%u buf=%llx off=%llu rng=%llu", e->dstBinding, dt,
				     (unsigned long long)bi->buffer, (unsigned long long)bi->offset, (unsigned long long)bi->range);
			} else if (dt == 1 || dt == 2 || dt == 3 || dt == 10) {
				VkDescriptorImageInfo *ii = (VkDescriptorImageInfo *)p;
				if (ii->imageView == 0) { ii->imageView = t->dummy_img_view; ii->imageLayout = 1; }
				if (dt == 1 && ii->sampler == 0) ii->sampler = t->dummy_sampler;
			} else if (dt == 4 || dt == 5) {
				VkBufferView *bv = (VkBufferView *)p;
				if (*bv == 0) *bv = t->dummy_buf_view;
			}
		}
	}
	pthread_mutex_unlock(&t->mu);
	fn(dev, set, tmpl, copy);
	free(copy);
}
static void layer_UpdateDescriptorSetWithTemplate(VkDevice dev, VkDescriptorSet set, VkDescriptorUpdateTemplate tmpl, const void *pData) {
	layer_UpdateDescriptorSetWithTemplate_common(dev, set, tmpl, pData, false);
}
static void layer_UpdateDescriptorSetWithTemplateKHR(VkDevice dev, VkDescriptorSet set, VkDescriptorUpdateTemplate tmpl, const void *pData) {
	layer_UpdateDescriptorSetWithTemplate_common(dev, set, tmpl, pData, true);
}

/* ---------------- Maintenance5 commands ---------------- */
static void layer_CmdBindIndexBuffer2KHR(VkCommandBuffer cmd, VkBuffer buf, VkDeviceSize offset, VkDeviceSize size, uint32_t idxType) {
	(void)size;
	DevTable *t = find_dev(cmd);
	if (t && t->CmdBindIndexBuffer) t->CmdBindIndexBuffer(cmd, buf ? buf : t->dummy_buf, buf ? offset : 0, idxType);
}
static void layer_CmdBindVertexBuffers(VkCommandBuffer cmd, uint32_t first, uint32_t count, const VkBuffer *pBufs, const VkDeviceSize *pOffs) {
	DevTable *t = find_dev(cmd);
	VkBuffer bufs[32];
	VkDeviceSize offs[32];
	bool has_null = false;
	for (uint32_t i = 0; i < count && i < 32; i++) if (!pBufs[i]) { has_null = true; break; }
	if (!has_null || count > 32) { t->CmdBindVertexBuffers(cmd, first, count, pBufs, pOffs); return; }
	for (uint32_t i = 0; i < count; i++) {
		bufs[i] = pBufs[i] ? pBufs[i] : t->dummy_buf;
		offs[i] = pBufs[i] ? pOffs[i] : 0;
	}
	t->CmdBindVertexBuffers(cmd, first, count, bufs, offs);
}
static void layer_CmdBindVertexBuffers2_common(VkCommandBuffer cmd, uint32_t first, uint32_t count, const VkBuffer *pBufs, const VkDeviceSize *pOffs, const VkDeviceSize *pSizes, const VkDeviceSize *pStrides, bool ext) {
	(void)ext;
	DevTable *t = find_dev(cmd);
	VkBuffer bufs[32];
	VkDeviceSize offs[32];
	uint32_t n = count > 32 ? 32 : count;
	for (uint32_t i = 0; i < n; i++) {
		bufs[i] = pBufs[i] ? pBufs[i] : t->dummy_buf;
		offs[i] = pBufs[i] ? pOffs[i] : 0;
		DLOG("  VB[%u] buf=%llx off=%llu sz=%llu str=%llu", first + i,
		     (unsigned long long)pBufs[i], (unsigned long long)pOffs[i],
		     (unsigned long long)(pSizes ? pSizes[i] : 0),
		     (unsigned long long)(pStrides ? pStrides[i] : 0));
	}
	t->CmdBindVertexBuffers(cmd, first, n, bufs, offs);
}
static void layer_CmdBindVertexBuffers2(VkCommandBuffer cmd, uint32_t first, uint32_t count, const VkBuffer *pBufs, const VkDeviceSize *pOffs, const VkDeviceSize *pSizes, const VkDeviceSize *pStrides) {
	layer_CmdBindVertexBuffers2_common(cmd, first, count, pBufs, pOffs, pSizes, pStrides, false);
}
static void layer_CmdBindVertexBuffers2EXT(VkCommandBuffer cmd, uint32_t first, uint32_t count, const VkBuffer *pBufs, const VkDeviceSize *pOffs, const VkDeviceSize *pSizes, const VkDeviceSize *pStrides) {
	layer_CmdBindVertexBuffers2_common(cmd, first, count, pBufs, pOffs, pSizes, pStrides, true);
}
static void layer_GetRenderingAreaGranularityKHR(VkDevice dev, const void *pInfo, uint32_t *pGran) {
	(void)dev; (void)pInfo; pGran[0] = 1; pGran[1] = 1;
}
static void layer_GetImageSubresourceLayout(VkDevice dev, VkImage img, const void *pSub, void *pLayout) {
	DevTable *t = find_dev(dev);
	if (t && t->GetImageSubresourceLayout) t->GetImageSubresourceLayout(dev, img, pSub, pLayout);
	const uint64_t *l = (const uint64_t *)pLayout;
	DLOG("GetImageSubresourceLayout img=%llx off=%llu sz=%llu rowPitch=%llu",
	     (unsigned long long)img, (unsigned long long)l[0], (unsigned long long)l[1], (unsigned long long)l[2]);
}
static void layer_GetImageSubresourceLayout2KHR(VkDevice dev, VkImage img, const void *pSub, void *pLayout) {
	DevTable *t = find_dev(dev);
	if (t && t->GetImageSubresourceLayout)
		t->GetImageSubresourceLayout(dev, img, (const uint8_t*)pSub + 16, (uint8_t*)pLayout + 16);
	const uint64_t *l = (const uint64_t *)((const uint8_t *)pLayout + 16);
	DLOG("GetImageSubresourceLayout2KHR img=%llx off=%llu sz=%llu rowPitch=%llu",
	     (unsigned long long)img, (unsigned long long)l[0], (unsigned long long)l[1], (unsigned long long)l[2]);
}
static void layer_GetDeviceImageSubresourceLayoutKHR(VkDevice dev, const void *pInfo, void *pLayout) {
	(void)dev; (void)pInfo; memset((uint8_t*)pLayout + 16, 0, 40);
}

__attribute__((visibility("default")))
PFN_vkVoidFunction vkGetDeviceProcAddr(VkDevice dev, const char *name) {
	if (!strcmp(name, "vkGetDeviceProcAddr")) return (PFN_vkVoidFunction)vkGetDeviceProcAddr;
	if (!strcmp(name, "vkDestroyDevice")) return (PFN_vkVoidFunction)layer_DestroyDevice;
	if (!strcmp(name, "vkCreateImage")) return (PFN_vkVoidFunction)layer_CreateImage;
	if (!strcmp(name, "vkDestroyImage")) return (PFN_vkVoidFunction)layer_DestroyImage;
	if (!strcmp(name, "vkCreateImageView")) return (PFN_vkVoidFunction)layer_CreateImageView;
	if (!strcmp(name, "vkDestroyImageView")) return (PFN_vkVoidFunction)layer_DestroyImageView;
	if (!strcmp(name, "vkCreateBuffer")) return (PFN_vkVoidFunction)layer_CreateBuffer;
	if (!strcmp(name, "vkAllocateMemory")) return (PFN_vkVoidFunction)layer_AllocateMemory;
	if (!strcmp(name, "vkGetMemoryFdKHR")) return (PFN_vkVoidFunction)layer_GetMemoryFdKHR;
	if (!strcmp(name, "vkGetMemoryFdPropertiesKHR")) return (PFN_vkVoidFunction)layer_GetMemoryFdPropertiesKHR;
	if (!strcmp(name, "vkGetImageDrmFormatModifierPropertiesEXT")) return (PFN_vkVoidFunction)layer_GetImageDrmFormatModifierPropertiesEXT;
	if (!strcmp(name, "vkUpdateDescriptorSets")) return (PFN_vkVoidFunction)layer_UpdateDescriptorSets;
	if (!strcmp(name, "vkCreateDescriptorUpdateTemplate")) return (PFN_vkVoidFunction)layer_CreateDescriptorUpdateTemplate;
	if (!strcmp(name, "vkCreateDescriptorUpdateTemplateKHR")) return (PFN_vkVoidFunction)layer_CreateDescriptorUpdateTemplateKHR;
	if (!strcmp(name, "vkDestroyDescriptorUpdateTemplate")) return (PFN_vkVoidFunction)layer_DestroyDescriptorUpdateTemplate;
	if (!strcmp(name, "vkDestroyDescriptorUpdateTemplateKHR")) return (PFN_vkVoidFunction)layer_DestroyDescriptorUpdateTemplateKHR;
	if (!strcmp(name, "vkUpdateDescriptorSetWithTemplate")) return (PFN_vkVoidFunction)layer_UpdateDescriptorSetWithTemplate;
	if (!strcmp(name, "vkUpdateDescriptorSetWithTemplateKHR")) return (PFN_vkVoidFunction)layer_UpdateDescriptorSetWithTemplateKHR;
	if (!strcmp(name, "vkCreateShaderModule")) return (PFN_vkVoidFunction)layer_CreateShaderModule;
	if (!strcmp(name, "vkCreateGraphicsPipelines")) return (PFN_vkVoidFunction)layer_CreateGraphicsPipelines;
	if (!strcmp(name, "vkCreateComputePipelines")) return (PFN_vkVoidFunction)layer_CreateComputePipelines;
	if (!strcmp(name, "vkCmdBeginRenderingKHR") || !strcmp(name, "vkCmdBeginRendering")) return (PFN_vkVoidFunction)layer_CmdBeginRenderingKHR;
	if (!strcmp(name, "vkCmdEndRenderingKHR") || !strcmp(name, "vkCmdEndRendering")) return (PFN_vkVoidFunction)layer_CmdEndRenderingKHR;
	if (!strcmp(name, "vkCmdBindIndexBuffer2KHR") || !strcmp(name, "vkCmdBindIndexBuffer2")) return (PFN_vkVoidFunction)layer_CmdBindIndexBuffer2KHR;
	if (!strcmp(name, "vkCmdBindVertexBuffers")) return (PFN_vkVoidFunction)layer_CmdBindVertexBuffers;
	if (!strcmp(name, "vkCmdBindVertexBuffers2")) return (PFN_vkVoidFunction)layer_CmdBindVertexBuffers2;
	if (!strcmp(name, "vkCmdBindVertexBuffers2EXT")) return (PFN_vkVoidFunction)layer_CmdBindVertexBuffers2EXT;
	if (!strcmp(name, "vkGetRenderingAreaGranularityKHR") || !strcmp(name, "vkGetRenderingAreaGranularity")) return (PFN_vkVoidFunction)layer_GetRenderingAreaGranularityKHR;
	if (!strcmp(name, "vkGetImageSubresourceLayout")) return (PFN_vkVoidFunction)layer_GetImageSubresourceLayout;
	if (!strcmp(name, "vkGetImageSubresourceLayout2KHR") || !strcmp(name, "vkGetImageSubresourceLayout2")) return (PFN_vkVoidFunction)layer_GetImageSubresourceLayout2KHR;
	if (!strcmp(name, "vkGetDeviceImageSubresourceLayoutKHR") || !strcmp(name, "vkGetDeviceImageSubresourceLayout")) return (PFN_vkVoidFunction)layer_GetDeviceImageSubresourceLayoutKHR;
	DevTable *t = dev ? find_dev(dev) : NULL;
	return (t && t->next_gdpa) ? t->next_gdpa(dev, name) : NULL;
}

__attribute__((visibility("default")))
PFN_vkVoidFunction vkGetInstanceProcAddr(VkInstance inst, const char *name) {
	if (!strcmp(name, "vkGetInstanceProcAddr")) return (PFN_vkVoidFunction)vkGetInstanceProcAddr;
	if (!strcmp(name, "vkCreateInstance")) return (PFN_vkVoidFunction)layer_CreateInstance;
	if (!strcmp(name, "vkDestroyInstance")) return (PFN_vkVoidFunction)layer_DestroyInstance;
	if (!strcmp(name, "vkCreateDevice")) return (PFN_vkVoidFunction)layer_CreateDevice;
	if (!strcmp(name, "vkEnumerateDeviceExtensionProperties")) return (PFN_vkVoidFunction)layer_EnumerateDeviceExtensionProperties;
	if (!strcmp(name, "vkGetPhysicalDeviceProperties")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceProperties;
	if (!strcmp(name, "vkGetPhysicalDeviceProperties2")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceProperties2;
	if (!strcmp(name, "vkGetPhysicalDeviceProperties2KHR")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceProperties2KHR;
	if (!strcmp(name, "vkGetPhysicalDeviceFeatures2")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceFeatures2;
	if (!strcmp(name, "vkGetPhysicalDeviceFeatures2KHR")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceFeatures2KHR;
	if (!strcmp(name, "vkGetPhysicalDeviceFormatProperties")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceFormatProperties;
	if (!strcmp(name, "vkGetPhysicalDeviceFormatProperties2")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceFormatProperties2;
	if (!strcmp(name, "vkGetPhysicalDeviceFormatProperties2KHR")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceFormatProperties2KHR;
	if (!strcmp(name, "vkGetPhysicalDeviceExternalBufferProperties")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceExternalBufferProperties;
	if (!strcmp(name, "vkGetPhysicalDeviceExternalBufferPropertiesKHR")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceExternalBufferProperties;
	if (!strcmp(name, "vkGetPhysicalDeviceImageFormatProperties2")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceImageFormatProperties2;
	if (!strcmp(name, "vkGetPhysicalDeviceImageFormatProperties2KHR")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceImageFormatProperties2KHR;
	if (!strcmp(name, "vkGetDeviceProcAddr")) return (PFN_vkVoidFunction)vkGetDeviceProcAddr;
	InstTable *t = inst ? find_inst(inst) : NULL;
	return (t && t->next_gipa) ? t->next_gipa(inst, name) : NULL;
}

__attribute__((visibility("default")))
PFN_vkVoidFunction vkGetPhysicalDeviceProcAddr(VkInstance inst, const char *name) {
	if (!strcmp(name, "vkEnumerateDeviceExtensionProperties")) return (PFN_vkVoidFunction)layer_EnumerateDeviceExtensionProperties;
	if (!strcmp(name, "vkGetPhysicalDeviceProperties")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceProperties;
	if (!strcmp(name, "vkGetPhysicalDeviceProperties2")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceProperties2;
	if (!strcmp(name, "vkGetPhysicalDeviceProperties2KHR")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceProperties2KHR;
	if (!strcmp(name, "vkGetPhysicalDeviceFeatures2")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceFeatures2;
	if (!strcmp(name, "vkGetPhysicalDeviceFeatures2KHR")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceFeatures2KHR;
	if (!strcmp(name, "vkGetPhysicalDeviceFormatProperties")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceFormatProperties;
	if (!strcmp(name, "vkGetPhysicalDeviceFormatProperties2")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceFormatProperties2;
	if (!strcmp(name, "vkGetPhysicalDeviceFormatProperties2KHR")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceFormatProperties2KHR;
	if (!strcmp(name, "vkGetPhysicalDeviceExternalBufferProperties")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceExternalBufferProperties;
	if (!strcmp(name, "vkGetPhysicalDeviceExternalBufferPropertiesKHR")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceExternalBufferProperties;
	if (!strcmp(name, "vkGetPhysicalDeviceImageFormatProperties2")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceImageFormatProperties2;
	if (!strcmp(name, "vkGetPhysicalDeviceImageFormatProperties2KHR")) return (PFN_vkVoidFunction)layer_GetPhysicalDeviceImageFormatProperties2KHR;
	InstTable *t = inst ? find_inst(inst) : NULL;
	return (t && t->next_gipa) ? t->next_gipa(inst, name) : NULL;
}

__attribute__((visibility("default")))
VkResult vkNegotiateLoaderLayerInterfaceVersion(VkNegotiateLayerInterface *pVersionStruct) {
	if (!pVersionStruct || pVersionStruct->sType != 0) return VK_ERROR_INITIALIZATION_FAILED;
	if (pVersionStruct->loaderLayerInterfaceVersion > 2)
		pVersionStruct->loaderLayerInterfaceVersion = 2;
	pVersionStruct->pfnGetInstanceProcAddr = vkGetInstanceProcAddr;
	pVersionStruct->pfnGetDeviceProcAddr = vkGetDeviceProcAddr;
	pVersionStruct->pfnGetPhysicalDeviceProcAddr = vkGetPhysicalDeviceProcAddr;
	return VK_SUCCESS;
}

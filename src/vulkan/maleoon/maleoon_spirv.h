/*
 * Copyright © 2026 charlotte-linux / maleoon910-vkonvk contributors
 * SPDX-License-Identifier: MIT
 */

#ifndef MALEOON_SPIRV_H
#define MALEOON_SPIRV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <vulkan/vulkan.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Maximum graphics vertex attributes / XFB buffers handled by SPIR-V rewrites */
#define MALEOON_MAX_DIV_ATTRS 16
#define MALEOON_MAX_XFB_BUFS  4
#define MALEOON_MAX_COLOR_ATT 8

/* Reserved internal PushConstant region at the end of Maleoon's 256-byte PC block.
 * We report maxPushConstantsSize = 240 to applications and reserve [240..255]. */
#define MALEOON_APP_MAX_PUSH_CONST_SIZE  240
#define MALEOON_AUX_PC_OFFSET            240
#define MALEOON_AUX_PC_SIZE              16

/* Reserved Descriptor Set index for internal TBDR InputAttachments.
 * Hardware maxBoundDescriptorSets = 6; we report 5 to applications (causing Mesa
 * Zink to use compact sets 0..3) and reserve set 5 exclusively for our driver. */
#define MALEOON_APP_MAX_BOUND_SETS       5
#define MALEOON_TBDR_INPUT_SET           5

/* GPU-side auxiliary metadata structure pointed to by aux_bda (PC offset 240).
 * Laid out strictly in 32-bit/64-bit aligned fields; accessed via PhysicalStorageBuffer
 * without requiring shaderInt64! */
struct maleoon_draw_aux_gpu {
   uint32_t first_instance;
   uint32_t first_vertex;
   uint32_t draw_vertex_count;
   uint32_t xfb_active;
   /* Per-binding VBO base device address + bound offset (up to 16 bindings) */
   uint64_t vbo_bda[16];
   /* Per-binding VBO byte stride (from pipeline or dynamic state) */
   uint32_t vbo_stride[16];
   /* Per-XFB-buffer base device address + current byte offset */
   uint64_t xfb_bda[4];
   /* Per-XFB-buffer remaining capacity in bytes */
   uint32_t xfb_size[4];
   /* Per-XFB-buffer current written byte cursor (relative to xfb_bda) */
   uint32_t xfb_cursor[4];
};

struct maleoon_div_attr_desc {
   uint32_t location;
   uint32_t binding;
   VkFormat format;
   uint32_t offset;
   uint32_t divisor; /* 0 or >= 2 (divisor == 1 stays on native VBO) */
   uint32_t stride;
};

struct maleoon_vs_rewrite_info {
   uint32_t n_div_attrs;
   struct maleoon_div_attr_desc div_attrs[MALEOON_MAX_DIV_ATTRS];
   bool enable_xfb;
   uint32_t xfb_strides[MALEOON_MAX_XFB_BUFS];
};

struct maleoon_fs_blend_info {
   bool emulate_dual_src;
   bool emulate_logic_op;
   VkLogicOp logic_op;
   VkPipelineColorBlendAttachmentState att0;
   float blend_constants[4];
   uint32_t tbdr_set;
};

/* Quick SPIR-V header/capability inspection helpers */
bool maleoon_spv_has_xfb(const uint32_t *words, size_t nwords);
bool maleoon_spv_extract_xfb_strides(const uint32_t *words, size_t nwords, uint32_t strides[MALEOON_MAX_XFB_BUFS]);
bool maleoon_spv_has_index0_or_dual_src(const uint32_t *words, size_t nwords, bool *has_index1);
bool maleoon_spv_needs_per_vertex_wrap(const uint32_t *words, size_t nwords);

/* Pass 0 + Pass A:
 * - Strip OpDecorate ... Index 0 (when !keep_dual_src)
 * - Wrap bare BuiltIn Position/PointSize/ClipDistance/CullDistance in GS/TCS/TES
 *   into a canonical Block struct (gl_PerVertex) so BiSheng compiles Zink GS/Tess cleanly.
 * Returns newly malloc'd SPIR-V word buffer in *out_words (caller frees), or NULL if
 * no rewrite was needed (out_nwords = 0). */
bool maleoon_spv_base_sanitize(const uint32_t *words, size_t nwords,
                               bool strip_index0,
                               uint32_t **out_words, size_t *out_nwords);
bool maleoon_spv_wrap_vs_per_vertex(const uint32_t *words, size_t nwords,
                                    uint32_t **out_words, size_t *out_nwords);

/* Pass B + Pass C:
 * Rewrite Vertex Shader SPIR-V for VK_EXT_vertex_attribute_divisor (VS-BDA vertex
 * pulling) and/or VK_EXT_transform_feedback (VS-BDA direct output store). */
bool maleoon_spv_rewrite_vs(const uint32_t *words, size_t nwords,
                            const struct maleoon_vs_rewrite_info *info,
                            uint32_t **out_words, size_t *out_nwords);

/* Pass D:
 * Rewrite Fragment Shader SPIR-V for TBDR subpassLoad dualSrcBlend and/or logicOp. */
bool maleoon_spv_rewrite_fs_blend(const uint32_t *words, size_t nwords,
                                  const struct maleoon_fs_blend_info *info,
                                  uint32_t **out_words, size_t *out_nwords);

#ifdef __cplusplus
}
#endif

#endif /* MALEOON_SPIRV_H */

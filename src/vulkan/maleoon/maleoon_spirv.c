/*
 * Copyright © 2026 charlotte-linux / maleoon910-vkonvk contributors
 * SPDX-License-Identifier: MIT
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "maleoon_spirv.h"

/* SPIR-V Opcode & Enum constants (from Khronos SPIR-V 1.6 specification) */
enum {
   SPV_MAGIC = 0x07230203u,

   /* Opcodes */
   SpvOpNop                    = 0,
   SpvOpUndef                  = 1,
   SpvOpSourceContinued        = 2,
   SpvOpSource                 = 3,
   SpvOpSourceExtension        = 4,
   SpvOpName                   = 5,
   SpvOpMemberName             = 6,
   SpvOpString                 = 7,
   SpvOpLine                   = 8,
   SpvOpExtension              = 10,
   SpvOpExtInstImport          = 11,
   SpvOpExtInst                = 12,
   SpvOpMemoryModel            = 14,
   SpvOpEntryPoint             = 15,
   SpvOpExecutionMode          = 16,
   SpvOpCapability             = 17,
   SpvOpTypeVoid               = 19,
   SpvOpTypeBool               = 20,
   SpvOpTypeInt                = 21,
   SpvOpTypeFloat              = 22,
   SpvOpTypeVector             = 23,
   SpvOpTypeMatrix             = 24,
   SpvOpTypeImage              = 25,
   SpvOpTypeSampler            = 26,
   SpvOpTypeSampledImage       = 27,
   SpvOpTypeArray              = 28,
   SpvOpTypeRuntimeArray       = 29,
   SpvOpTypeStruct             = 30,
   SpvOpTypePointer            = 32,
   SpvOpTypeFunction           = 33,
   SpvOpConstantTrue           = 41,
   SpvOpConstantFalse          = 42,
   SpvOpConstant               = 43,
   SpvOpConstantComposite      = 44,
   SpvOpConstantNull           = 46,
   SpvOpFunction               = 54,
   SpvOpFunctionParameter      = 55,
   SpvOpFunctionEnd            = 56,
   SpvOpVariable               = 59,
   SpvOpLoad                   = 61,
   SpvOpStore                  = 62,
   SpvOpCopyMemory             = 63,
   SpvOpAccessChain            = 65,
   SpvOpInBoundsAccessChain    = 66,
   SpvOpDecorate               = 71,
   SpvOpMemberDecorate         = 72,
   SpvOpDecorationGroup        = 73,
   SpvOpGroupDecorate          = 74,
   SpvOpGroupMemberDecorate    = 75,
   SpvOpVectorShuffle          = 79,
   SpvOpCompositeConstruct     = 80,
   SpvOpCompositeExtract       = 81,
   SpvOpCopyObject             = 83,
   SpvOpImageSampleImplicitLod = 87,
   SpvOpImageSampleExplicitLod = 88,
   SpvOpImageSampleDrefImplicitLod = 89,
   SpvOpImageSampleDrefExplicitLod = 90,
   SpvOpImageSampleProjImplicitLod = 91,
   SpvOpImageSampleProjExplicitLod = 92,
   SpvOpImageSampleProjDrefImplicitLod = 93,
   SpvOpImageSampleProjDrefExplicitLod = 94,
   SpvOpImageFetch             = 95,
   SpvOpImageGather            = 96,
   SpvOpImageRead              = 98,
   SpvOpConvertFToU            = 109,
   SpvOpConvertFToS            = 110,
   SpvOpConvertSToF            = 111,
   SpvOpConvertUToF            = 112,
   SpvOpBitcast                = 124,
   SpvOpSNegate                = 126,
   SpvOpFNegate                = 127,
   SpvOpIAdd                   = 128,
   SpvOpFAdd                   = 129,
   SpvOpISub                   = 130,
   SpvOpFSub                   = 131,
   SpvOpIMul                   = 132,
   SpvOpFMul                   = 133,
   SpvOpUDiv                   = 134,
   SpvOpFDiv                   = 136,
   SpvOpUMod                   = 137,
   SpvOpVectorTimesScalar      = 142,
   SpvOpSelect                 = 169,
   SpvOpIEqual                 = 170,
   SpvOpINotEqual              = 171,
   SpvOpULessThan              = 176,
   SpvOpULessThanEqual         = 178,
   SpvOpShiftRightLogical      = 194,
   SpvOpShiftRightArithmetic   = 195,
   SpvOpShiftLeftLogical       = 196,
   SpvOpBitwiseOr              = 197,
   SpvOpBitwiseXor             = 198,
   SpvOpBitwiseAnd             = 199,
   SpvOpNot                    = 200,
   SpvOpBitFieldSExtract       = 202,
   SpvOpBitFieldUExtract       = 203,
   SpvOpSelectionMerge         = 247,
   SpvOpLabel                  = 248,
   SpvOpBranch                 = 249,
   SpvOpBranchConditional      = 250,
   SpvOpKill                   = 252,
   SpvOpDemoteToHelperInvoc    = 238,
   SpvOpTerminateInvocation    = 4416,
   SpvOpReturn                 = 253,
   SpvOpNoLine                 = 317,
   SpvOpModuleProcessed        = 330,
   SpvOpExecutionModeId        = 331,
   SpvOpDecorateId             = 332,
   SpvOpGroupNonUniformShuffle = 345,
   SpvOpGroupNonUniformRotateKHR = 4431,
   SpvOpAssumeTrueKHR          = 5630,
   SpvOpExpectKHR              = 5631,
   SpvOpDecorateString         = 5632,
   SpvOpMemberDecorateString   = 5633,

   /* GLSL.std.450 ext inst opcodes */
   GLSLstd450RoundEven         = 2,
   GLSLstd450FMin              = 37,
   GLSLstd450FMax              = 40,
   GLSLstd450FClamp            = 43,
   GLSLstd450UnpackHalf2x16    = 62,

   /* Execution Models */
   SpvExecVertex               = 0,
   SpvExecTessControl          = 1,
   SpvExecTessEval             = 2,
   SpvExecGeometry             = 3,
   SpvExecFragment             = 4,
   SpvExecGLCompute            = 5,

   /* Execution Modes */
   SpvExecModeXfb              = 11,
   SpvExecModeFPFastMathDefault = 6028,

   /* Addressing / Memory Models */
   SpvAddrLogical              = 0,
   SpvAddrPhysStorageBuf64     = 5348,

   /* Memory Access Mask */
   SpvMemAccessAligned         = 2,

   /* Storage Classes */
   SpvSCUniformConstant        = 0,
   SpvSCInput                  = 1,
   SpvSCUniform                = 2,
   SpvSCOutput                 = 3,
   SpvSCPrivate                = 6,
   SpvSCFunction               = 7,
   SpvSCPushConstant           = 9,
   SpvSCPhysStorageBuf         = 5349,

   /* Capabilities */
   SpvCapShader                = 1,
   SpvCapGeometry              = 2,
   SpvCapTessellation          = 3,
   SpvCapStorageBufArrDynIdx   = 30,
   SpvCapInputAttachment       = 40,
   SpvCapTransformFeedback     = 53,
   SpvCapGroupNonUniformShuffle = 65,
   SpvCapPhysStorageBufAddr    = 5347,
   SpvCapExpectAssumeKHR       = 5629,
   SpvCapGroupNonUniformRotateKHR = 6026,
   SpvCapFloatControls2        = 6029,

   /* Decorations */
   SpvDecBlock                 = 2,
   SpvDecArrayStride           = 6,
   SpvDecBuiltIn               = 11,
   SpvDecStream                = 29,
   SpvDecLocation              = 30,
   SpvDecComponent             = 31,
   SpvDecIndex                 = 32,
   SpvDecBinding               = 33,
   SpvDecDescriptorSet         = 34,
   SpvDecOffset                = 35,
   SpvDecXfbBuffer             = 36,
   SpvDecXfbStride             = 37,
   SpvDecFPFastMathMode        = 40,
   SpvDecInputAttachmentIndex  = 43,

   /* BuiltIns */
   SpvBuiltInPosition          = 0,
   SpvBuiltInPointSize         = 1,
   SpvBuiltInClipDistance      = 3,
   SpvBuiltInCullDistance      = 4,
   SpvBuiltInSubgroupSize      = 36,
   SpvBuiltInSubgroupLocalInvocationId = 41,
   SpvBuiltInVertexIndex       = 42,
   SpvBuiltInInstanceIndex     = 43,
};

static uint32_t
f2u(float f)
{
   uint32_t u;
   memcpy(&u, &f, 4);
   return u;
}

/* ---------------- Dynamic SPIR-V word buffer ---------------- */
struct spv_buf {
   uint32_t *w;
   size_t len;
   size_t cap;
};

static void
sb_free(struct spv_buf *b)
{
   free(b->w);
   b->w = NULL;
   b->len = b->cap = 0;
}

static bool
sb_reserve(struct spv_buf *b, size_t extra)
{
   if (b->len + extra <= b->cap)
      return true;
   size_t ncap = b->cap ? b->cap * 2 : 256;
   while (ncap < b->len + extra)
      ncap *= 2;
   uint32_t *nw = realloc(b->w, ncap * sizeof(uint32_t));
   if (!nw)
      return false;
   b->w = nw;
   b->cap = ncap;
   return true;
}

static void
sb_push(struct spv_buf *b, uint32_t v)
{
   if (sb_reserve(b, 1))
      b->w[b->len++] = v;
}

static void
sb_append(struct spv_buf *b, const uint32_t *src, size_t count)
{
   if (!count)
      return;
   if (sb_reserve(b, count)) {
      memcpy(b->w + b->len, src, count * sizeof(uint32_t));
      b->len += count;
   }
}

static void
sb_emit(struct spv_buf *b, uint16_t op, uint16_t nwords, ...)
{
   if (!sb_reserve(b, nwords))
      return;
   b->w[b->len++] = ((uint32_t)nwords << 16) | op;
   va_list ap;
   va_start(ap, nwords);
   for (uint16_t i = 1; i < nwords; i++)
      b->w[b->len++] = va_arg(ap, uint32_t);
   va_end(ap);
}

static void
sb_emit_str(struct spv_buf *b, uint16_t op, const char *s)
{
   size_t slen = strlen(s) + 1;
   size_t s_words = (slen + 3) / 4;
   uint16_t nwords = (uint16_t)(1 + s_words);
   if (!sb_reserve(b, nwords))
      return;
   b->w[b->len++] = ((uint32_t)nwords << 16) | op;
   uint8_t *dst = (uint8_t *)(b->w + b->len);
   memset(dst, 0, s_words * 4);
   memcpy(dst, s, slen);
   b->len += s_words;
}

/* ---------------- 10-section canonical SPIR-V module ---------------- */
struct spv_mod {
   uint32_t header[5];
   uint32_t bound;
   uint32_t exec_model;
   uint32_t entry_func_id;

   struct spv_buf caps;
   struct spv_buf exts;
   struct spv_buf imports;
   struct spv_buf mem_model;
   struct spv_buf entries;
   struct spv_buf modes;
   struct spv_buf debug;
   struct spv_buf annots;
   struct spv_buf types;
   struct spv_buf funcs;
};

static void
mod_free(struct spv_mod *m)
{
   sb_free(&m->caps);
   sb_free(&m->exts);
   sb_free(&m->imports);
   sb_free(&m->mem_model);
   sb_free(&m->entries);
   sb_free(&m->modes);
   sb_free(&m->debug);
   sb_free(&m->annots);
   sb_free(&m->types);
   sb_free(&m->funcs);
}

static uint32_t
mod_new_id(struct spv_mod *m)
{
   return m->bound++;
}

static bool
mod_parse(struct spv_mod *m, const uint32_t *words, size_t nwords)
{
   memset(m, 0, sizeof(*m));
   if (!words || nwords < 5 || words[0] != SPV_MAGIC)
      return false;

   memcpy(m->header, words, 5 * sizeof(uint32_t));
   m->bound = words[3];
   m->exec_model = 0xffffffffu;

   bool in_funcs = false;
   for (size_t i = 5; i < nwords; ) {
      uint32_t wc = words[i] >> 16;
      uint32_t op = words[i] & 0xffffu;
      if (wc == 0 || i + wc > nwords) {
         mod_free(m);
         return false;
      }

      if (in_funcs || op == SpvOpFunction) {
         in_funcs = true;
         sb_append(&m->funcs, &words[i], wc);
      } else {
         switch (op) {
         case SpvOpCapability:
            sb_append(&m->caps, &words[i], wc);
            break;
         case SpvOpExtension:
            sb_append(&m->exts, &words[i], wc);
            break;
         case SpvOpExtInstImport:
            sb_append(&m->imports, &words[i], wc);
            break;
         case SpvOpMemoryModel:
            sb_append(&m->mem_model, &words[i], wc);
            break;
         case SpvOpEntryPoint:
            if (wc >= 4 && m->exec_model == 0xffffffffu) {
               m->exec_model = words[i + 1];
               m->entry_func_id = words[i + 2];
            }
            sb_append(&m->entries, &words[i], wc);
            break;
         case SpvOpExecutionMode:
         case SpvOpExecutionModeId:
            sb_append(&m->modes, &words[i], wc);
            break;
         case SpvOpSourceContinued:
         case SpvOpSource:
         case SpvOpSourceExtension:
         case SpvOpName:
         case SpvOpMemberName:
         case SpvOpString:
         case SpvOpModuleProcessed:
            sb_append(&m->debug, &words[i], wc);
            break;
         case SpvOpDecorate:
         case SpvOpMemberDecorate:
         case SpvOpDecorationGroup:
         case SpvOpGroupDecorate:
         case SpvOpGroupMemberDecorate:
         case SpvOpDecorateId:
         case SpvOpDecorateString:
         case SpvOpMemberDecorateString:
            sb_append(&m->annots, &words[i], wc);
            break;
         default:
            sb_append(&m->types, &words[i], wc);
            break;
         }
      }
      i += wc;
   }
   return true;
}

static bool
mod_serialize(struct spv_mod *m, uint32_t **out_words, size_t *out_nwords)
{
   size_t total = 5 + m->caps.len + m->exts.len + m->imports.len +
                  m->mem_model.len + m->entries.len + m->modes.len +
                  m->debug.len + m->annots.len + m->types.len + m->funcs.len;
   uint32_t *buf = malloc(total * sizeof(uint32_t));
   if (!buf)
      return false;

   m->header[3] = m->bound;
   size_t off = 0;
   memcpy(buf + off, m->header, 5 * sizeof(uint32_t)); off += 5;

#define EMIT_SEC(sec) do { \
   if ((sec).len) { \
      memcpy(buf + off, (sec).w, (sec).len * sizeof(uint32_t)); \
      off += (sec).len; \
   } \
} while (0)
   EMIT_SEC(m->caps);
   EMIT_SEC(m->exts);
   EMIT_SEC(m->imports);
   EMIT_SEC(m->mem_model);
   EMIT_SEC(m->entries);
   EMIT_SEC(m->modes);
   EMIT_SEC(m->debug);
   EMIT_SEC(m->annots);
   EMIT_SEC(m->types);
   EMIT_SEC(m->funcs);
#undef EMIT_SEC

   *out_words = buf;
   *out_nwords = off;
   return true;
}

/* ---------------- Module query / type builder utilities ---------------- */
static bool
is_per_vertex_builtin(uint32_t bi)
{
   return bi == SpvBuiltInPosition ||
          bi == SpvBuiltInPointSize ||
          bi == SpvBuiltInClipDistance ||
          bi == SpvBuiltInCullDistance;
}

static bool
mod_has_capability(const struct spv_mod *m, uint32_t cap)
{
   for (size_t i = 0; i < m->caps.len; ) {
      uint32_t wc = m->caps.w[i] >> 16;
      if (wc >= 2 && m->caps.w[i + 1] == cap)
         return true;
      i += wc ? wc : 1;
   }
   return false;
}

static void
mod_ensure_capability(struct spv_mod *m, uint32_t cap)
{
   if (!mod_has_capability(m, cap))
      sb_emit(&m->caps, SpvOpCapability, 2, cap);
}

static bool
mod_has_extension(const struct spv_mod *m, const char *name)
{
   size_t nlen = strlen(name) + 1;
   for (size_t i = 0; i < m->exts.len; ) {
      uint32_t wc = m->exts.w[i] >> 16;
      if (wc >= 2 && (wc - 1) * 4 >= nlen &&
          memcmp(&m->exts.w[i + 1], name, nlen) == 0)
         return true;
      i += wc ? wc : 1;
   }
   return false;
}

static void
mod_ensure_extension(struct spv_mod *m, const char *name)
{
   if (!mod_has_extension(m, name))
      sb_emit_str(&m->exts, SpvOpExtension, name);
}

static uint32_t
mod_ensure_glsl450(struct spv_mod *m)
{
   const char *name = "GLSL.std.450";
   size_t nlen = strlen(name) + 1;
   for (size_t i = 0; i < m->imports.len; ) {
      uint32_t wc = m->imports.w[i] >> 16;
      if (wc >= 3 && (wc - 2) * 4 >= nlen &&
          memcmp(&m->imports.w[i + 2], name, nlen) == 0)
         return m->imports.w[i + 1];
      i += wc ? wc : 1;
   }
   uint32_t id = mod_new_id(m);
   size_t s_words = (nlen + 3) / 4;
   uint16_t nwords = (uint16_t)(2 + s_words);
   sb_reserve(&m->imports, nwords);
   m->imports.w[m->imports.len++] = ((uint32_t)nwords << 16) | SpvOpExtInstImport;
   m->imports.w[m->imports.len++] = id;
   uint8_t *dst = (uint8_t *)(m->imports.w + m->imports.len);
   memset(dst, 0, s_words * 4);
   memcpy(dst, name, nlen);
   m->imports.len += s_words;
   return id;
}

static bool
lookup_type_info(const struct spv_mod *m, uint32_t ty_id,
                 uint32_t *out_op, uint32_t *out_a, uint32_t *out_b)
{
   for (size_t i = 0; i < m->types.len; ) {
      uint32_t wc = m->types.w[i] >> 16;
      uint32_t op = m->types.w[i] & 0xffffu;
      if (wc >= 2 && m->types.w[i + 1] == ty_id) {
         if (out_op) *out_op = op;
         if (out_a) *out_a = (wc >= 3) ? m->types.w[i + 2] : 0;
         if (out_b) *out_b = (wc >= 4) ? m->types.w[i + 3] : 0;
         return true;
      }
      i += wc ? wc : 1;
   }
   return false;
}

static uint32_t
mod_find_type_bool(struct spv_mod *m)
{
   for (size_t i = 0; i < m->types.len; ) {
      uint32_t wc = m->types.w[i] >> 16;
      uint32_t op = m->types.w[i] & 0xffffu;
      if (op == SpvOpTypeBool && wc == 2)
         return m->types.w[i + 1];
      i += wc ? wc : 1;
   }
   uint32_t id = mod_new_id(m);
   sb_emit(&m->types, SpvOpTypeBool, 2, id);
   return id;
}

static uint32_t
mod_find_type_int(struct spv_mod *m, uint32_t width, uint32_t signedness, bool create)
{
   for (size_t i = 0; i < m->types.len; ) {
      uint32_t wc = m->types.w[i] >> 16;
      uint32_t op = m->types.w[i] & 0xffffu;
      if (op == SpvOpTypeInt && wc == 4 &&
          m->types.w[i + 2] == width && m->types.w[i + 3] == signedness)
         return m->types.w[i + 1];
      i += wc ? wc : 1;
   }
   if (!create)
      return 0;
   uint32_t id = mod_new_id(m);
   sb_emit(&m->types, SpvOpTypeInt, 4, id, width, signedness);
   return id;
}

static uint32_t
mod_find_type_float(struct spv_mod *m, uint32_t width, bool create)
{
   for (size_t i = 0; i < m->types.len; ) {
      uint32_t wc = m->types.w[i] >> 16;
      uint32_t op = m->types.w[i] & 0xffffu;
      if (op == SpvOpTypeFloat && wc == 3 && m->types.w[i + 2] == width)
         return m->types.w[i + 1];
      i += wc ? wc : 1;
   }
   if (!create)
      return 0;
   uint32_t id = mod_new_id(m);
   sb_emit(&m->types, SpvOpTypeFloat, 3, id, width);
   return id;
}

static uint32_t
mod_find_type_vec(struct spv_mod *m, uint32_t elem_ty, uint32_t count)
{
   for (size_t i = 0; i < m->types.len; ) {
      uint32_t wc = m->types.w[i] >> 16;
      uint32_t op = m->types.w[i] & 0xffffu;
      if (op == SpvOpTypeVector && wc == 4 &&
          m->types.w[i + 2] == elem_ty && m->types.w[i + 3] == count)
         return m->types.w[i + 1];
      i += wc ? wc : 1;
   }
   uint32_t id = mod_new_id(m);
   sb_emit(&m->types, SpvOpTypeVector, 4, id, elem_ty, count);
   return id;
}

static uint32_t
mod_find_const_u32(struct spv_mod *m, uint32_t uint_ty, uint32_t val, bool create)
{
   for (size_t i = 0; i < m->types.len; ) {
      uint32_t wc = m->types.w[i] >> 16;
      uint32_t op = m->types.w[i] & 0xffffu;
      if (op == SpvOpConstant && wc == 4 &&
          m->types.w[i + 1] == uint_ty && m->types.w[i + 3] == val)
         return m->types.w[i + 2];
      i += wc ? wc : 1;
   }
   if (!create)
      return 0;
   uint32_t id = mod_new_id(m);
   sb_emit(&m->types, SpvOpConstant, 4, uint_ty, id, val);
   return id;
}

static uint32_t
mod_find_const_f32(struct spv_mod *m, uint32_t float_ty, float val)
{
   uint32_t bits = f2u(val);
   return mod_find_const_u32(m, float_ty, bits, true);
}

static uint32_t
mod_find_or_add_ptr(struct spv_mod *m, uint32_t sc, uint32_t pointee_ty)
{
   for (size_t i = 0; i < m->types.len; ) {
      uint32_t wc = m->types.w[i] >> 16;
      uint32_t op = m->types.w[i] & 0xffffu;
      if (op == SpvOpTypePointer && wc == 4 &&
          m->types.w[i + 2] == sc && m->types.w[i + 3] == pointee_ty)
         return m->types.w[i + 1];
      i += wc ? wc : 1;
   }
   uint32_t id = mod_new_id(m);
   sb_emit(&m->types, SpvOpTypePointer, 4, id, sc, pointee_ty);
   return id;
}

static void
mod_entry_replace_interfaces(struct spv_mod *m,
                             const uint32_t *remove_ids, uint32_t n_remove,
                             const uint32_t *add_ids, uint32_t n_add)
{
   struct spv_buf out = {0};
   for (size_t i = 0; i < m->entries.len; ) {
      uint32_t wc = m->entries.w[i] >> 16;
      uint32_t op = m->entries.w[i] & 0xffffu;
      if (op != SpvOpEntryPoint || wc < 4) {
         sb_append(&out, &m->entries.w[i], wc);
         i += wc ? wc : 1;
         continue;
      }
      size_t iface_start = i + 3;
      while (iface_start < i + wc) {
         uint32_t w = m->entries.w[iface_start++];
         if ((w & 0xffu) == 0 || ((w >> 8) & 0xffu) == 0 ||
             ((w >> 16) & 0xffu) == 0 || ((w >> 24) & 0xffu) == 0)
            break;
      }
      struct spv_buf tmp = {0};
      sb_append(&tmp, &m->entries.w[i], iface_start - i);
      for (size_t k = iface_start; k < i + wc; k++) {
         uint32_t id = m->entries.w[k];
         bool drop = false;
         for (uint32_t r = 0; r < n_remove; r++)
            if (remove_ids[r] == id) { drop = true; break; }
         if (!drop)
            sb_push(&tmp, id);
      }
      for (uint32_t a = 0; a < n_add; a++) {
         bool exists = false;
         for (size_t k = iface_start - i; k < tmp.len; k++)
            if (tmp.w[k] == add_ids[a]) { exists = true; break; }
         if (!exists)
            sb_push(&tmp, add_ids[a]);
      }
      tmp.w[0] = ((uint32_t)tmp.len << 16) | SpvOpEntryPoint;
      sb_append(&out, tmp.w, tmp.len);
      sb_free(&tmp);
      i += wc;
   }
   sb_free(&m->entries);
   m->entries = out;
}

static bool
mod_get_var_dec_u32(const struct spv_mod *m, uint32_t var_id, uint32_t dec, uint32_t *out_val)
{
   for (size_t a = 0; a < m->annots.len; ) {
      uint32_t awc = m->annots.w[a] >> 16;
      uint32_t aop = m->annots.w[a] & 0xffffu;
      if (aop == SpvOpDecorate && awc >= 4 &&
          m->annots.w[a + 1] == var_id && m->annots.w[a + 2] == dec) {
         if (out_val) *out_val = m->annots.w[a + 3];
         return true;
      }
      a += awc ? awc : 1;
   }
   return false;
}

static bool
mod_get_member_dec_u32(const struct spv_mod *m, uint32_t st_ty, uint32_t mem,
                       uint32_t dec, uint32_t *out_val)
{
   for (size_t a = 0; a < m->annots.len; ) {
      uint32_t awc = m->annots.w[a] >> 16;
      uint32_t aop = m->annots.w[a] & 0xffffu;
      if (aop == SpvOpMemberDecorate && awc >= 5 &&
          m->annots.w[a + 1] == st_ty && m->annots.w[a + 2] == mem &&
          m->annots.w[a + 3] == dec) {
         if (out_val) *out_val = m->annots.w[a + 4];
         return true;
      }
      a += awc ? awc : 1;
   }
   return false;
}

/* ---------------- Quick inspection helpers ---------------- */
bool
maleoon_spv_has_xfb(const uint32_t *words, size_t nwords)
{
   if (!words || nwords < 5 || words[0] != SPV_MAGIC)
      return false;
   for (size_t i = 5; i < nwords; ) {
      uint32_t wc = words[i] >> 16;
      uint32_t op = words[i] & 0xffffu;
      if (wc == 0 || i + wc > nwords || op == SpvOpFunction)
         break;
      if ((op == SpvOpCapability && wc >= 2 && words[i + 1] == SpvCapTransformFeedback) ||
          (op == SpvOpExecutionMode && wc >= 3 && words[i + 2] == SpvExecModeXfb) ||
          (op == SpvOpDecorate && wc >= 3 && words[i + 2] == SpvDecXfbBuffer) ||
          (op == SpvOpMemberDecorate && wc >= 4 && words[i + 3] == SpvDecXfbBuffer))
         return true;
      i += wc;
   }
   return false;
}

bool
maleoon_spv_extract_xfb_strides(const uint32_t *words, size_t nwords, uint32_t strides[MALEOON_MAX_XFB_BUFS])
{
   memset(strides, 0, sizeof(uint32_t) * MALEOON_MAX_XFB_BUFS);
   if (!maleoon_spv_has_xfb(words, nwords))
      return false;
   struct spv_mod m;
   if (!mod_parse(&m, words, nwords))
      return false;
   bool found = false;
   for (size_t i = 0; i < m.types.len; ) {
      uint32_t wc = m.types.w[i] >> 16;
      uint32_t op = m.types.w[i] & 0xffffu;
      if (op == SpvOpVariable && wc >= 4 && m.types.w[i + 3] == SpvSCOutput) {
         uint32_t var_id = m.types.w[i + 2];
         uint32_t buf_i = 0, str_i = 0;
         if (mod_get_var_dec_u32(&m, var_id, SpvDecXfbBuffer, &buf_i) && buf_i < MALEOON_MAX_XFB_BUFS) {
            if (mod_get_var_dec_u32(&m, var_id, SpvDecXfbStride, &str_i) && str_i > strides[buf_i]) {
               strides[buf_i] = str_i;
               found = true;
            }
         }
      }
      i += wc ? wc : 1;
   }
   mod_free(&m);
   return found;
}

bool
maleoon_spv_has_index0_or_dual_src(const uint32_t *words, size_t nwords, bool *has_index1)
{
   bool has0 = false;
   if (has_index1) *has_index1 = false;
   if (!words || nwords < 5 || words[0] != SPV_MAGIC)
      return false;
   for (size_t i = 5; i < nwords; ) {
      uint32_t wc = words[i] >> 16;
      uint32_t op = words[i] & 0xffffu;
      if (wc == 0 || i + wc > nwords || op == SpvOpFunction)
         break;
      if (op == SpvOpDecorate && wc == 4 && words[i + 2] == SpvDecIndex) {
         if (words[i + 3] == 0) has0 = true;
         else if (words[i + 3] == 1 && has_index1) *has_index1 = true;
      }
      i += wc;
   }
   return has0;
}

bool
maleoon_spv_needs_per_vertex_wrap(const uint32_t *words, size_t nwords)
{
   if (!words || nwords < 5 || words[0] != SPV_MAGIC)
      return false;
   uint32_t exec_model = 0xffffffffu;
   for (size_t i = 5; i < nwords; ) {
      uint32_t wc = words[i] >> 16;
      uint32_t op = words[i] & 0xffffu;
      if (wc == 0 || i + wc > nwords || op == SpvOpFunction)
         break;
      if (op == SpvOpEntryPoint && wc >= 4 && exec_model == 0xffffffffu)
         exec_model = words[i + 1];
      if (op == SpvOpDecorate && wc == 4 && words[i + 2] == SpvDecBuiltIn &&
          is_per_vertex_builtin(words[i + 3])) {
         if (exec_model == SpvExecGeometry ||
             exec_model == SpvExecTessControl ||
             exec_model == SpvExecTessEval)
            return true;
      }
      i += wc;
   }
   return false;
}

/* ---------------- Pass A: Wrap bare BuiltIn Position/PointSize/Clip/Cull in Block gl_PerVertex ---------------- */
struct pv_var_info {
   uint32_t var_id;
   uint32_t ptr_ty;
   uint32_t sc;
   uint32_t builtin;
   uint32_t pointee_ty;
   bool is_vtx_array;
   uint32_t vtx_arr_len;
   uint32_t elem_ty;
   uint32_t member_idx;
   uint32_t member_const_id;
   uint32_t new_var_id;
   uint32_t elem_ptr_ty;
};

static bool
mod_wrap_per_vertex_group(struct spv_mod *m, uint32_t sc, bool is_vtx_array)
{
   struct pv_var_info vars[8];
   uint32_t nvars = 0;

   for (size_t i = 0; i < m->types.len && nvars < 8; ) {
      uint32_t wc = m->types.w[i] >> 16;
      uint32_t op = m->types.w[i] & 0xffffu;
      if (op == SpvOpVariable && wc >= 4 && m->types.w[i + 3] == sc) {
         uint32_t ptr_ty = m->types.w[i + 1];
         uint32_t var_id = m->types.w[i + 2];
         uint32_t bi = 0xffffffffu;
         if (mod_get_var_dec_u32(m, var_id, SpvDecBuiltIn, &bi) && is_per_vertex_builtin(bi)) {
            uint32_t pop = 0, psc = 0, pointee = 0;
            if (lookup_type_info(m, ptr_ty, &pop, &psc, &pointee) && pop == SpvOpTypePointer) {
               uint32_t eop = 0, ea = 0, eb = 0;
               lookup_type_info(m, pointee, &eop, &ea, &eb);
               if (is_vtx_array && eop == SpvOpTypeArray) {
                  vars[nvars++] = (struct pv_var_info){
                     .var_id = var_id, .ptr_ty = ptr_ty, .sc = sc, .builtin = bi,
                     .pointee_ty = pointee, .is_vtx_array = true,
                     .vtx_arr_len = eb, .elem_ty = ea,
                  };
               } else if (!is_vtx_array && eop != SpvOpTypeStruct) {
                  vars[nvars++] = (struct pv_var_info){
                     .var_id = var_id, .ptr_ty = ptr_ty, .sc = sc, .builtin = bi,
                     .pointee_ty = pointee, .is_vtx_array = false,
                     .vtx_arr_len = 0, .elem_ty = pointee,
                  };
               }
            }
         }
      }
      i += wc ? wc : 1;
   }

   if (!nvars)
      return false;

   uint32_t uint_ty = mod_find_type_int(m, 32, 0, true);
   uint32_t struct_ty = mod_new_id(m);
   sb_push(&m->types, ((uint32_t)(2 + nvars) << 16) | SpvOpTypeStruct);
   sb_push(&m->types, struct_ty);
   for (uint32_t k = 0; k < nvars; k++) {
      sb_push(&m->types, vars[k].elem_ty);
      vars[k].member_idx = k;
      vars[k].member_const_id = mod_find_const_u32(m, uint_ty, k, true);
      vars[k].elem_ptr_ty = mod_find_or_add_ptr(m, sc, vars[k].elem_ty);
   }

   uint32_t var_pointee_ty = struct_ty;
   if (is_vtx_array) {
      var_pointee_ty = mod_new_id(m);
      sb_emit(&m->types, SpvOpTypeArray, 4, var_pointee_ty, struct_ty, vars[0].vtx_arr_len);
   }
   uint32_t new_ptr_ty = mod_find_or_add_ptr(m, sc, var_pointee_ty);
   uint32_t new_var_id = mod_new_id(m);
   sb_emit(&m->types, SpvOpVariable, 4, new_ptr_ty, new_var_id, sc);

   for (uint32_t k = 0; k < nvars; k++)
      vars[k].new_var_id = new_var_id;

   /* BiSheng's tessellation frontend miscompiles component-wise scalar OpStores into
    * Output gl_PerVertex.gl_Position (emitted by Mesa Zink when z/w are constant).
    * Detect scalar component accesses to Output BuiltIn Position and promote them to
    * whole-vec4 OpStores backed by a Private vec4 shadow initialized to (0,0,0,1). */
   int pos_k = -1;
   bool need_pos_coalesce = false;
   if (sc == SpvSCOutput) {
      for (uint32_t k = 0; k < nvars; k++) {
         if (vars[k].builtin == SpvBuiltInPosition) {
            uint32_t eop = 0, ea = 0, eb = 0;
            lookup_type_info(m, vars[k].elem_ty, &eop, &ea, &eb);
            if (eop == SpvOpTypeVector && eb == 4) {
               pos_k = (int)k;
               break;
            }
         }
      }
   }
   if (pos_k >= 0) {
      uint32_t pvid = vars[pos_k].var_id;
      uint32_t v4_ptrs[64];
      uint32_t n_v4_ptrs = 0;
      for (size_t i = 0; i < m->funcs.len; ) {
         uint32_t wc = m->funcs.w[i] >> 16;
         uint32_t op = m->funcs.w[i] & 0xffffu;
         if ((op == SpvOpAccessChain || op == SpvOpInBoundsAccessChain) && wc >= 5) {
            uint32_t base = m->funcs.w[i + 3];
            if (base == pvid) {
               if (!is_vtx_array && wc >= 5) {
                  need_pos_coalesce = true;
                  break;
               } else if (is_vtx_array && wc == 5 && n_v4_ptrs < 64) {
                  v4_ptrs[n_v4_ptrs++] = m->funcs.w[i + 2];
               } else if (is_vtx_array && wc >= 6) {
                  need_pos_coalesce = true;
                  break;
               }
            } else if (is_vtx_array) {
               for (uint32_t p = 0; p < n_v4_ptrs; p++) {
                  if (v4_ptrs[p] == base) {
                     need_pos_coalesce = true;
                     break;
                  }
               }
               if (need_pos_coalesce)
                  break;
            }
         }
         i += wc ? wc : 1;
      }
   }

   uint32_t shadow_pos_var = 0, shadow_f32_ptr_ty = 0, shadow_f32_ty = 0, shadow_v4_ty = 0;
   if (need_pos_coalesce) {
      shadow_v4_ty = vars[pos_k].elem_ty;
      uint32_t eop = 0, ea = 0, eb = 0;
      lookup_type_info(m, shadow_v4_ty, &eop, &ea, &eb);
      shadow_f32_ty = ea;
      uint32_t c_f0 = mod_find_const_f32(m, shadow_f32_ty, 0.0f);
      uint32_t c_f1 = mod_find_const_f32(m, shadow_f32_ty, 1.0f);
      uint32_t c_v4_init = mod_new_id(m);
      sb_emit(&m->types, SpvOpConstantComposite, 7, shadow_v4_ty, c_v4_init, c_f0, c_f0, c_f0, c_f1);
      uint32_t p_priv_v4 = mod_find_or_add_ptr(m, SpvSCPrivate, shadow_v4_ty);
      shadow_f32_ptr_ty = mod_find_or_add_ptr(m, SpvSCPrivate, shadow_f32_ty);
      shadow_pos_var = mod_new_id(m);
      sb_emit(&m->types, SpvOpVariable, 5, p_priv_v4, shadow_pos_var, SpvSCPrivate, c_v4_init);
   }

   struct spv_buf new_annots = {0};
   for (size_t a = 0; a < m->annots.len; ) {
      uint32_t awc = m->annots.w[a] >> 16;
      uint32_t aop = m->annots.w[a] & 0xffffu;
      bool drop = false;
      if (aop == SpvOpDecorate && awc >= 3) {
         for (uint32_t k = 0; k < nvars; k++) {
            if (m->annots.w[a + 1] == vars[k].var_id) { drop = true; break; }
         }
      }
      if (!drop)
         sb_append(&new_annots, &m->annots.w[a], awc);
      a += awc ? awc : 1;
   }
   sb_emit(&new_annots, SpvOpDecorate, 3, struct_ty, SpvDecBlock);
   for (uint32_t k = 0; k < nvars; k++) {
      sb_emit(&new_annots, SpvOpMemberDecorate, 5,
              struct_ty, vars[k].member_idx, SpvDecBuiltIn, vars[k].builtin);
   }
   sb_free(&m->annots);
   m->annots = new_annots;

   struct spv_buf new_types = {0};
   for (size_t i = 0; i < m->types.len; ) {
      uint32_t wc = m->types.w[i] >> 16;
      uint32_t op = m->types.w[i] & 0xffffu;
      bool drop = false;
      if (op == SpvOpVariable && wc >= 4) {
         for (uint32_t k = 0; k < nvars; k++)
            if (m->types.w[i + 2] == vars[k].var_id) { drop = true; break; }
      }
      if (!drop)
         sb_append(&new_types, &m->types.w[i], wc);
      i += wc ? wc : 1;
   }
   sb_free(&m->types);
   m->types = new_types;

   struct spv_buf new_debug = {0};
   for (size_t i = 0; i < m->debug.len; ) {
      uint32_t wc = m->debug.w[i] >> 16;
      uint32_t op = m->debug.w[i] & 0xffffu;
      bool drop = false;
      if (op == SpvOpName && wc >= 2) {
         for (uint32_t k = 0; k < nvars; k++)
            if (m->debug.w[i + 1] == vars[k].var_id) { drop = true; break; }
      }
      if (!drop)
         sb_append(&new_debug, &m->debug.w[i], wc);
      i += wc ? wc : 1;
   }
   sb_free(&m->debug);
   m->debug = new_debug;

   uint32_t remove_ids[8];
   for (uint32_t k = 0; k < nvars; k++)
      remove_ids[k] = vars[k].var_id;
   mod_entry_replace_interfaces(m, remove_ids, nvars, &new_var_id, 1);

   /* Track vec4 pointers and scalar component pointers into Output Position when coalescing */
   uint32_t pos_v4_ptrs[64];
   uint32_t n_pos_v4_ptrs = 0;
   struct { uint32_t scalar_ptr; uint32_t v4_out_ptr; uint32_t comp_idx; } pos_comp_ptrs[64];
   uint32_t n_pos_comp_ptrs = 0;

   struct spv_buf new_funcs = {0};
   for (size_t i = 0; i < m->funcs.len; ) {
      uint32_t wc = m->funcs.w[i] >> 16;
      uint32_t op = m->funcs.w[i] & 0xffffu;

      if (need_pos_coalesce) {
         const struct pv_var_info *pv = &vars[pos_k];
         if ((op == SpvOpAccessChain || op == SpvOpInBoundsAccessChain) && wc >= 5) {
            uint32_t res_id = m->funcs.w[i + 2];
            uint32_t base = m->funcs.w[i + 3];
            /* Pattern 1: !is_vtx_array: OpAccessChain %ptr_f %pos_var %comp_idx */
            if (!is_vtx_array && base == pv->var_id && wc == 5 && n_pos_comp_ptrs < 64) {
               uint32_t v4p = mod_new_id(m);
               sb_emit(&new_funcs, SpvOpAccessChain, 5,
                       pv->elem_ptr_ty, v4p, pv->new_var_id, pv->member_const_id);
               pos_comp_ptrs[n_pos_comp_ptrs].scalar_ptr = res_id;
               pos_comp_ptrs[n_pos_comp_ptrs].v4_out_ptr = v4p;
               pos_comp_ptrs[n_pos_comp_ptrs].comp_idx = m->funcs.w[i + 4];
               n_pos_comp_ptrs++;
               i += wc;
               continue;
            }
            /* Pattern 2: is_vtx_array: OpAccessChain %ptr_f %pos_var %vtx_idx %comp_idx */
            if (is_vtx_array && base == pv->var_id && wc == 6 && n_pos_comp_ptrs < 64) {
               uint32_t v4p = mod_new_id(m);
               sb_emit(&new_funcs, SpvOpAccessChain, 6,
                       pv->elem_ptr_ty, v4p, pv->new_var_id, m->funcs.w[i + 4], pv->member_const_id);
               pos_comp_ptrs[n_pos_comp_ptrs].scalar_ptr = res_id;
               pos_comp_ptrs[n_pos_comp_ptrs].v4_out_ptr = v4p;
               pos_comp_ptrs[n_pos_comp_ptrs].comp_idx = m->funcs.w[i + 5];
               n_pos_comp_ptrs++;
               i += wc;
               continue;
            }
            /* Pattern 3: is_vtx_array: chained OpAccessChain %ptr_f %v4_ptr %comp_idx */
            if (is_vtx_array && wc == 5 && n_pos_comp_ptrs < 64) {
               bool from_v4 = false;
               for (uint32_t p = 0; p < n_pos_v4_ptrs; p++) {
                  if (pos_v4_ptrs[p] == base) { from_v4 = true; break; }
               }
               if (from_v4) {
                  pos_comp_ptrs[n_pos_comp_ptrs].scalar_ptr = res_id;
                  pos_comp_ptrs[n_pos_comp_ptrs].v4_out_ptr = base;
                  pos_comp_ptrs[n_pos_comp_ptrs].comp_idx = m->funcs.w[i + 4];
                  n_pos_comp_ptrs++;
                  i += wc;
                  continue;
               }
            }
         } else if (op == SpvOpStore && wc >= 3) {
            uint32_t dst = m->funcs.w[i + 1];
            uint32_t val = m->funcs.w[i + 2];
            int match_c = -1;
            for (uint32_t c = 0; c < n_pos_comp_ptrs; c++) {
               if (pos_comp_ptrs[c].scalar_ptr == dst) { match_c = (int)c; break; }
            }
            if (match_c >= 0) {
               uint32_t pp = mod_new_id(m);
               sb_emit(&new_funcs, SpvOpAccessChain, 5,
                       shadow_f32_ptr_ty, pp, shadow_pos_var, pos_comp_ptrs[match_c].comp_idx);
               sb_emit(&new_funcs, SpvOpStore, 3, pp, val);
               uint32_t whole = mod_new_id(m);
               sb_emit(&new_funcs, SpvOpLoad, 4, shadow_v4_ty, whole, shadow_pos_var);
               sb_emit(&new_funcs, SpvOpStore, 3, pos_comp_ptrs[match_c].v4_out_ptr, whole);
               i += wc;
               continue;
            }
            for (uint32_t p = 0; p < n_pos_v4_ptrs; p++) {
               if (pos_v4_ptrs[p] == dst) {
                  sb_emit(&new_funcs, SpvOpStore, 3, shadow_pos_var, val);
                  break;
               }
            }
         } else if (op == SpvOpLoad && wc >= 4) {
            uint32_t src = m->funcs.w[i + 3];
            int match_c = -1;
            for (uint32_t c = 0; c < n_pos_comp_ptrs; c++) {
               if (pos_comp_ptrs[c].scalar_ptr == src) { match_c = (int)c; break; }
            }
            if (match_c >= 0) {
               uint32_t pp = mod_new_id(m);
               sb_emit(&new_funcs, SpvOpAccessChain, 5,
                       shadow_f32_ptr_ty, pp, shadow_pos_var, pos_comp_ptrs[match_c].comp_idx);
               sb_emit(&new_funcs, SpvOpLoad, 4, m->funcs.w[i + 1], m->funcs.w[i + 2], pp);
               i += wc;
               continue;
            }
         }
      }

      const struct pv_var_info *hit = NULL;
      if ((op == SpvOpAccessChain || op == SpvOpInBoundsAccessChain) && wc >= 4) {
         for (uint32_t k = 0; k < nvars; k++)
            if (m->funcs.w[i + 3] == vars[k].var_id) { hit = &vars[k]; break; }
      } else if (op == SpvOpLoad && wc >= 4) {
         for (uint32_t k = 0; k < nvars; k++)
            if (m->funcs.w[i + 3] == vars[k].var_id) { hit = &vars[k]; break; }
      } else if (op == SpvOpStore && wc >= 3) {
         for (uint32_t k = 0; k < nvars; k++)
            if (m->funcs.w[i + 1] == vars[k].var_id) { hit = &vars[k]; break; }
      }

      if (!hit) {
         sb_append(&new_funcs, &m->funcs.w[i], wc);
      } else if (op == SpvOpAccessChain || op == SpvOpInBoundsAccessChain) {
         if (need_pos_coalesce && hit == &vars[pos_k] && is_vtx_array && wc == 5 && n_pos_v4_ptrs < 64)
            pos_v4_ptrs[n_pos_v4_ptrs++] = m->funcs.w[i + 2];
         uint16_t nwc = (uint16_t)(wc + 1);
         sb_push(&new_funcs, ((uint32_t)nwc << 16) | op);
         sb_push(&new_funcs, m->funcs.w[i + 1]);
         sb_push(&new_funcs, m->funcs.w[i + 2]);
         sb_push(&new_funcs, hit->new_var_id);
         if (hit->is_vtx_array && wc >= 5) {
            sb_push(&new_funcs, m->funcs.w[i + 4]);
            sb_push(&new_funcs, hit->member_const_id);
            for (size_t k = 5; k < wc; k++)
               sb_push(&new_funcs, m->funcs.w[i + k]);
         } else {
            sb_push(&new_funcs, hit->member_const_id);
            for (size_t k = 4; k < wc; k++)
               sb_push(&new_funcs, m->funcs.w[i + k]);
         }
      } else if (op == SpvOpLoad && !hit->is_vtx_array) {
         uint32_t ac_id = mod_new_id(m);
         sb_emit(&new_funcs, SpvOpAccessChain, 5,
                 hit->elem_ptr_ty, ac_id, hit->new_var_id, hit->member_const_id);
         sb_push(&new_funcs, m->funcs.w[i]);
         sb_push(&new_funcs, m->funcs.w[i + 1]);
         sb_push(&new_funcs, m->funcs.w[i + 2]);
         sb_push(&new_funcs, ac_id);
         for (size_t k = 4; k < wc; k++)
            sb_push(&new_funcs, m->funcs.w[i + k]);
      } else if (op == SpvOpStore && !hit->is_vtx_array) {
         if (need_pos_coalesce && hit == &vars[pos_k])
            sb_emit(&new_funcs, SpvOpStore, 3, shadow_pos_var, m->funcs.w[i + 2]);
         uint32_t ac_id = mod_new_id(m);
         sb_emit(&new_funcs, SpvOpAccessChain, 5,
                 hit->elem_ptr_ty, ac_id, hit->new_var_id, hit->member_const_id);
         sb_push(&new_funcs, m->funcs.w[i]);
         sb_push(&new_funcs, ac_id);
         for (size_t k = 2; k < wc; k++)
            sb_push(&new_funcs, m->funcs.w[i + k]);
      } else {
         sb_append(&new_funcs, &m->funcs.w[i], wc);
      }

      i += wc ? wc : 1;
   }
   sb_free(&m->funcs);
   m->funcs = new_funcs;
   return true;
}

static bool
is_tex_vec4_op(uint32_t op)
{
   return op == SpvOpImageSampleImplicitLod ||
          op == SpvOpImageSampleExplicitLod ||
          op == SpvOpImageSampleProjImplicitLod ||
          op == SpvOpImageSampleProjExplicitLod ||
          op == SpvOpImageFetch ||
          op == SpvOpImageGather ||
          op == SpvOpImageRead;
}

/* Workaround for libhvgr.so (BiSheng/cmpbe) dead-channel-elimination bug:
 * When a vec4 texture read (OpImageSample* / OpImageFetch / OpImageGather /
 * OpImageRead) has ONLY ONE non-zero channel (.y, .z, or .w) consumed while
 * all other channels are dead, cmpbe lowers the texture load incorrectly and
 * returns uninitialized register garbage (corrupting e.g. Qt6 distance-field
 * GL_ALPHA text glyphs and any shader reading only .g / .b / .a).
 *
 * Fix: anchor channel 0 live via a bit-exact, NaN/Inf/int-safe select:
 *   %c0  = OpCompositeExtract %elem %tex 0
 *   %b0  = OpBitcast %u32 %c0           (when %elem != %u32)
 *   %or1 = OpBitwiseOr %u32 %b0 %u1     (always non-zero for all 32-bit values)
 *   %nz  = OpINotEqual %bool %or1 %u0   (always true, defeats cmpbe DCE)
 *   %dst = OpSelect %elem %nz %raw_k %c0
 */
static bool
mod_fix_single_nonzero_tex_channel(struct spv_mod *m)
{
   struct tex_cand {
      uint32_t res_id;
      uint32_t v4_ty;
      uint32_t elem_ty;
      bool elem_is_u32;
      uint32_t used_mask;
      bool other_use;
      bool has_shuffle;
      uint32_t c0_id;
      uint32_t nz_id;
      uint32_t shuf_v4_id;
   };

   size_t cap = 32, n = 0;
   struct tex_cand *cands = calloc(cap, sizeof(*cands));
   if (!cands)
      return false;

   /* Pass 1: collect all 32-bit vec4 texture-read results */
   for (size_t i = 0; i < m->funcs.len; ) {
      uint32_t wc = m->funcs.w[i] >> 16;
      uint32_t op = m->funcs.w[i] & 0xffffu;
      if (is_tex_vec4_op(op) && wc >= 4) {
         uint32_t rty = m->funcs.w[i + 1];
         uint32_t rid = m->funcs.w[i + 2];
         uint32_t top = 0, ta = 0, tb = 0;
         if (lookup_type_info(m, rty, &top, &ta, &tb) &&
             top == SpvOpTypeVector && tb == 4) {
            uint32_t eop = 0, ea = 0, eb = 0;
            if (lookup_type_info(m, ta, &eop, &ea, &eb) &&
                ((eop == SpvOpTypeFloat && ea == 32) ||
                 (eop == SpvOpTypeInt && ea == 32))) {
               if (n == cap) {
                  cap *= 2;
                  struct tex_cand *nc = realloc(cands, cap * sizeof(*cands));
                  if (!nc) { free(cands); return false; }
                  cands = nc;
               }
               cands[n++] = (struct tex_cand){
                  .res_id = rid,
                  .v4_ty = rty,
                  .elem_ty = ta,
                  .elem_is_u32 = (eop == SpvOpTypeInt && eb == 0),
               };
            }
         }
      }
      i += wc ? wc : 1;
   }

   if (n == 0) {
      free(cands);
      return false;
   }

   /* Pass 2: determine exact component usage mask for each candidate */
   for (size_t i = 0; i < m->funcs.len; ) {
      uint32_t wc = m->funcs.w[i] >> 16;
      uint32_t op = m->funcs.w[i] & 0xffffu;
      if (op == SpvOpLine || op == SpvOpNoLine || op == SpvOpLabel ||
          op == SpvOpFunction || op == SpvOpFunctionEnd) {
         i += wc ? wc : 1;
         continue;
      }

      if (op == SpvOpCompositeExtract && wc >= 5) {
         uint32_t src = m->funcs.w[i + 3];
         uint32_t comp = m->funcs.w[i + 4];
         for (size_t k = 0; k < n; k++) {
            if (cands[k].res_id == src) {
               if (wc == 5 && comp < 4)
                  cands[k].used_mask |= (1u << comp);
               else
                  cands[k].other_use = true;
               break;
            }
         }
      } else if (op == SpvOpVectorShuffle && wc >= 6) {
         uint32_t v1 = m->funcs.w[i + 3];
         uint32_t v2 = m->funcs.w[i + 4];
         for (size_t k = 0; k < n; k++) {
            if (cands[k].res_id == v1 || cands[k].res_id == v2) {
               cands[k].has_shuffle = true;
               for (size_t j = 5; j < wc; j++) {
                  uint32_t idx = m->funcs.w[i + j];
                  if (cands[k].res_id == v1 && idx < 4)
                     cands[k].used_mask |= (1u << idx);
                  if (cands[k].res_id == v2 && idx >= 4 && idx < 8)
                     cands[k].used_mask |= (1u << (idx - 4));
               }
            }
         }
      } else {
         /* Skip operand 1 (result type) and operand 2 (result id) on defining tex op */
         bool is_def = is_tex_vec4_op(op);
         size_t start_j = is_def ? 3 : 1;
         for (size_t j = start_j; j < wc; j++) {
            uint32_t w = m->funcs.w[i + j];
            for (size_t k = 0; k < n; k++) {
               if (cands[k].res_id == w)
                  cands[k].other_use = true;
            }
         }
      }
      i += wc ? wc : 1;
   }

   /* Filter to only candidates with single non-zero channel used (y, z, or w only) */
   size_t need_count = 0;
   for (size_t k = 0; k < n; k++) {
      uint32_t um = cands[k].used_mask;
      if (!cands[k].other_use && (um == 0x2u || um == 0x4u || um == 0x8u))
         need_count++;
      else
         cands[k].res_id = 0;
   }

   if (need_count == 0) {
      free(cands);
      return false;
   }

   uint32_t t_bool = mod_find_type_bool(m);
   uint32_t t_u32 = mod_find_type_int(m, 32, 0, true);
   uint32_t c_u0 = mod_find_const_u32(m, t_u32, 0u, true);
   uint32_t c_u1 = mod_find_const_u32(m, t_u32, 1u, true);

   /* Pre-allocate anchor IDs for each affected texture read */
   for (size_t k = 0; k < n; k++) {
      if (!cands[k].res_id)
         continue;
      cands[k].c0_id = mod_new_id(m);
      cands[k].nz_id = mod_new_id(m);
      if (cands[k].has_shuffle)
         cands[k].shuf_v4_id = mod_new_id(m);
   }

   /* Pass 3: rewrite functions cleanly */
   struct spv_buf nf = {0};
   for (size_t i = 0; i < m->funcs.len; ) {
      uint32_t wc = m->funcs.w[i] >> 16;
      uint32_t op = m->funcs.w[i] & 0xffffu;

      if (is_tex_vec4_op(op) && wc >= 4) {
         uint32_t rid = m->funcs.w[i + 2];
         sb_append(&nf, &m->funcs.w[i], wc);
         for (size_t k = 0; k < n; k++) {
            if (cands[k].res_id == rid) {
               /* Emit %c0 = extract 0; %nz = ((u32(%c0) | 1u) != 0u) */
               sb_emit(&nf, SpvOpCompositeExtract, 5, cands[k].elem_ty, cands[k].c0_id, rid, 0);
               uint32_t b0 = cands[k].c0_id;
               if (!cands[k].elem_is_u32) {
                  b0 = mod_new_id(m);
                  sb_emit(&nf, SpvOpBitcast, 4, t_u32, b0, cands[k].c0_id);
               }
               uint32_t or1 = mod_new_id(m);
               sb_emit(&nf, SpvOpBitwiseOr, 5, t_u32, or1, b0, c_u1);
               sb_emit(&nf, SpvOpINotEqual, 5, t_bool, cands[k].nz_id, or1, c_u0);

               if (cands[k].has_shuffle) {
                  uint32_t ch = (cands[k].used_mask == 0x2u) ? 1u :
                                (cands[k].used_mask == 0x4u) ? 2u : 3u;
                  uint32_t raw_k = mod_new_id(m);
                  sb_emit(&nf, SpvOpCompositeExtract, 5, cands[k].elem_ty, raw_k, rid, ch);
                  uint32_t ak = mod_new_id(m);
                  sb_emit(&nf, SpvOpSelect, 6, cands[k].elem_ty, ak, cands[k].nz_id, raw_k, cands[k].c0_id);
                  uint32_t comps[4] = { cands[k].c0_id, cands[k].c0_id, cands[k].c0_id, cands[k].c0_id };
                  comps[ch] = ak;
                  sb_emit(&nf, SpvOpCompositeConstruct, 7, cands[k].v4_ty, cands[k].shuf_v4_id,
                          comps[0], comps[1], comps[2], comps[3]);
               }
               break;
            }
         }
         i += wc ? wc : 1;
         continue;
      }

      if (op == SpvOpCompositeExtract && wc == 5) {
         uint32_t rty = m->funcs.w[i + 1];
         uint32_t dst = m->funcs.w[i + 2];
         uint32_t src = m->funcs.w[i + 3];
         uint32_t comp = m->funcs.w[i + 4];
         struct tex_cand *hit = NULL;
         for (size_t k = 0; k < n; k++) {
            if (cands[k].res_id == src) { hit = &cands[k]; break; }
         }
         if (hit) {
            uint32_t raw = mod_new_id(m);
            sb_emit(&nf, SpvOpCompositeExtract, 5, rty, raw, src, comp);
            sb_emit(&nf, SpvOpSelect, 6, rty, dst, hit->nz_id, raw, hit->c0_id);
            i += wc;
            continue;
         }
      }

      if (op == SpvOpVectorShuffle && wc >= 6) {
         uint32_t v1 = m->funcs.w[i + 3];
         uint32_t v2 = m->funcs.w[i + 4];
         uint32_t nv1 = v1, nv2 = v2;
         for (size_t k = 0; k < n; k++) {
            if (cands[k].res_id && cands[k].shuf_v4_id) {
               if (v1 == cands[k].res_id) nv1 = cands[k].shuf_v4_id;
               if (v2 == cands[k].res_id) nv2 = cands[k].shuf_v4_id;
            }
         }
         if (nv1 != v1 || nv2 != v2) {
            sb_push(&nf, m->funcs.w[i]);
            sb_push(&nf, m->funcs.w[i + 1]);
            sb_push(&nf, m->funcs.w[i + 2]);
            sb_push(&nf, nv1);
            sb_push(&nf, nv2);
            sb_append(&nf, &m->funcs.w[i + 5], wc - 5);
            i += wc;
            continue;
         }
      }

      sb_append(&nf, &m->funcs.w[i], wc);
      i += wc ? wc : 1;
   }

   sb_free(&m->funcs);
   m->funcs = nf;
   free(cands);
   return true;
}

/* Lower Vulkan 1.4 subgroup rotate (OpGroupNonUniformRotateKHR) to native
 * OpGroupNonUniformShuffle using SubgroupLocalInvocationId and SubgroupSize:
 *   Unclustered (wc == 6): idx = (lid + delta) & (sg_size - 1)
 *   Clustered   (wc == 7): mask = cluster_size - 1
 *                          idx = (lid & ~mask) | ((lid + delta) & mask)
 * Both formulas are exact for all power-of-2 sizes (including negative deltas). */
static uint32_t
mod_lookup_val_type(const struct spv_mod *m, uint32_t id)
{
   for (size_t i = 0; i < m->types.len; ) {
      uint32_t wc = m->types.w[i] >> 16;
      uint32_t op = m->types.w[i] & 0xffffu;
      if (wc >= 3 && (op == SpvOpConstant || op == SpvOpConstantNull ||
                      op == SpvOpUndef || op == SpvOpVariable ||
                      op == 50 /* SpecConstant */ || op == 52 /* SpecConstantOp */)) {
         if (m->types.w[i + 2] == id)
            return m->types.w[i + 1];
      }
      i += wc ? wc : 1;
   }
   for (size_t i = 0; i < m->funcs.len; ) {
      uint32_t wc = m->funcs.w[i] >> 16;
      uint32_t op = m->funcs.w[i] & 0xffffu;
      if (wc >= 3 && op != SpvOpStore && op != SpvOpBranch &&
          op != SpvOpBranchConditional && op != SpvOpSelectionMerge &&
          op != SpvOpReturn && op != SpvOpLabel && op != SpvOpLine &&
          op != SpvOpNoLine && op != SpvOpFunctionEnd && op != SpvOpCopyMemory) {
         if (m->funcs.w[i + 2] == id)
            return m->funcs.w[i + 1];
      }
      i += wc ? wc : 1;
   }
   return 0;
}

static uint32_t
mod_find_or_add_builtin_u32_var(struct spv_mod *m, uint32_t builtin_id,
                                uint32_t t_u32, uint32_t *out_pointee_ty)
{
   for (size_t i = 0; i < m->types.len; ) {
      uint32_t wc = m->types.w[i] >> 16;
      uint32_t op = m->types.w[i] & 0xffffu;
      if (op == SpvOpVariable && wc >= 4 && m->types.w[i + 3] == SpvSCInput) {
         uint32_t var_id = m->types.w[i + 2];
         uint32_t bi = 0xffffffffu;
         if (mod_get_var_dec_u32(m, var_id, SpvDecBuiltIn, &bi) && bi == builtin_id) {
            uint32_t pop = 0, psc = 0, pty = t_u32;
            lookup_type_info(m, m->types.w[i + 1], &pop, &psc, &pty);
            *out_pointee_ty = pty;
            return var_id;
         }
      }
      i += wc ? wc : 1;
   }
   uint32_t ptr_ty = mod_find_or_add_ptr(m, SpvSCInput, t_u32);
   uint32_t var_id = mod_new_id(m);
   sb_emit(&m->types, SpvOpVariable, 4, ptr_ty, var_id, SpvSCInput);
   sb_emit(&m->annots, SpvOpDecorate, 4, var_id, SpvDecBuiltIn, builtin_id);
   mod_entry_replace_interfaces(m, NULL, 0, &var_id, 1);
   *out_pointee_ty = t_u32;
   return var_id;
}

static bool
mod_lower_subgroup_rotate(struct spv_mod *m)
{
   bool has_unclustered = false;
   bool has_any = false;
   for (size_t i = 0; i < m->funcs.len; ) {
      uint32_t wc = m->funcs.w[i] >> 16;
      uint32_t op = m->funcs.w[i] & 0xffffu;
      if (op == SpvOpGroupNonUniformRotateKHR && (wc == 6 || wc == 7)) {
         has_any = true;
         if (wc == 6)
            has_unclustered = true;
      }
      i += wc ? wc : 1;
   }

   /* Replace GroupNonUniformRotateKHR capability with GroupNonUniformShuffle */
   bool cap_changed = false;
   bool has_shuf = mod_has_capability(m, SpvCapGroupNonUniformShuffle);
   struct spv_buf nc = {0};
   for (size_t i = 0; i < m->caps.len; ) {
      uint32_t wc = m->caps.w[i] >> 16;
      if (wc >= 2 && m->caps.w[i + 1] == SpvCapGroupNonUniformRotateKHR) {
         cap_changed = true;
         if (!has_shuf) {
            sb_emit(&nc, SpvOpCapability, 2, SpvCapGroupNonUniformShuffle);
            has_shuf = true;
         }
      } else {
         sb_append(&nc, &m->caps.w[i], wc);
      }
      i += wc ? wc : 1;
   }
   sb_free(&m->caps);
   m->caps = nc;

   if (!has_any)
      return cap_changed;

   if (!has_shuf)
      mod_ensure_capability(m, SpvCapGroupNonUniformShuffle);

   uint32_t t_u32 = mod_find_type_int(m, 32, 0, true);
   uint32_t c_u1 = mod_find_const_u32(m, t_u32, 1u, true);
   uint32_t lid_ty = t_u32;
   uint32_t v_lid = mod_find_or_add_builtin_u32_var(m, SpvBuiltInSubgroupLocalInvocationId, t_u32, &lid_ty);
   uint32_t sg_ty = t_u32;
   uint32_t v_sg = has_unclustered
                      ? mod_find_or_add_builtin_u32_var(m, SpvBuiltInSubgroupSize, t_u32, &sg_ty)
                      : 0;

   struct spv_buf nf = {0};
   for (size_t i = 0; i < m->funcs.len; ) {
      uint32_t wc = m->funcs.w[i] >> 16;
      uint32_t op = m->funcs.w[i] & 0xffffu;
      if (op == SpvOpGroupNonUniformRotateKHR && (wc == 6 || wc == 7)) {
         uint32_t res_ty = m->funcs.w[i + 1];
         uint32_t res_id = m->funcs.w[i + 2];
         uint32_t scope = m->funcs.w[i + 3];
         uint32_t val = m->funcs.w[i + 4];
         uint32_t delta = m->funcs.w[i + 5];

         /* Ensure delta is u32 */
         uint32_t delta_ty = mod_lookup_val_type(m, delta);
         uint32_t delta_u32 = delta;
         if (delta_ty && delta_ty != t_u32) {
            delta_u32 = mod_new_id(m);
            sb_emit(&nf, SpvOpBitcast, 4, t_u32, delta_u32, delta);
         }

         /* Load SubgroupLocalInvocationId as u32 */
         uint32_t lid_raw = mod_new_id(m);
         sb_emit(&nf, SpvOpLoad, 4, lid_ty, lid_raw, v_lid);
         uint32_t lid_u32 = lid_raw;
         if (lid_ty != t_u32) {
            lid_u32 = mod_new_id(m);
            sb_emit(&nf, SpvOpBitcast, 4, t_u32, lid_u32, lid_raw);
         }

         uint32_t sum_id = mod_new_id(m);
         sb_emit(&nf, SpvOpIAdd, 5, t_u32, sum_id, lid_u32, delta_u32);

         uint32_t idx_id = 0;
         if (wc == 6) {
            uint32_t sg_raw = mod_new_id(m);
            sb_emit(&nf, SpvOpLoad, 4, sg_ty, sg_raw, v_sg);
            uint32_t sg_u32 = sg_raw;
            if (sg_ty != t_u32) {
               sg_u32 = mod_new_id(m);
               sb_emit(&nf, SpvOpBitcast, 4, t_u32, sg_u32, sg_raw);
            }
            uint32_t mask_id = mod_new_id(m);
            sb_emit(&nf, SpvOpISub, 5, t_u32, mask_id, sg_u32, c_u1);
            idx_id = mod_new_id(m);
            sb_emit(&nf, SpvOpBitwiseAnd, 5, t_u32, idx_id, sum_id, mask_id);
         } else {
            uint32_t csize = m->funcs.w[i + 6];
            uint32_t csize_ty = mod_lookup_val_type(m, csize);
            uint32_t csize_u32 = csize;
            if (csize_ty && csize_ty != t_u32) {
               csize_u32 = mod_new_id(m);
               sb_emit(&nf, SpvOpBitcast, 4, t_u32, csize_u32, csize);
            }
            uint32_t mask_id = mod_new_id(m);
            sb_emit(&nf, SpvOpISub, 5, t_u32, mask_id, csize_u32, c_u1);
            uint32_t not_mask_id = mod_new_id(m);
            sb_emit(&nf, SpvOpNot, 4, t_u32, not_mask_id, mask_id);
            uint32_t base_id = mod_new_id(m);
            sb_emit(&nf, SpvOpBitwiseAnd, 5, t_u32, base_id, lid_u32, not_mask_id);
            uint32_t off_id = mod_new_id(m);
            sb_emit(&nf, SpvOpBitwiseAnd, 5, t_u32, off_id, sum_id, mask_id);
            idx_id = mod_new_id(m);
            sb_emit(&nf, SpvOpBitwiseOr, 5, t_u32, idx_id, base_id, off_id);
         }

         sb_emit(&nf, SpvOpGroupNonUniformShuffle, 6, res_ty, res_id, scope, val, idx_id);
         i += wc;
         continue;
      }
      sb_append(&nf, &m->funcs.w[i], wc);
      i += wc ? wc : 1;
   }
   sb_free(&m->funcs);
   m->funcs = nf;
   return true;
}

static bool
is_sample_proj_op(uint32_t op)
{
   return op == SpvOpImageSampleProjImplicitLod ||
          op == SpvOpImageSampleProjExplicitLod ||
          op == SpvOpImageSampleProjDrefImplicitLod ||
          op == SpvOpImageSampleProjDrefExplicitLod;
}

/* Workaround for BiSheng OPT=2 codegen bug on OpImageSampleProj*:
 * When multiple projective texture samples share packed vec4 varyings (such as
 * Qt6's hiqsubpixeldistancefieldtext.frag), BiSheng OPT=2 miscompiles
 * OpImageSampleProjImplicitLod and returns 0 for affected samples (turning
 * white subpixel text purple (170,170,255)). Lower all OpImageSampleProj* to
 * explicit division by q + standard OpImageSample* so full OPT=2 stays exact. */
static uint32_t
mod_sampled_image_dim_comps(const struct spv_mod *m, uint32_t sampled_img_id)
{
   uint32_t si_ty = mod_lookup_val_type(m, sampled_img_id);
   if (!si_ty)
      return 0;
   uint32_t op = 0, img_ty = 0, unused = 0;
   if (!lookup_type_info(m, si_ty, &op, &img_ty, &unused) || op != SpvOpTypeSampledImage)
      return 0;
   uint32_t iop = 0, st = 0, dim = 0;
   if (!lookup_type_info(m, img_ty, &iop, &st, &dim) || iop != SpvOpTypeImage)
      return 0;
   switch (dim) {
   case 0: /* 1D */   return 1;
   case 1: /* 2D */
   case 4: /* Rect */ return 2;
   case 2: /* 3D */   return 3;
   default:           return 0;
   }
}

static bool
mod_lower_sample_proj(struct spv_mod *m)
{
   bool any = false;
   for (size_t i = 0; i < m->funcs.len; ) {
      uint32_t wc = m->funcs.w[i] >> 16;
      uint32_t op = m->funcs.w[i] & 0xffffu;
      if (is_sample_proj_op(op) && wc >= 5) {
         any = true;
         break;
      }
      i += wc ? wc : 1;
   }
   if (!any)
      return false;

   uint32_t t_f32 = mod_find_type_float(m, 32, true);
   uint32_t c_f1 = mod_find_const_f32(m, t_f32, 1.0f);

   struct spv_buf nf = {0};
   bool changed = false;
   for (size_t i = 0; i < m->funcs.len; ) {
      uint32_t wc = m->funcs.w[i] >> 16;
      uint32_t op = m->funcs.w[i] & 0xffffu;
      if (is_sample_proj_op(op) && wc >= 5) {
         uint32_t res_ty = m->funcs.w[i + 1];
         uint32_t res_id = m->funcs.w[i + 2];
         uint32_t simg = m->funcs.w[i + 3];
         uint32_t coord = m->funcs.w[i + 4];
         bool is_dref = (op == SpvOpImageSampleProjDrefImplicitLod ||
                         op == SpvOpImageSampleProjDrefExplicitLod);

         uint32_t cty = mod_lookup_val_type(m, coord);
         uint32_t cop = 0, elem_ty = 0, ncomps = 0;
         if (cty && lookup_type_info(m, cty, &cop, &elem_ty, &ncomps) &&
             cop == SpvOpTypeVector && ncomps >= 2 && ncomps <= 4 &&
             (!is_dref || wc >= 6)) {
            uint32_t dim_n = mod_sampled_image_dim_comps(m, simg);
            if (dim_n == 0 || dim_n >= ncomps)
               dim_n = ncomps - 1;

            uint32_t q_id = mod_new_id(m);
            sb_emit(&nf, SpvOpCompositeExtract, 5, elem_ty, q_id, coord, dim_n);
            uint32_t one_id = (elem_ty == t_f32) ? c_f1 : mod_find_const_f32(m, elem_ty, 1.0f);
            uint32_t inv_q = mod_new_id(m);
            sb_emit(&nf, SpvOpFDiv, 5, elem_ty, inv_q, one_id, q_id);

            uint32_t new_coord = 0;
            if (dim_n == 1) {
               uint32_t c0 = mod_new_id(m);
               sb_emit(&nf, SpvOpCompositeExtract, 5, elem_ty, c0, coord, 0);
               new_coord = mod_new_id(m);
               sb_emit(&nf, SpvOpFMul, 5, elem_ty, new_coord, c0, inv_q);
            } else if (dim_n == 2) {
               uint32_t v2_ty = mod_find_type_vec(m, elem_ty, 2);
               uint32_t xy = mod_new_id(m);
               sb_emit(&nf, SpvOpVectorShuffle, 7, v2_ty, xy, coord, coord, 0, 1);
               new_coord = mod_new_id(m);
               sb_emit(&nf, SpvOpVectorTimesScalar, 5, v2_ty, new_coord, xy, inv_q);
            } else {
               uint32_t v3_ty = mod_find_type_vec(m, elem_ty, 3);
               uint32_t xyz = mod_new_id(m);
               sb_emit(&nf, SpvOpVectorShuffle, 8, v3_ty, xyz, coord, coord, 0, 1, 2);
               new_coord = mod_new_id(m);
               sb_emit(&nf, SpvOpVectorTimesScalar, 5, v3_ty, new_coord, xyz, inv_q);
            }

            uint32_t new_op = op - 4u; /* Proj* (91..94) -> non-Proj (87..90) */
            sb_push(&nf, ((uint32_t)wc << 16) | new_op);
            sb_push(&nf, res_ty);
            sb_push(&nf, res_id);
            sb_push(&nf, simg);
            sb_push(&nf, new_coord);
            if (is_dref) {
               uint32_t new_dref = mod_new_id(m);
               /* Emit dref division right BEFORE the sample instruction — wait, we already
                * pushed the sample header! Emit dref division first cleanly instead. */
               nf.len -= 5;
               sb_emit(&nf, SpvOpFMul, 5, elem_ty, new_dref, m->funcs.w[i + 5], inv_q);
               sb_push(&nf, ((uint32_t)wc << 16) | new_op);
               sb_push(&nf, res_ty);
               sb_push(&nf, res_id);
               sb_push(&nf, simg);
               sb_push(&nf, new_coord);
               sb_push(&nf, new_dref);
               if (wc > 6)
                  sb_append(&nf, &m->funcs.w[i + 6], wc - 6);
            } else {
               if (wc > 5)
                  sb_append(&nf, &m->funcs.w[i + 5], wc - 5);
            }
            changed = true;
            i += wc;
            continue;
         }
      }
      sb_append(&nf, &m->funcs.w[i], wc);
      i += wc ? wc : 1;
   }
   sb_free(&m->funcs);
   m->funcs = nf;
   return changed;
}

bool
maleoon_spv_base_sanitize(const uint32_t *words, size_t nwords,
                          bool strip_index0,
                          uint32_t **out_words, size_t *out_nwords)
{
   *out_words = NULL;
   *out_nwords = 0;

   bool has_idx1 = false;
   bool has_idx0 = maleoon_spv_has_index0_or_dual_src(words, nwords, &has_idx1);
   bool strip_dual_fallback = strip_index0 && (has_idx0 || has_idx1);
   bool need_pv = maleoon_spv_needs_per_vertex_wrap(words, nwords);
   bool has_ssbo_dyn_cap = false;
   bool is_compute = false;
   bool has_opname = false;
   bool has_tex_op = false;
   bool has_sample_proj = false;
   bool has_vk14_spv = false;
   bool has_sg_rotate = false;
   for (size_t i = 5; i < nwords; ) {
      uint32_t wc = words[i] >> 16;
      uint32_t op = words[i] & 0xffffu;
      if (wc == 0 || i + wc > nwords) break;
      if (op == SpvOpCapability && wc >= 2) {
         if (words[i + 1] == SpvCapStorageBufArrDynIdx)
            has_ssbo_dyn_cap = true;
         else if (words[i + 1] == SpvCapExpectAssumeKHR ||
                  words[i + 1] == SpvCapFloatControls2)
            has_vk14_spv = true;
         else if (words[i + 1] == SpvCapGroupNonUniformRotateKHR)
            has_sg_rotate = true;
      }
      if (op == SpvOpExecutionMode && wc >= 3 && words[i + 2] == SpvExecModeFPFastMathDefault)
         has_vk14_spv = true;
      if (op == SpvOpDecorate && wc >= 3 && words[i + 2] == SpvDecFPFastMathMode)
         has_vk14_spv = true;
      if (op == SpvOpAssumeTrueKHR || op == SpvOpExpectKHR)
         has_vk14_spv = true;
      if (op == SpvOpGroupNonUniformRotateKHR)
         has_sg_rotate = true;
      if (op == SpvOpEntryPoint && wc >= 4 && words[i + 1] == SpvExecGLCompute)
         is_compute = true;
      if (op == SpvOpName || op == SpvOpMemberName)
         has_opname = true;
      if (is_tex_vec4_op(op))
         has_tex_op = true;
      if (is_sample_proj_op(op))
         has_sample_proj = true;
      i += wc;
   }
   bool strip_cs_ssbo_cap = is_compute && has_ssbo_dyn_cap;
   bool need_spv14_lower = (nwords >= 5 && words[1] > 0x00010400u) || has_vk14_spv || has_sg_rotate;
   if (!need_spv14_lower) {
      for (size_t i = 5; i < nwords; ) {
         uint32_t wc = words[i] >> 16;
         uint32_t op = words[i] & 0xffffu;
         if (wc == 0 || i + wc > nwords) break;
         if (op == SpvOpTerminateInvocation || op == SpvOpDemoteToHelperInvoc) {
            need_spv14_lower = true;
            break;
         }
         i += wc;
      }
   }

   if (!strip_dual_fallback && !need_pv && !strip_cs_ssbo_cap && !has_opname &&
       !need_spv14_lower && !has_tex_op && !has_sample_proj && !has_vk14_spv && !has_sg_rotate)
      return true;

   struct spv_mod m;
   if (!mod_parse(&m, words, nwords))
      return false;

   bool changed = false;

   /* Lower SPIR-V 1.5/1.6 and Vulkan 1.4 shader features (expect_assume,
    * float_controls2, subgroup_rotate) to SPIR-V 1.4 for BiSheng. */
   if (need_spv14_lower) {
      if (m.header[1] > 0x00010400u) {
         m.header[1] = 0x00010400u;
         changed = true;
      }
      struct spv_buf ne = {0};
      for (size_t i = 0; i < m.exts.len; ) {
         uint32_t wc = m.exts.w[i] >> 16;
         const char *s = (wc >= 2) ? (const char *)&m.exts.w[i + 1] : "";
         if (strcmp(s, "SPV_KHR_terminate_invocation") == 0 ||
             strcmp(s, "SPV_EXT_demote_to_helper_invocation") == 0 ||
             strcmp(s, "SPV_KHR_non_semantic_info") == 0 ||
             strcmp(s, "SPV_KHR_expect_assume") == 0 ||
             strcmp(s, "SPV_KHR_float_controls2") == 0 ||
             strcmp(s, "SPV_KHR_group_non_uniform_rotate") == 0) {
            changed = true;
         } else {
            sb_append(&ne, &m.exts.w[i], wc);
         }
         i += wc ? wc : 1;
      }
      sb_free(&m.exts);
      m.exts = ne;

      if (has_vk14_spv) {
         struct spv_buf nc = {0};
         for (size_t i = 0; i < m.caps.len; ) {
            uint32_t wc = m.caps.w[i] >> 16;
            if (wc >= 2 && (m.caps.w[i + 1] == SpvCapExpectAssumeKHR ||
                            m.caps.w[i + 1] == SpvCapFloatControls2)) {
               changed = true;
            } else {
               sb_append(&nc, &m.caps.w[i], wc);
            }
            i += wc ? wc : 1;
         }
         sb_free(&m.caps);
         m.caps = nc;

         struct spv_buf nm = {0};
         for (size_t i = 0; i < m.modes.len; ) {
            uint32_t wc = m.modes.w[i] >> 16;
            uint32_t op = m.modes.w[i] & 0xffffu;
            if ((op == SpvOpExecutionMode || op == SpvOpExecutionModeId) &&
                wc >= 3 && m.modes.w[i + 2] == SpvExecModeFPFastMathDefault) {
               changed = true;
            } else {
               sb_append(&nm, &m.modes.w[i], wc);
            }
            i += wc ? wc : 1;
         }
         sb_free(&m.modes);
         m.modes = nm;

         struct spv_buf na = {0};
         for (size_t i = 0; i < m.annots.len; ) {
            uint32_t wc = m.annots.w[i] >> 16;
            uint32_t op = m.annots.w[i] & 0xffffu;
            if ((op == SpvOpDecorate || op == SpvOpDecorateId) &&
                wc >= 3 && m.annots.w[i + 2] == SpvDecFPFastMathMode) {
               changed = true;
            } else {
               sb_append(&na, &m.annots.w[i], wc);
            }
            i += wc ? wc : 1;
         }
         sb_free(&m.annots);
         m.annots = na;
      }

      struct spv_buf nf = {0};
      bool func_rewrote = false;
      for (size_t i = 0; i < m.funcs.len; ) {
         uint32_t wc = m.funcs.w[i] >> 16;
         uint32_t op = m.funcs.w[i] & 0xffffu;
         if ((op == SpvOpTerminateInvocation || op == SpvOpDemoteToHelperInvoc) && wc == 1) {
            sb_push(&nf, (1u << 16) | SpvOpKill);
            func_rewrote = true;
            changed = true;
         } else if (op == SpvOpAssumeTrueKHR) {
            /* Optimization hint only — drop cleanly */
            func_rewrote = true;
            changed = true;
         } else if (op == SpvOpExpectKHR && wc == 5) {
            /* OpExpectKHR %ty %res %val %expected -> OpCopyObject %ty %res %val */
            sb_emit(&nf, SpvOpCopyObject, 4, m.funcs.w[i + 1], m.funcs.w[i + 2], m.funcs.w[i + 3]);
            func_rewrote = true;
            changed = true;
         } else {
            sb_append(&nf, &m.funcs.w[i], wc);
         }
         i += wc ? wc : 1;
      }
      if (func_rewrote) {
         sb_free(&m.funcs);
         m.funcs = nf;
      } else {
         sb_free(&nf);
      }
   }

   if (has_sg_rotate)
      changed |= mod_lower_subgroup_rotate(&m);

   /* BiSheng's SPIR-V frontend keys internal symbols by OpName string rather than
    * SPIR-V ID, causing silent aliasing/corruption whenever Mesa NIR emits duplicate
    * OpNames (e.g. cached dual-src "FRAG_RESULT_DATA0" or packed varyings "packed:...").
    * OpName/OpMemberName are non-semantic debug hints, so strip them globally. */
   if (has_opname) {
      struct spv_buf nd = {0};
      for (size_t i = 0; i < m.debug.len; ) {
         uint32_t wc = m.debug.w[i] >> 16;
         uint32_t op = m.debug.w[i] & 0xffffu;
         if (op == SpvOpName || op == SpvOpMemberName) {
            changed = true;
         } else {
            sb_append(&nd, &m.debug.w[i], wc);
         }
         i += wc ? wc : 1;
      }
      sb_free(&m.debug);
      m.debug = nd;
   }

   if (strip_cs_ssbo_cap) {
      /* BiSheng's compute SPIR-V frontend rejects OpCapability StorageBufferArrayDynamicIndexing
       * (emitted conservatively by Mesa Zink even for static descriptor array index 0). */
      struct spv_buf nc = {0};
      for (size_t i = 0; i < m.caps.len; ) {
         uint32_t wc = m.caps.w[i] >> 16;
         if (wc >= 2 && m.caps.w[i + 1] == SpvCapStorageBufArrDynIdx) {
            changed = true;
         } else {
            sb_append(&nc, &m.caps.w[i], wc);
         }
         i += wc ? wc : 1;
      }
      sb_free(&m.caps);
      m.caps = nc;
   }

   if (strip_dual_fallback) {
      /* Convert any Index 1 Output variable to Private (and strip its OpName/decorations)
       * so unblended/precompiled pipelines using a dual-src FS compile cleanly on libhvgr.so. */
      uint32_t idx1_var = 0, idx1_ty = 0;
      if (has_idx1 && m.exec_model == SpvExecFragment) {
         for (size_t i = 0; i < m.types.len; ) {
            uint32_t wc = m.types.w[i] >> 16;
            uint32_t op = m.types.w[i] & 0xffffu;
            if (op == SpvOpVariable && wc >= 4 && m.types.w[i + 3] == SpvSCOutput) {
               uint32_t vid = m.types.w[i + 2];
               uint32_t idx = 0;
               if (mod_get_var_dec_u32(&m, vid, SpvDecIndex, &idx) && idx == 1) {
                  uint32_t pop = 0, psc = 0;
                  lookup_type_info(&m, m.types.w[i + 1], &pop, &psc, &idx1_ty);
                  idx1_var = vid;
                  break;
               }
            }
            i += wc ? wc : 1;
         }
      }
      if (idx1_var) {
         uint32_t priv_ptr = mod_find_or_add_ptr(&m, SpvSCPrivate, idx1_ty);
         mod_entry_replace_interfaces(&m, &idx1_var, 1, NULL, 0);
         struct spv_buf nt = {0};
         for (size_t i = 0; i < m.types.len; ) {
            uint32_t wc = m.types.w[i] >> 16;
            uint32_t op = m.types.w[i] & 0xffffu;
            if (!(op == SpvOpVariable && wc >= 4 && m.types.w[i + 2] == idx1_var))
               sb_append(&nt, &m.types.w[i], wc);
            i += wc ? wc : 1;
         }
         sb_emit(&nt, SpvOpVariable, 4, priv_ptr, idx1_var, SpvSCPrivate);
         sb_free(&m.types);
         m.types = nt;

         struct spv_buf nd = {0};
         for (size_t i = 0; i < m.debug.len; ) {
            uint32_t wc = m.debug.w[i] >> 16;
            uint32_t op = m.debug.w[i] & 0xffffu;
            if (!(op == SpvOpName && wc >= 2 && m.debug.w[i + 1] == idx1_var))
               sb_append(&nd, &m.debug.w[i], wc);
            i += wc ? wc : 1;
         }
         sb_free(&m.debug);
         m.debug = nd;

         struct spv_buf nf = {0};
         for (size_t i = 0; i < m.funcs.len; ) {
            uint32_t wc = m.funcs.w[i] >> 16;
            uint32_t op = m.funcs.w[i] & 0xffffu;
            if ((op == SpvOpAccessChain || op == SpvOpInBoundsAccessChain) &&
                wc >= 4 && m.funcs.w[i + 3] == idx1_var) {
               uint32_t pop = 0, psc = 0, pointee = 0;
               lookup_type_info(&m, m.funcs.w[i + 1], &pop, &psc, &pointee);
               uint32_t new_pty = mod_find_or_add_ptr(&m, SpvSCPrivate, pointee);
               sb_push(&nf, m.funcs.w[i]);
               sb_push(&nf, new_pty);
               sb_append(&nf, &m.funcs.w[i + 2], wc - 2);
            } else {
               sb_append(&nf, &m.funcs.w[i], wc);
            }
            i += wc ? wc : 1;
         }
         sb_free(&m.funcs);
         m.funcs = nf;
         changed = true;
      }

      struct spv_buf na = {0};
      for (size_t a = 0; a < m.annots.len; ) {
         uint32_t awc = m.annots.w[a] >> 16;
         uint32_t aop = m.annots.w[a] & 0xffffu;
         bool drop = false;
         if (aop == SpvOpDecorate && awc >= 3) {
            if (m.annots.w[a + 2] == SpvDecIndex)
               drop = true;
            if (idx1_var && m.annots.w[a + 1] == idx1_var)
               drop = true;
         }
         if (drop)
            changed = true;
         else
            sb_append(&na, &m.annots.w[a], awc);
         a += awc ? awc : 1;
      }
      sb_free(&m.annots);
      m.annots = na;
   }

   if (need_pv) {
      if (m.exec_model == SpvExecGeometry || m.exec_model == SpvExecTessEval) {
         changed |= mod_wrap_per_vertex_group(&m, SpvSCInput, true);
         changed |= mod_wrap_per_vertex_group(&m, SpvSCOutput, false);
      } else if (m.exec_model == SpvExecTessControl) {
         changed |= mod_wrap_per_vertex_group(&m, SpvSCInput, true);
         changed |= mod_wrap_per_vertex_group(&m, SpvSCOutput, true);
      }
   }

   if (has_sample_proj)
      changed |= mod_lower_sample_proj(&m);

   if (has_tex_op)
      changed |= mod_fix_single_nonzero_tex_channel(&m);

   bool ok = true;
   if (changed)
      ok = mod_serialize(&m, out_words, out_nwords);
   mod_free(&m);
   return ok;
}

bool
maleoon_spv_wrap_vs_per_vertex(const uint32_t *words, size_t nwords,
                               uint32_t **out_words, size_t *out_nwords)
{
   *out_words = NULL;
   *out_nwords = 0;
   struct spv_mod m;
   if (!mod_parse(&m, words, nwords))
      return false;
   bool changed = false;
   if (m.exec_model == SpvExecVertex)
      changed = mod_wrap_per_vertex_group(&m, SpvSCOutput, false);
   bool ok = true;
   if (changed)
      ok = mod_serialize(&m, out_words, out_nwords);
   mod_free(&m);
   return ok;
}

/* ==========================================================================
 * Pass B (VK_EXT_vertex_attribute_divisor) & Pass C (VK_EXT_transform_feedback)
 * Both share one 8-byte PhysicalStorageBuffer pointer at PushConstant offset 240.
 * ========================================================================== */

struct aux_bda_ctx {
   uint32_t t_bool;
   uint32_t t_u32;
   uint32_t t_i32;
   uint32_t t_f32;
   uint32_t glsl_ext;

   uint32_t c_u0, c_u1, c_u2, c_u3, c_u4, c_u5, c_u6, c_u7, c_u8, c_u16, c_u32;

   uint32_t t_raw_u32;          /* Block struct { runtime_array<u32> } */
   uint32_t t_ptr_raw_u32;      /* ptr<PSB, RawU32> */
   uint32_t t_ptr_psb_ptr_raw;  /* ptr<PSB, ptr<PSB, RawU32>> */
   uint32_t t_ptr_psb_u32;      /* ptr<PSB, u32> */

   uint32_t t_aux_struct;       /* Block struct matching maleoon_draw_aux_gpu */
   uint32_t t_ptr_aux;          /* ptr<PSB, AuxStruct> */
   uint32_t t_ptr_pc_aux;       /* ptr<PushConstant, ptr<PSB, AuxStruct>> */

   uint32_t pc_var_id;
   uint32_t pc_aux_member_const;

   uint32_t v_vtx_idx;
   uint32_t v_vtx_idx_ty;       /* pointee type of v_vtx_idx (int or uint) */
   uint32_t v_inst_idx;
   uint32_t v_inst_idx_ty;      /* pointee type of v_inst_idx (int or uint) */
};

static uint32_t
mod_find_or_add_builtin_i32_input(struct spv_mod *m, struct aux_bda_ctx *ac,
                                  uint32_t builtin_id, uint32_t *out_pointee_ty)
{
   for (size_t i = 0; i < m->types.len; ) {
      uint32_t wc = m->types.w[i] >> 16;
      uint32_t op = m->types.w[i] & 0xffffu;
      if (op == SpvOpVariable && wc >= 4 && m->types.w[i + 3] == SpvSCInput) {
         uint32_t ptr_ty = m->types.w[i + 1];
         uint32_t var_id = m->types.w[i + 2];
         uint32_t bi = 0xffffffffu;
         if (mod_get_var_dec_u32(m, var_id, SpvDecBuiltIn, &bi) && bi == builtin_id) {
            uint32_t pop = 0, psc = 0, pty = 0;
            lookup_type_info(m, ptr_ty, &pop, &psc, &pty);
            *out_pointee_ty = pty;
            /* Ensure it's listed in OpEntryPoint */
            mod_entry_replace_interfaces(m, NULL, 0, &var_id, 1);
            return var_id;
         }
      }
      i += wc ? wc : 1;
   }
   uint32_t ptr_ty = mod_find_or_add_ptr(m, SpvSCInput, ac->t_i32);
   uint32_t var_id = mod_new_id(m);
   sb_emit(&m->types, SpvOpVariable, 4, ptr_ty, var_id, SpvSCInput);
   sb_emit(&m->annots, SpvOpDecorate, 4, var_id, SpvDecBuiltIn, builtin_id);
   mod_entry_replace_interfaces(m, NULL, 0, &var_id, 1);
   *out_pointee_ty = ac->t_i32;
   return var_id;
}

static uint32_t
emit_load_builtin_u32(struct spv_mod *m, struct spv_buf *b, const struct aux_bda_ctx *ac,
                      uint32_t var_id, uint32_t pointee_ty)
{
   uint32_t v = mod_new_id(m);
   sb_emit(b, SpvOpLoad, 4, pointee_ty, v, var_id);
   if (pointee_ty == ac->t_u32)
      return v;
   uint32_t u = mod_new_id(m);
   sb_emit(b, SpvOpBitcast, 4, ac->t_u32, u, v);
   return u;
}

static void
mod_setup_aux_bda(struct spv_mod *m, struct aux_bda_ctx *ac)
{
   memset(ac, 0, sizeof(*ac));

   /* 1. Enable PhysicalStorageBuffer64 addressing model */
   mod_ensure_capability(m, SpvCapPhysStorageBufAddr);
   if (m->header[1] < 0x00010500u)
      mod_ensure_extension(m, "SPV_KHR_physical_storage_buffer");
   if (m->mem_model.len >= 3) {
      m->mem_model.w[1] = SpvAddrPhysStorageBuf64;
   } else {
      sb_free(&m->mem_model);
      sb_emit(&m->mem_model, SpvOpMemoryModel, 3, SpvAddrPhysStorageBuf64, 1);
   }

   ac->t_bool = mod_find_type_bool(m);
   ac->t_u32 = mod_find_type_int(m, 32, 0, true);
   ac->t_i32 = mod_find_type_int(m, 32, 1, true);
   ac->t_f32 = mod_find_type_float(m, 32, true);
   ac->glsl_ext = mod_ensure_glsl450(m);

   ac->c_u0 = mod_find_const_u32(m, ac->t_u32, 0, true);
   ac->c_u1 = mod_find_const_u32(m, ac->t_u32, 1, true);
   ac->c_u2 = mod_find_const_u32(m, ac->t_u32, 2, true);
   ac->c_u3 = mod_find_const_u32(m, ac->t_u32, 3, true);
   ac->c_u4 = mod_find_const_u32(m, ac->t_u32, 4, true);
   ac->c_u5 = mod_find_const_u32(m, ac->t_u32, 5, true);
   ac->c_u6 = mod_find_const_u32(m, ac->t_u32, 6, true);
   ac->c_u7 = mod_find_const_u32(m, ac->t_u32, 7, true);
   ac->c_u8 = mod_find_const_u32(m, ac->t_u32, 8, true);
   ac->c_u16 = mod_find_const_u32(m, ac->t_u32, 16, true);
   ac->c_u32 = mod_find_const_u32(m, ac->t_u32, 32, true);

   /* 2. RawU32 buffer reference type */
   uint32_t rt_u32 = mod_new_id(m);
   sb_emit(&m->types, SpvOpTypeRuntimeArray, 3, rt_u32, ac->t_u32);
   sb_emit(&m->annots, SpvOpDecorate, 4, rt_u32, SpvDecArrayStride, 4);

   ac->t_raw_u32 = mod_new_id(m);
   sb_emit(&m->types, SpvOpTypeStruct, 3, ac->t_raw_u32, rt_u32);
   sb_emit(&m->annots, SpvOpDecorate, 3, ac->t_raw_u32, SpvDecBlock);
   sb_emit(&m->annots, SpvOpMemberDecorate, 5, ac->t_raw_u32, 0, SpvDecOffset, 0);

   ac->t_ptr_raw_u32 = mod_find_or_add_ptr(m, SpvSCPhysStorageBuf, ac->t_raw_u32);
   ac->t_ptr_psb_ptr_raw = mod_find_or_add_ptr(m, SpvSCPhysStorageBuf, ac->t_ptr_raw_u32);
   ac->t_ptr_psb_u32 = mod_find_or_add_ptr(m, SpvSCPhysStorageBuf, ac->t_u32);

   /* 3. AuxStruct matching struct maleoon_draw_aux_gpu */
   uint32_t arr_ptr_16 = mod_new_id(m);
   sb_emit(&m->types, SpvOpTypeArray, 4, arr_ptr_16, ac->t_ptr_raw_u32, ac->c_u16);
   sb_emit(&m->annots, SpvOpDecorate, 4, arr_ptr_16, SpvDecArrayStride, 8);

   uint32_t arr_u32_16 = mod_new_id(m);
   sb_emit(&m->types, SpvOpTypeArray, 4, arr_u32_16, ac->t_u32, ac->c_u16);
   sb_emit(&m->annots, SpvOpDecorate, 4, arr_u32_16, SpvDecArrayStride, 4);

   uint32_t arr_ptr_4 = mod_new_id(m);
   sb_emit(&m->types, SpvOpTypeArray, 4, arr_ptr_4, ac->t_ptr_raw_u32, ac->c_u4);
   sb_emit(&m->annots, SpvOpDecorate, 4, arr_ptr_4, SpvDecArrayStride, 8);

   uint32_t arr_u32_4 = mod_new_id(m);
   sb_emit(&m->types, SpvOpTypeArray, 4, arr_u32_4, ac->t_u32, ac->c_u4);
   sb_emit(&m->annots, SpvOpDecorate, 4, arr_u32_4, SpvDecArrayStride, 4);

   ac->t_aux_struct = mod_new_id(m);
   sb_emit(&m->types, SpvOpTypeStruct, 11, ac->t_aux_struct,
           ac->t_u32, ac->t_u32, ac->t_u32, ac->t_u32,
           arr_ptr_16, arr_u32_16, arr_ptr_4, arr_u32_4, arr_u32_4);
   sb_emit(&m->annots, SpvOpDecorate, 3, ac->t_aux_struct, SpvDecBlock);
   sb_emit(&m->annots, SpvOpMemberDecorate, 5, ac->t_aux_struct, 0, SpvDecOffset, 0);
   sb_emit(&m->annots, SpvOpMemberDecorate, 5, ac->t_aux_struct, 1, SpvDecOffset, 4);
   sb_emit(&m->annots, SpvOpMemberDecorate, 5, ac->t_aux_struct, 2, SpvDecOffset, 8);
   sb_emit(&m->annots, SpvOpMemberDecorate, 5, ac->t_aux_struct, 3, SpvDecOffset, 12);
   sb_emit(&m->annots, SpvOpMemberDecorate, 5, ac->t_aux_struct, 4, SpvDecOffset, 16);
   sb_emit(&m->annots, SpvOpMemberDecorate, 5, ac->t_aux_struct, 5, SpvDecOffset, 144);
   sb_emit(&m->annots, SpvOpMemberDecorate, 5, ac->t_aux_struct, 6, SpvDecOffset, 208);
   sb_emit(&m->annots, SpvOpMemberDecorate, 5, ac->t_aux_struct, 7, SpvDecOffset, 240);
   sb_emit(&m->annots, SpvOpMemberDecorate, 5, ac->t_aux_struct, 8, SpvDecOffset, 256);

   ac->t_ptr_aux = mod_find_or_add_ptr(m, SpvSCPhysStorageBuf, ac->t_aux_struct);
   ac->t_ptr_pc_aux = mod_find_or_add_ptr(m, SpvSCPushConstant, ac->t_ptr_aux);

   /* 4. Reuse existing PushConstant OpVariable (appending member at Offset 240)
    *    or create a fresh PushConstant block if none exists. */
   uint32_t exist_pc_var = 0, exist_pc_struct = 0;
   for (size_t i = 0; i < m->types.len; ) {
      uint32_t wc = m->types.w[i] >> 16;
      uint32_t op = m->types.w[i] & 0xffffu;
      if (op == SpvOpVariable && wc >= 4 && m->types.w[i + 3] == SpvSCPushConstant) {
         uint32_t pty = m->types.w[i + 1];
         exist_pc_var = m->types.w[i + 2];
         uint32_t pop = 0, psc = 0;
         lookup_type_info(m, pty, &pop, &psc, &exist_pc_struct);
         break;
      }
      i += wc ? wc : 1;
   }

   if (exist_pc_var && exist_pc_struct) {
      /* Append t_ptr_aux as a new member of exist_pc_struct.
       * Because exist_pc_struct appears BEFORE t_ptr_aux in m->types, relocate
       * exist_pc_struct, its ptr type, and exist_pc_var after t_ptr_aux (or
       * place all our new types right BEFORE exist_pc_struct!).
       * Cleanest topological way: rebuild m->types putting exist_pc_struct and
       * everything depending on it (pc_ptr, pc_var) at the END after t_ptr_aux! */
      uint32_t new_member_idx = 0;
      uint32_t pc_ptr_ty = 0;
      for (size_t i = 0; i < m->types.len; ) {
         uint32_t wc = m->types.w[i] >> 16;
         uint32_t op = m->types.w[i] & 0xffffu;
         if (op == SpvOpVariable && wc >= 4 && m->types.w[i + 2] == exist_pc_var)
            pc_ptr_ty = m->types.w[i + 1];
         i += wc ? wc : 1;
      }

      struct spv_buf nt = {0};
      struct spv_buf deferred_st = {0};
      struct spv_buf deferred_rest = {0};
      for (size_t i = 0; i < m->types.len; ) {
         uint32_t wc = m->types.w[i] >> 16;
         uint32_t op = m->types.w[i] & 0xffffu;
         if (op == SpvOpTypeStruct && wc >= 2 && m->types.w[i + 1] == exist_pc_struct) {
            new_member_idx = wc - 2;
            uint16_t nwc = (uint16_t)(wc + 1);
            sb_push(&deferred_st, ((uint32_t)nwc << 16) | SpvOpTypeStruct);
            sb_append(&deferred_st, &m->types.w[i + 1], wc - 1);
            sb_push(&deferred_st, ac->t_ptr_aux);
         } else if ((op == SpvOpTypePointer && wc == 4 && m->types.w[i + 1] == pc_ptr_ty) ||
                    (op == SpvOpVariable && wc >= 4 && m->types.w[i + 2] == exist_pc_var)) {
            sb_append(&deferred_rest, &m->types.w[i], wc);
         } else {
            sb_append(&nt, &m->types.w[i], wc);
         }
         i += wc ? wc : 1;
      }
      sb_append(&nt, deferred_st.w, deferred_st.len);
      sb_append(&nt, deferred_rest.w, deferred_rest.len);
      sb_free(&deferred_st);
      sb_free(&deferred_rest);
      sb_free(&m->types);
      m->types = nt;

      sb_emit(&m->annots, SpvOpMemberDecorate, 5,
              exist_pc_struct, new_member_idx, SpvDecOffset, MALEOON_AUX_PC_OFFSET);
      ac->pc_var_id = exist_pc_var;
      ac->pc_aux_member_const = mod_find_const_u32(m, ac->t_u32, new_member_idx, true);
      mod_entry_replace_interfaces(m, NULL, 0, &exist_pc_var, 1);
   } else {
      uint32_t pc_st = mod_new_id(m);
      sb_emit(&m->types, SpvOpTypeStruct, 3, pc_st, ac->t_ptr_aux);
      sb_emit(&m->annots, SpvOpDecorate, 3, pc_st, SpvDecBlock);
      sb_emit(&m->annots, SpvOpMemberDecorate, 5, pc_st, 0, SpvDecOffset, MALEOON_AUX_PC_OFFSET);
      uint32_t pc_ptr = mod_find_or_add_ptr(m, SpvSCPushConstant, pc_st);
      ac->pc_var_id = mod_new_id(m);
      sb_emit(&m->types, SpvOpVariable, 4, pc_ptr, ac->pc_var_id, SpvSCPushConstant);
      ac->pc_aux_member_const = ac->c_u0;
      mod_entry_replace_interfaces(m, NULL, 0, &ac->pc_var_id, 1);
   }
}

/* Load raw 32-bit word at arbitrary byte_off from a RawU32 BDA buffer (handles unaligned offsets!) */
static uint32_t
emit_load_raw_u32(struct spv_mod *m, struct spv_buf *b, const struct aux_bda_ctx *ac,
                  uint32_t vbo_ptr, uint32_t byte_off, bool aligned4)
{
   uint32_t widx = mod_new_id(m);
   sb_emit(b, SpvOpShiftRightLogical, 5, ac->t_u32, widx, byte_off, ac->c_u2);
   uint32_t p0 = mod_new_id(m);
   sb_emit(b, SpvOpAccessChain, 6, ac->t_ptr_psb_u32, p0, vbo_ptr, ac->c_u0, widx);
   uint32_t w0 = mod_new_id(m);
   sb_emit(b, SpvOpLoad, 6, ac->t_u32, w0, p0, SpvMemAccessAligned, 4);
   if (aligned4)
      return w0;

   /* Unaligned fallback: combine w0 and w1 */
   uint32_t rem = mod_new_id(m);
   sb_emit(b, SpvOpBitwiseAnd, 5, ac->t_u32, rem, byte_off, ac->c_u3);
   uint32_t is_al = mod_new_id(m);
   sb_emit(b, SpvOpIEqual, 5, ac->t_bool, is_al, rem, ac->c_u0);
   uint32_t shl = mod_new_id(m);
   sb_emit(b, SpvOpShiftLeftLogical, 5, ac->t_u32, shl, rem, ac->c_u3); /* rem * 8 */
   uint32_t inv_sh = mod_new_id(m);
   sb_emit(b, SpvOpISub, 5, ac->t_u32, inv_sh, ac->c_u32, shl);
   uint32_t widx1 = mod_new_id(m);
   sb_emit(b, SpvOpIAdd, 5, ac->t_u32, widx1, widx, ac->c_u1);
   uint32_t p1 = mod_new_id(m);
   sb_emit(b, SpvOpAccessChain, 6, ac->t_ptr_psb_u32, p1, vbo_ptr, ac->c_u0, widx1);
   uint32_t w1 = mod_new_id(m);
   sb_emit(b, SpvOpLoad, 6, ac->t_u32, w1, p1, SpvMemAccessAligned, 4);
   uint32_t lo = mod_new_id(m);
   sb_emit(b, SpvOpShiftRightLogical, 5, ac->t_u32, lo, w0, shl);
   uint32_t hi = mod_new_id(m);
   sb_emit(b, SpvOpShiftLeftLogical, 5, ac->t_u32, hi, w1, inv_sh);
   uint32_t comb = mod_new_id(m);
   sb_emit(b, SpvOpBitwiseOr, 5, ac->t_u32, comb, lo, hi);
   uint32_t res = mod_new_id(m);
   sb_emit(b, SpvOpSelect, 6, ac->t_u32, res, is_al, w0, comb);
   return res;
}

/* Decode VkFormat at byte_off into up to 4 scalar IDs of target scalar type (f32/i32/u32) */
static void
emit_decode_format(struct spv_mod *m, struct spv_buf *b, const struct aux_bda_ctx *ac,
                   uint32_t vbo_ptr, uint32_t base_byte_off, VkFormat fmt,
                   bool aligned4, uint32_t dst_scalar_ty, uint32_t out_comps[4])
{
   bool dst_is_f32 = (dst_scalar_ty == ac->t_f32);
   bool dst_is_i32 = (dst_scalar_ty == ac->t_i32);

   uint32_t def0 = dst_is_f32 ? mod_find_const_f32(m, ac->t_f32, 0.0f)
                              : mod_find_const_u32(m, dst_scalar_ty, 0, true);
   uint32_t def1 = dst_is_f32 ? mod_find_const_f32(m, ac->t_f32, 1.0f)
                              : mod_find_const_u32(m, dst_scalar_ty, 1, true);
   out_comps[0] = def0; out_comps[1] = def0; out_comps[2] = def0; out_comps[3] = def1;

   uint32_t n32 = 0;
   bool is_f32_fmt = false, is_u32_fmt = false, is_i32_fmt = false;
   switch (fmt) {
   case VK_FORMAT_R32_SFLOAT:          n32 = 1; is_f32_fmt = true; break;
   case VK_FORMAT_R32G32_SFLOAT:       n32 = 2; is_f32_fmt = true; break;
   case VK_FORMAT_R32G32B32_SFLOAT:    n32 = 3; is_f32_fmt = true; break;
   case VK_FORMAT_R32G32B32A32_SFLOAT: n32 = 4; is_f32_fmt = true; break;
   case VK_FORMAT_R32_UINT:            n32 = 1; is_u32_fmt = true; break;
   case VK_FORMAT_R32G32_UINT:         n32 = 2; is_u32_fmt = true; break;
   case VK_FORMAT_R32G32B32_UINT:      n32 = 3; is_u32_fmt = true; break;
   case VK_FORMAT_R32G32B32A32_UINT:   n32 = 4; is_u32_fmt = true; break;
   case VK_FORMAT_R32_SINT:            n32 = 1; is_i32_fmt = true; break;
   case VK_FORMAT_R32G32_SINT:         n32 = 2; is_i32_fmt = true; break;
   case VK_FORMAT_R32G32B32_SINT:      n32 = 3; is_i32_fmt = true; break;
   case VK_FORMAT_R32G32B32A32_SINT:   n32 = 4; is_i32_fmt = true; break;
   default: break;
   }

   if (n32 > 0) {
      for (uint32_t c = 0; c < n32; c++) {
         uint32_t off = base_byte_off;
         if (c > 0) {
            off = mod_new_id(m);
            sb_emit(b, SpvOpIAdd, 5, ac->t_u32, off, base_byte_off,
                    mod_find_const_u32(m, ac->t_u32, c * 4, true));
         }
         uint32_t raw = emit_load_raw_u32(m, b, ac, vbo_ptr, off, aligned4);
         if (is_f32_fmt && dst_is_f32) {
            uint32_t fv = mod_new_id(m);
            sb_emit(b, SpvOpBitcast, 4, ac->t_f32, fv, raw);
            out_comps[c] = fv;
         } else if ((is_u32_fmt || is_i32_fmt) && dst_is_f32) {
            uint32_t fv = mod_new_id(m);
            if (is_i32_fmt) {
               uint32_t iv = mod_new_id(m);
               sb_emit(b, SpvOpBitcast, 4, ac->t_i32, iv, raw);
               sb_emit(b, SpvOpConvertSToF, 4, ac->t_f32, fv, iv);
            } else {
               sb_emit(b, SpvOpConvertUToF, 4, ac->t_f32, fv, raw);
            }
            out_comps[c] = fv;
         } else if (dst_is_i32) {
            uint32_t iv = mod_new_id(m);
            sb_emit(b, SpvOpBitcast, 4, ac->t_i32, iv, raw);
            out_comps[c] = iv;
         } else {
            out_comps[c] = raw;
         }
      }
      return;
   }

   /* 8-bit formats */
   uint32_t n8 = 0;
   bool is_unorm = false, is_snorm = false, is_sint = false, is_bgra = false;
   switch (fmt) {
   case VK_FORMAT_R8_UNORM:          n8 = 1; is_unorm = true; break;
   case VK_FORMAT_R8G8_UNORM:        n8 = 2; is_unorm = true; break;
   case VK_FORMAT_R8G8B8_UNORM:      n8 = 3; is_unorm = true; break;
   case VK_FORMAT_R8G8B8A8_UNORM:    n8 = 4; is_unorm = true; break;
   case VK_FORMAT_B8G8R8A8_UNORM:    n8 = 4; is_unorm = true; is_bgra = true; break;
   case VK_FORMAT_R8_SNORM:          n8 = 1; is_snorm = true; break;
   case VK_FORMAT_R8G8_SNORM:        n8 = 2; is_snorm = true; break;
   case VK_FORMAT_R8G8B8_SNORM:      n8 = 3; is_snorm = true; break;
   case VK_FORMAT_R8G8B8A8_SNORM:    n8 = 4; is_snorm = true; break;
   case VK_FORMAT_R8_UINT:           n8 = 1; break;
   case VK_FORMAT_R8G8_UINT:         n8 = 2; break;
   case VK_FORMAT_R8G8B8_UINT:       n8 = 3; break;
   case VK_FORMAT_R8G8B8A8_UINT:     n8 = 4; break;
   case VK_FORMAT_R8_SINT:           n8 = 1; is_sint = true; break;
   case VK_FORMAT_R8G8_SINT:         n8 = 2; is_sint = true; break;
   case VK_FORMAT_R8G8B8_SINT:       n8 = 3; is_sint = true; break;
   case VK_FORMAT_R8G8B8A8_SINT:     n8 = 4; is_sint = true; break;
   case VK_FORMAT_R8_USCALED:        n8 = 1; break;
   case VK_FORMAT_R8G8_USCALED:      n8 = 2; break;
   case VK_FORMAT_R8G8B8_USCALED:    n8 = 3; break;
   case VK_FORMAT_R8G8B8A8_USCALED:  n8 = 4; break;
   case VK_FORMAT_R8_SSCALED:        n8 = 1; is_sint = true; break;
   case VK_FORMAT_R8G8_SSCALED:      n8 = 2; is_sint = true; break;
   case VK_FORMAT_R8G8B8_SSCALED:    n8 = 3; is_sint = true; break;
   case VK_FORMAT_R8G8B8A8_SSCALED:  n8 = 4; is_sint = true; break;
   default: break;
   }
   if (n8 > 0) {
      uint32_t raw = emit_load_raw_u32(m, b, ac, vbo_ptr, base_byte_off, aligned4);
      uint32_t c_inv255 = mod_find_const_f32(m, ac->t_f32, 1.0f / 255.0f);
      uint32_t c_inv127 = mod_find_const_f32(m, ac->t_f32, 1.0f / 127.0f);
      uint32_t c_m1 = mod_find_const_f32(m, ac->t_f32, -1.0f);
      for (uint32_t c = 0; c < n8; c++) {
         uint32_t bit_off = mod_find_const_u32(m, ac->t_u32, c * 8, true);
         uint32_t dst_c = is_bgra ? (c == 0 ? 2 : (c == 2 ? 0 : c)) : c;
         if (is_snorm || is_sint) {
            uint32_t raw_i = mod_new_id(m);
            sb_emit(b, SpvOpBitcast, 4, ac->t_i32, raw_i, raw);
            uint32_t ext = mod_new_id(m);
            sb_emit(b, SpvOpBitFieldSExtract, 6, ac->t_i32, ext, raw_i, bit_off, ac->c_u8);
            if (dst_is_f32) {
               uint32_t fv = mod_new_id(m);
               sb_emit(b, SpvOpConvertSToF, 4, ac->t_f32, fv, ext);
               if (is_snorm) {
                  uint32_t sc = mod_new_id(m);
                  sb_emit(b, SpvOpFMul, 5, ac->t_f32, sc, fv, c_inv127);
                  uint32_t cl = mod_new_id(m);
                  sb_emit(b, SpvOpExtInst, 7, ac->t_f32, cl, ac->glsl_ext, GLSLstd450FMax, sc, c_m1);
                  fv = cl;
               }
               out_comps[dst_c] = fv;
            } else if (dst_is_i32) {
               out_comps[dst_c] = ext;
            } else {
               uint32_t uv = mod_new_id(m);
               sb_emit(b, SpvOpBitcast, 4, ac->t_u32, uv, ext);
               out_comps[dst_c] = uv;
            }
         } else {
            uint32_t ext = mod_new_id(m);
            sb_emit(b, SpvOpBitFieldUExtract, 6, ac->t_u32, ext, raw, bit_off, ac->c_u8);
            if (dst_is_f32) {
               uint32_t fv = mod_new_id(m);
               sb_emit(b, SpvOpConvertUToF, 4, ac->t_f32, fv, ext);
               if (is_unorm) {
                  uint32_t sc = mod_new_id(m);
                  sb_emit(b, SpvOpFMul, 5, ac->t_f32, sc, fv, c_inv255);
                  fv = sc;
               }
               out_comps[dst_c] = fv;
            } else if (dst_is_i32) {
               uint32_t iv = mod_new_id(m);
               sb_emit(b, SpvOpBitcast, 4, ac->t_i32, iv, ext);
               out_comps[dst_c] = iv;
            } else {
               out_comps[dst_c] = ext;
            }
         }
      }
      return;
   }

   /* 16-bit formats (SFLOAT / UNORM / SNORM / UINT / SINT) */
   uint32_t n16 = 0;
   bool is_f16 = false;
   switch (fmt) {
   case VK_FORMAT_R16_SFLOAT:          n16 = 1; is_f16 = true; break;
   case VK_FORMAT_R16G16_SFLOAT:       n16 = 2; is_f16 = true; break;
   case VK_FORMAT_R16G16B16_SFLOAT:    n16 = 3; is_f16 = true; break;
   case VK_FORMAT_R16G16B16A16_SFLOAT: n16 = 4; is_f16 = true; break;
   case VK_FORMAT_R16_UNORM:           n16 = 1; is_unorm = true; break;
   case VK_FORMAT_R16G16_UNORM:        n16 = 2; is_unorm = true; break;
   case VK_FORMAT_R16G16B16_UNORM:     n16 = 3; is_unorm = true; break;
   case VK_FORMAT_R16G16B16A16_UNORM:  n16 = 4; is_unorm = true; break;
   case VK_FORMAT_R16_SNORM:           n16 = 1; is_snorm = true; break;
   case VK_FORMAT_R16G16_SNORM:        n16 = 2; is_snorm = true; break;
   case VK_FORMAT_R16G16B16_SNORM:     n16 = 3; is_snorm = true; break;
   case VK_FORMAT_R16G16B16A16_SNORM:  n16 = 4; is_snorm = true; break;
   case VK_FORMAT_R16_UINT:            n16 = 1; break;
   case VK_FORMAT_R16G16_UINT:         n16 = 2; break;
   case VK_FORMAT_R16G16B16_UINT:      n16 = 3; break;
   case VK_FORMAT_R16G16B16A16_UINT:   n16 = 4; break;
   case VK_FORMAT_R16_SINT:            n16 = 1; is_sint = true; break;
   case VK_FORMAT_R16G16_SINT:         n16 = 2; is_sint = true; break;
   case VK_FORMAT_R16G16B16_SINT:      n16 = 3; is_sint = true; break;
   case VK_FORMAT_R16G16B16A16_SINT:   n16 = 4; is_sint = true; break;
   default: break;
   }
   if (n16 > 0) {
      uint32_t w0 = emit_load_raw_u32(m, b, ac, vbo_ptr, base_byte_off, aligned4);
      uint32_t w1 = w0;
      if (n16 > 2) {
         uint32_t off4 = mod_new_id(m);
         sb_emit(b, SpvOpIAdd, 5, ac->t_u32, off4, base_byte_off, ac->c_u4);
         w1 = emit_load_raw_u32(m, b, ac, vbo_ptr, off4, aligned4);
      }
      if (is_f16) {
         uint32_t t_v2f = mod_find_type_vec(m, ac->t_f32, 2);
         uint32_t p0 = mod_new_id(m);
         sb_emit(b, SpvOpExtInst, 6, t_v2f, p0, ac->glsl_ext, GLSLstd450UnpackHalf2x16, w0);
         uint32_t p1 = p0;
         if (n16 > 2) {
            p1 = mod_new_id(m);
            sb_emit(b, SpvOpExtInst, 6, t_v2f, p1, ac->glsl_ext, GLSLstd450UnpackHalf2x16, w1);
         }
         for (uint32_t c = 0; c < n16; c++) {
            uint32_t fv = mod_new_id(m);
            sb_emit(b, SpvOpCompositeExtract, 5, ac->t_f32, fv, (c < 2) ? p0 : p1, c & 1);
            out_comps[c] = fv;
         }
      } else {
         uint32_t c_inv65535 = mod_find_const_f32(m, ac->t_f32, 1.0f / 65535.0f);
         uint32_t c_inv32767 = mod_find_const_f32(m, ac->t_f32, 1.0f / 32767.0f);
         uint32_t c_m1 = mod_find_const_f32(m, ac->t_f32, -1.0f);
         for (uint32_t c = 0; c < n16; c++) {
            uint32_t src_w = (c < 2) ? w0 : w1;
            uint32_t bit_off = (c & 1) ? ac->c_u16 : ac->c_u0;
            if (is_snorm || is_sint) {
               uint32_t wi = mod_new_id(m);
               sb_emit(b, SpvOpBitcast, 4, ac->t_i32, wi, src_w);
               uint32_t ext = mod_new_id(m);
               sb_emit(b, SpvOpBitFieldSExtract, 6, ac->t_i32, ext, wi, bit_off, ac->c_u16);
               if (dst_is_f32) {
                  uint32_t fv = mod_new_id(m);
                  sb_emit(b, SpvOpConvertSToF, 4, ac->t_f32, fv, ext);
                  if (is_snorm) {
                     uint32_t sc = mod_new_id(m);
                     sb_emit(b, SpvOpFMul, 5, ac->t_f32, sc, fv, c_inv32767);
                     uint32_t cl = mod_new_id(m);
                     sb_emit(b, SpvOpExtInst, 7, ac->t_f32, cl, ac->glsl_ext, GLSLstd450FMax, sc, c_m1);
                     fv = cl;
                  }
                  out_comps[c] = fv;
               } else {
                  out_comps[c] = dst_is_i32 ? ext : ({ uint32_t u = mod_new_id(m); sb_emit(b, SpvOpBitcast, 4, ac->t_u32, u, ext); u; });
               }
            } else {
               uint32_t ext = mod_new_id(m);
               sb_emit(b, SpvOpBitFieldUExtract, 6, ac->t_u32, ext, src_w, bit_off, ac->c_u16);
               if (dst_is_f32) {
                  uint32_t fv = mod_new_id(m);
                  sb_emit(b, SpvOpConvertUToF, 4, ac->t_f32, fv, ext);
                  if (is_unorm) {
                     uint32_t sc = mod_new_id(m);
                     sb_emit(b, SpvOpFMul, 5, ac->t_f32, sc, fv, c_inv65535);
                     fv = sc;
                  }
                  out_comps[c] = fv;
               } else {
                  out_comps[c] = dst_is_i32 ? ({ uint32_t iv = mod_new_id(m); sb_emit(b, SpvOpBitcast, 4, ac->t_i32, iv, ext); iv; }) : ext;
               }
            }
         }
      }
      return;
   }

   /* 10_10_10_2 packed formats (GL 3.3 vertex_type_2_10_10_10_rev) */
   if (fmt == VK_FORMAT_A2B10G10R10_UNORM_PACK32 || fmt == VK_FORMAT_A2R10G10B10_UNORM_PACK32 ||
       fmt == VK_FORMAT_A2B10G10R10_SNORM_PACK32 || fmt == VK_FORMAT_A2R10G10B10_SNORM_PACK32) {
      bool sn = (fmt == VK_FORMAT_A2B10G10R10_SNORM_PACK32 || fmt == VK_FORMAT_A2R10G10B10_SNORM_PACK32);
      bool bg = (fmt == VK_FORMAT_A2R10G10B10_UNORM_PACK32 || fmt == VK_FORMAT_A2R10G10B10_SNORM_PACK32);
      uint32_t raw = emit_load_raw_u32(m, b, ac, vbo_ptr, base_byte_off, aligned4);
      const uint32_t offs[4] = { 0, 10, 20, 30 };
      const uint32_t lens[4] = { 10, 10, 10, 2 };
      const float uinv[4] = { 1.0f/1023.0f, 1.0f/1023.0f, 1.0f/1023.0f, 1.0f/3.0f };
      const float sinv[4] = { 1.0f/511.0f, 1.0f/511.0f, 1.0f/511.0f, 1.0f };
      uint32_t c_m1 = mod_find_const_f32(m, ac->t_f32, -1.0f);
      for (uint32_t c = 0; c < 4; c++) {
         uint32_t dc = bg ? (c == 0 ? 2 : (c == 2 ? 0 : c)) : c;
         uint32_t bo = mod_find_const_u32(m, ac->t_u32, offs[c], true);
         uint32_t bl = mod_find_const_u32(m, ac->t_u32, lens[c], true);
         if (sn) {
            uint32_t wi = mod_new_id(m);
            sb_emit(b, SpvOpBitcast, 4, ac->t_i32, wi, raw);
            uint32_t ex = mod_new_id(m);
            sb_emit(b, SpvOpBitFieldSExtract, 6, ac->t_i32, ex, wi, bo, bl);
            uint32_t fv = mod_new_id(m);
            sb_emit(b, SpvOpConvertSToF, 4, ac->t_f32, fv, ex);
            uint32_t sc = mod_new_id(m);
            sb_emit(b, SpvOpFMul, 5, ac->t_f32, sc, fv, mod_find_const_f32(m, ac->t_f32, sinv[c]));
            uint32_t cl = mod_new_id(m);
            sb_emit(b, SpvOpExtInst, 7, ac->t_f32, cl, ac->glsl_ext, GLSLstd450FMax, sc, c_m1);
            out_comps[dc] = cl;
         } else {
            uint32_t ex = mod_new_id(m);
            sb_emit(b, SpvOpBitFieldUExtract, 6, ac->t_u32, ex, raw, bo, bl);
            uint32_t fv = mod_new_id(m);
            sb_emit(b, SpvOpConvertUToF, 4, ac->t_f32, fv, ex);
            uint32_t sc = mod_new_id(m);
            sb_emit(b, SpvOpFMul, 5, ac->t_f32, sc, fv, mod_find_const_f32(m, ac->t_f32, uinv[c]));
            out_comps[dc] = sc;
         }
      }
   }
}

struct div_var_target {
   uint32_t var_id;
   uint32_t pointee_ty;
   uint32_t elem_ty;
   uint32_t ncomps;
   uint32_t priv_ptr_ty;
   struct maleoon_div_attr_desc desc;
};

struct xfb_out_target {
   uint32_t var_id;
   int32_t member_idx; /* -1 if bare variable, >=0 if Block struct member */
   uint32_t pointee_ty;
   uint32_t elem_ty;
   uint32_t ncomps;
   uint32_t xfb_buf;
   uint32_t xfb_off;
   uint32_t xfb_stride;
};

bool
maleoon_spv_rewrite_vs(const uint32_t *words, size_t nwords,
                       const struct maleoon_vs_rewrite_info *info,
                       uint32_t **out_words, size_t *out_nwords)
{
   *out_words = NULL;
   *out_nwords = 0;

   bool want_div = info && info->n_div_attrs > 0;
   bool want_xfb = info && info->enable_xfb && maleoon_spv_has_xfb(words, nwords);
   if (!want_div && !want_xfb)
      return true;

   struct spv_mod m;
   if (!mod_parse(&m, words, nwords))
      return false;

   if (m.exec_model != SpvExecVertex) {
      mod_free(&m);
      return true;
   }

   /* 1. Match divisored Input attributes by Location */
   struct div_var_target divs[MALEOON_MAX_DIV_ATTRS];
   uint32_t n_divs = 0;
   if (want_div) {
      for (size_t i = 0; i < m.types.len && n_divs < MALEOON_MAX_DIV_ATTRS; ) {
         uint32_t wc = m.types.w[i] >> 16;
         uint32_t op = m.types.w[i] & 0xffffu;
         if (op == SpvOpVariable && wc >= 4 && m.types.w[i + 3] == SpvSCInput) {
            uint32_t ptr_ty = m.types.w[i + 1];
            uint32_t var_id = m.types.w[i + 2];
            uint32_t loc = 0xffffffffu;
            if (mod_get_var_dec_u32(&m, var_id, SpvDecLocation, &loc)) {
               for (uint32_t d = 0; d < info->n_div_attrs; d++) {
                  if (info->div_attrs[d].location == loc) {
                     uint32_t pop = 0, psc = 0, pty = 0;
                     lookup_type_info(&m, ptr_ty, &pop, &psc, &pty);
                     uint32_t vop = 0, va = 0, vb = 0;
                     lookup_type_info(&m, pty, &vop, &va, &vb);
                     uint32_t ety = (vop == SpvOpTypeVector) ? va : pty;
                     uint32_t nc = (vop == SpvOpTypeVector) ? vb : 1;
                     divs[n_divs++] = (struct div_var_target){
                        .var_id = var_id, .pointee_ty = pty,
                        .elem_ty = ety, .ncomps = nc,
                        .desc = info->div_attrs[d],
                     };
                     break;
                  }
               }
            }
         }
         i += wc ? wc : 1;
      }
   }

   /* 2. Collect all XFB-decorated Output variables / struct members */
   struct xfb_out_target xfbs[32];
   uint32_t n_xfbs = 0;
   uint32_t xfb_out_vars[32];
   uint32_t n_xfb_out_vars = 0;
   uint32_t xfb_out_structs[8];
   uint32_t n_xfb_out_structs = 0;

   if (want_xfb) {
      for (size_t i = 0; i < m.types.len && n_xfbs < 32; ) {
         uint32_t wc = m.types.w[i] >> 16;
         uint32_t op = m.types.w[i] & 0xffffu;
         if (op == SpvOpVariable && wc >= 4 && m.types.w[i + 3] == SpvSCOutput) {
            uint32_t ptr_ty = m.types.w[i + 1];
            uint32_t var_id = m.types.w[i + 2];
            uint32_t pop = 0, psc = 0, pty = 0;
            lookup_type_info(&m, ptr_ty, &pop, &psc, &pty);

            uint32_t buf_i = 0, off_i = 0, str_i = 0;
            if (mod_get_var_dec_u32(&m, var_id, SpvDecXfbBuffer, &buf_i)) {
               mod_get_var_dec_u32(&m, var_id, SpvDecOffset, &off_i);
               if (!mod_get_var_dec_u32(&m, var_id, SpvDecXfbStride, &str_i) && buf_i < 4)
                  str_i = info->xfb_strides[buf_i];
               uint32_t vop = 0, va = 0, vb = 0;
               lookup_type_info(&m, pty, &vop, &va, &vb);
               if (vop == SpvOpTypeStruct) {
                  /* Struct output (e.g. gl_PerVertex) with per-member Offset/XfbBuffer */
                  if (n_xfb_out_structs < 8) xfb_out_structs[n_xfb_out_structs++] = pty;
                  for (size_t t = 0; t < m.types.len; ) {
                     uint32_t twc = m.types.w[t] >> 16;
                     uint32_t top = m.types.w[t] & 0xffffu;
                     if (top == SpvOpTypeStruct && m.types.w[t + 1] == pty) {
                        for (uint32_t mi = 0; mi < twc - 2 && n_xfbs < 32; mi++) {
                           uint32_t m_off = 0, m_buf = buf_i, m_str = str_i;
                           if (mod_get_member_dec_u32(&m, pty, mi, SpvDecOffset, &m_off)) {
                              mod_get_member_dec_u32(&m, pty, mi, SpvDecXfbBuffer, &m_buf);
                              mod_get_member_dec_u32(&m, pty, mi, SpvDecXfbStride, &m_str);
                              uint32_t mty = m.types.w[t + 2 + mi];
                              uint32_t mop = 0, ma = 0, mb = 0;
                              lookup_type_info(&m, mty, &mop, &ma, &mb);
                              if (mop == SpvOpTypeVector || mop == SpvOpTypeFloat || mop == SpvOpTypeInt) {
                                 xfbs[n_xfbs++] = (struct xfb_out_target){
                                    .var_id = var_id, .member_idx = (int32_t)mi,
                                    .pointee_ty = mty,
                                    .elem_ty = (mop == SpvOpTypeVector) ? ma : mty,
                                    .ncomps = (mop == SpvOpTypeVector) ? mb : 1,
                                    .xfb_buf = m_buf, .xfb_off = m_off, .xfb_stride = m_str,
                                 };
                              }
                           }
                        }
                        break;
                     }
                     t += twc ? twc : 1;
                  }
               } else if (vop == SpvOpTypeVector || vop == SpvOpTypeFloat || vop == SpvOpTypeInt) {
                  xfbs[n_xfbs++] = (struct xfb_out_target){
                     .var_id = var_id, .member_idx = -1,
                     .pointee_ty = pty,
                     .elem_ty = (vop == SpvOpTypeVector) ? va : pty,
                     .ncomps = (vop == SpvOpTypeVector) ? vb : 1,
                     .xfb_buf = buf_i, .xfb_off = off_i, .xfb_stride = str_i,
                  };
               }
               if (n_xfb_out_vars < 32) xfb_out_vars[n_xfb_out_vars++] = var_id;
            }
         }
         i += wc ? wc : 1;
      }
   }

   /* Propagate XfbStride across all outputs targeting the same buffer */
   uint32_t buf_strides[MALEOON_MAX_XFB_BUFS] = {0};
   for (uint32_t b = 0; b < MALEOON_MAX_XFB_BUFS; b++)
      if (info) buf_strides[b] = info->xfb_strides[b];
   for (uint32_t x = 0; x < n_xfbs; x++) {
      if (xfbs[x].xfb_buf < MALEOON_MAX_XFB_BUFS && xfbs[x].xfb_stride > buf_strides[xfbs[x].xfb_buf])
         buf_strides[xfbs[x].xfb_buf] = xfbs[x].xfb_stride;
   }
   for (uint32_t x = 0; x < n_xfbs; x++) {
      if (xfbs[x].xfb_buf < MALEOON_MAX_XFB_BUFS && xfbs[x].xfb_stride == 0)
         xfbs[x].xfb_stride = buf_strides[xfbs[x].xfb_buf];
   }

   if (n_divs == 0 && !want_xfb) {
      mod_free(&m);
      return true;
   }

   /* 3. Set up shared BDA AuxBlock + PushConstant[240] if needed */
   struct aux_bda_ctx ac;
   bool need_bda = (n_divs > 0 || n_xfbs > 0);
   if (need_bda) {
      mod_setup_aux_bda(&m, &ac);
      ac.v_inst_idx = mod_find_or_add_builtin_i32_input(&m, &ac, SpvBuiltInInstanceIndex, &ac.v_inst_idx_ty);
      if (n_xfbs > 0)
         ac.v_vtx_idx = mod_find_or_add_builtin_i32_input(&m, &ac, SpvBuiltInVertexIndex, &ac.v_vtx_idx_ty);
   }

   /* 4. Convert divisored Input vars -> Private vars (strip from OpEntryPoint for BiSheng) */
   if (n_divs > 0) {
      uint32_t rem_ids[MALEOON_MAX_DIV_ATTRS];
      for (uint32_t d = 0; d < n_divs; d++) {
         divs[d].priv_ptr_ty = mod_find_or_add_ptr(&m, SpvSCPrivate, divs[d].pointee_ty);
         rem_ids[d] = divs[d].var_id;
      }
      mod_entry_replace_interfaces(&m, rem_ids, n_divs, NULL, 0);

      /* Move converted OpVariables to end of m.types so their newly emitted Private pointer types precede them */
      struct spv_buf nt = {0}, moved_vars = {0};
      for (size_t i = 0; i < m.types.len; ) {
         uint32_t wc = m.types.w[i] >> 16;
         uint32_t op = m.types.w[i] & 0xffffu;
         bool matched = false;
         if (op == SpvOpVariable && wc >= 4) {
            for (uint32_t d = 0; d < n_divs; d++) {
               if (m.types.w[i + 2] == divs[d].var_id) {
                  sb_emit(&moved_vars, SpvOpVariable, 4, divs[d].priv_ptr_ty, divs[d].var_id, SpvSCPrivate);
                  matched = true;
                  break;
               }
            }
         }
         if (!matched)
            sb_append(&nt, &m.types.w[i], wc);
         i += wc ? wc : 1;
      }
      sb_append(&nt, moved_vars.w, moved_vars.len);
      sb_free(&moved_vars);
      sb_free(&m.types);
      m.types = nt;
   }

   /* 5. Strip XFB capability / execution mode / decorations & divisored Input Location decorations */
   if (want_xfb) {
      struct spv_buf nc = {0};
      for (size_t i = 0; i < m.caps.len; ) {
         uint32_t wc = m.caps.w[i] >> 16;
         if (!(wc >= 2 && m.caps.w[i + 1] == SpvCapTransformFeedback))
            sb_append(&nc, &m.caps.w[i], wc);
         i += wc ? wc : 1;
      }
      sb_free(&m.caps); m.caps = nc;

      struct spv_buf nm = {0};
      for (size_t i = 0; i < m.modes.len; ) {
         uint32_t wc = m.modes.w[i] >> 16;
         uint32_t op = m.modes.w[i] & 0xffffu;
         if (!(op == SpvOpExecutionMode && wc >= 3 && m.modes.w[i + 2] == SpvExecModeXfb))
            sb_append(&nm, &m.modes.w[i], wc);
         i += wc ? wc : 1;
      }
      sb_free(&m.modes); m.modes = nm;
   }

   {
      struct spv_buf na = {0};
      for (size_t a = 0; a < m.annots.len; ) {
         uint32_t awc = m.annots.w[a] >> 16;
         uint32_t aop = m.annots.w[a] & 0xffffu;
         bool drop = false;
         if (aop == SpvOpDecorate && awc >= 3) {
            uint32_t target = m.annots.w[a + 1];
            uint32_t dec = m.annots.w[a + 2];
            if (want_xfb && (dec == SpvDecXfbBuffer || dec == SpvDecXfbStride || dec == SpvDecStream))
               drop = true;
            if (want_xfb && dec == SpvDecOffset) {
               for (uint32_t k = 0; k < n_xfb_out_vars; k++)
                  if (xfb_out_vars[k] == target) { drop = true; break; }
            }
            if (n_divs > 0) {
               for (uint32_t d = 0; d < n_divs; d++)
                  if (divs[d].var_id == target) { drop = true; break; }
            }
         } else if (want_xfb && aop == SpvOpMemberDecorate && awc >= 4) {
            uint32_t st = m.annots.w[a + 1];
            uint32_t dec = m.annots.w[a + 3];
            if (dec == SpvDecXfbBuffer || dec == SpvDecXfbStride || dec == SpvDecStream)
               drop = true;
            if (dec == SpvDecOffset) {
               for (uint32_t k = 0; k < n_xfb_out_structs; k++)
                  if (xfb_out_structs[k] == st) { drop = true; break; }
            }
         }
         if (!drop)
            sb_append(&na, &m.annots.w[a], awc);
         a += awc ? awc : 1;
      }
      sb_free(&m.annots);
      m.annots = na;
   }

   /* 6. Build entry-block prologue (Pass B: BDA vertex pulling) */
   struct spv_buf prologue = {0};
   if (n_divs > 0) {
      uint32_t p_aux = mod_new_id(&m);
      sb_emit(&prologue, SpvOpAccessChain, 5, ac.t_ptr_pc_aux, p_aux, ac.pc_var_id, ac.pc_aux_member_const);
      uint32_t aux = mod_new_id(&m);
      sb_emit(&prologue, SpvOpLoad, 4, ac.t_ptr_aux, aux, p_aux);

      uint32_t p_fi = mod_new_id(&m);
      sb_emit(&prologue, SpvOpAccessChain, 5, ac.t_ptr_psb_u32, p_fi, aux, ac.c_u0);
      uint32_t fi = mod_new_id(&m);
      sb_emit(&prologue, SpvOpLoad, 6, ac.t_u32, fi, p_fi, SpvMemAccessAligned, 4);

      uint32_t inst_u = emit_load_builtin_u32(&m, &prologue, &ac, ac.v_inst_idx, ac.v_inst_idx_ty);
      uint32_t rel_inst = mod_new_id(&m);
      sb_emit(&prologue, SpvOpISub, 5, ac.t_u32, rel_inst, inst_u, fi);

      for (uint32_t d = 0; d < n_divs; d++) {
         const struct div_var_target *dv = &divs[d];
         uint32_t c_bind = mod_find_const_u32(&m, ac.t_u32, dv->desc.binding, true);
         uint32_t p_vbo = mod_new_id(&m);
         sb_emit(&prologue, SpvOpAccessChain, 6, ac.t_ptr_psb_ptr_raw, p_vbo, aux, ac.c_u4, c_bind);
         uint32_t vbo = mod_new_id(&m);
         sb_emit(&prologue, SpvOpLoad, 6, ac.t_ptr_raw_u32, vbo, p_vbo, SpvMemAccessAligned, 8);

         uint32_t p_str = mod_new_id(&m);
         sb_emit(&prologue, SpvOpAccessChain, 6, ac.t_ptr_psb_u32, p_str, aux, ac.c_u5, c_bind);
         uint32_t stride = mod_new_id(&m);
         sb_emit(&prologue, SpvOpLoad, 6, ac.t_u32, stride, p_str, SpvMemAccessAligned, 4);

         /* Effective vertex index:
          * divisor == 0 -> firstInstance
          * divisor >  0 -> firstInstance + (gl_InstanceIndex - firstInstance) / divisor */
         uint32_t eff_idx = fi;
         if (dv->desc.divisor > 0) {
            uint32_t c_div = mod_find_const_u32(&m, ac.t_u32, dv->desc.divisor, true);
            uint32_t quot = mod_new_id(&m);
            sb_emit(&prologue, SpvOpUDiv, 5, ac.t_u32, quot, rel_inst, c_div);
            eff_idx = mod_new_id(&m);
            sb_emit(&prologue, SpvOpIAdd, 5, ac.t_u32, eff_idx, fi, quot);
         }

         uint32_t byte_off = mod_new_id(&m);
         sb_emit(&prologue, SpvOpIMul, 5, ac.t_u32, byte_off, eff_idx, stride);
         if (dv->desc.offset > 0) {
            uint32_t c_off = mod_find_const_u32(&m, ac.t_u32, dv->desc.offset, true);
            uint32_t bo2 = mod_new_id(&m);
            sb_emit(&prologue, SpvOpIAdd, 5, ac.t_u32, bo2, byte_off, c_off);
            byte_off = bo2;
         }

         bool aligned4 = ((dv->desc.stride & 3) == 0) && ((dv->desc.offset & 3) == 0);
         uint32_t comps[4];
         emit_decode_format(&m, &prologue, &ac, vbo, byte_off, dv->desc.format,
                            aligned4, dv->elem_ty, comps);

         uint32_t val_id = comps[0];
         if (dv->ncomps > 1) {
            val_id = mod_new_id(&m);
            sb_push(&prologue, ((uint32_t)(3 + dv->ncomps) << 16) | SpvOpCompositeConstruct);
            sb_push(&prologue, dv->pointee_ty);
            sb_push(&prologue, val_id);
            for (uint32_t c = 0; c < dv->ncomps; c++)
               sb_push(&prologue, comps[c]);
         }
         sb_emit(&prologue, SpvOpStore, 3, dv->var_id, val_id);
      }
   }

   /* 7. Rewrite entry function: inject prologue, update any Private AccessChains,
    *    and inject Pass C (XFB BDA write) before every OpReturn in main(). */
   struct spv_buf new_funcs = {0};
   bool in_main = false;
   bool prologue_done = false;
   bool seen_entry_label = false;

   for (size_t i = 0; i < m.funcs.len; ) {
      uint32_t wc = m.funcs.w[i] >> 16;
      uint32_t op = m.funcs.w[i] & 0xffffu;

      if (op == SpvOpFunction && wc >= 3) {
         in_main = (m.funcs.w[i + 2] == m.entry_func_id);
         prologue_done = false;
         seen_entry_label = false;
      } else if (op == SpvOpFunctionEnd) {
         in_main = false;
      }

      /* Inject prologue right after entry block's Function OpVariables */
      if (in_main && !prologue_done && seen_entry_label && op != SpvOpVariable && op != SpvOpLine && op != SpvOpNoLine) {
         sb_append(&new_funcs, prologue.w, prologue.len);
         prologue_done = true;
      }

      if (in_main && op == SpvOpLabel && !seen_entry_label) {
         seen_entry_label = true;
         sb_append(&new_funcs, &m.funcs.w[i], wc);
         i += wc;
         continue;
      }

      /* Fix OpAccessChain result pointer storage class if indexing a converted Input->Private var */
      if (n_divs > 0 && (op == SpvOpAccessChain || op == SpvOpInBoundsAccessChain) && wc >= 4) {
         bool hit_div = false;
         for (uint32_t d = 0; d < n_divs; d++) {
            if (m.funcs.w[i + 3] == divs[d].var_id) { hit_div = true; break; }
         }
         if (hit_div) {
            uint32_t old_pty = m.funcs.w[i + 1];
            uint32_t pop = 0, psc = 0, pointee = 0;
            lookup_type_info(&m, old_pty, &pop, &psc, &pointee);
            uint32_t new_pty = mod_find_or_add_ptr(&m, SpvSCPrivate, pointee);
            sb_push(&new_funcs, m.funcs.w[i]);
            sb_push(&new_funcs, new_pty);
            sb_append(&new_funcs, &m.funcs.w[i + 2], wc - 2);
            i += wc;
            continue;
         }
      }

      /* Inject Pass C (XFB BDA write) immediately before OpReturn in main() */
      if (in_main && op == SpvOpReturn && n_xfbs > 0) {
         uint32_t p_aux = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpAccessChain, 5, ac.t_ptr_pc_aux, p_aux, ac.pc_var_id, ac.pc_aux_member_const);
         uint32_t aux = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpLoad, 4, ac.t_ptr_aux, aux, p_aux);

         uint32_t p_act = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpAccessChain, 5, ac.t_ptr_psb_u32, p_act, aux, ac.c_u3);
         uint32_t act = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpLoad, 6, ac.t_u32, act, p_act, SpvMemAccessAligned, 4);
         uint32_t cond = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpINotEqual, 5, ac.t_bool, cond, act, ac.c_u0);

         uint32_t lbl_xfb = mod_new_id(&m);
         uint32_t lbl_end = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpSelectionMerge, 3, lbl_end, 0);
         sb_emit(&new_funcs, SpvOpBranchConditional, 4, cond, lbl_xfb, lbl_end);
         sb_emit(&new_funcs, SpvOpLabel, 2, lbl_xfb);

         /* local_vtx = (vtx_idx - first_vertex) + (inst_idx - first_instance) * draw_vertex_count */
         uint32_t p_fi = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpAccessChain, 5, ac.t_ptr_psb_u32, p_fi, aux, ac.c_u0);
         uint32_t fi = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpLoad, 6, ac.t_u32, fi, p_fi, SpvMemAccessAligned, 4);

         uint32_t p_fv = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpAccessChain, 5, ac.t_ptr_psb_u32, p_fv, aux, ac.c_u1);
         uint32_t fv = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpLoad, 6, ac.t_u32, fv, p_fv, SpvMemAccessAligned, 4);

         uint32_t p_vc = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpAccessChain, 5, ac.t_ptr_psb_u32, p_vc, aux, ac.c_u2);
         uint32_t vc = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpLoad, 6, ac.t_u32, vc, p_vc, SpvMemAccessAligned, 4);

         uint32_t vtx_u = emit_load_builtin_u32(&m, &new_funcs, &ac, ac.v_vtx_idx, ac.v_vtx_idx_ty);
         uint32_t inst_u = emit_load_builtin_u32(&m, &new_funcs, &ac, ac.v_inst_idx, ac.v_inst_idx_ty);

         uint32_t rel_v = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpISub, 5, ac.t_u32, rel_v, vtx_u, fv);
         uint32_t rel_i = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpISub, 5, ac.t_u32, rel_i, inst_u, fi);
         uint32_t inst_off = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpIMul, 5, ac.t_u32, inst_off, rel_i, vc);
         uint32_t local_vtx = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpIAdd, 5, ac.t_u32, local_vtx, rel_v, inst_off);

         for (uint32_t x = 0; x < n_xfbs; x++) {
            const struct xfb_out_target *xt = &xfbs[x];
            if (xt->xfb_buf >= MALEOON_MAX_XFB_BUFS || xt->xfb_stride == 0)
               continue;

            uint32_t c_bi = mod_find_const_u32(&m, ac.t_u32, xt->xfb_buf, true);
            uint32_t c_str = mod_find_const_u32(&m, ac.t_u32, xt->xfb_stride, true);
            uint32_t c_off = mod_find_const_u32(&m, ac.t_u32, xt->xfb_off, true);
            uint32_t c_sz_bytes = mod_find_const_u32(&m, ac.t_u32, xt->ncomps * 4, true);

            /* Load cursor, size, and BDA pointer for buffer xt->xfb_buf */
            uint32_t p_cur = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpAccessChain, 6, ac.t_ptr_psb_u32, p_cur, aux, ac.c_u8, c_bi);
            uint32_t cur = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpLoad, 6, ac.t_u32, cur, p_cur, SpvMemAccessAligned, 4);

            uint32_t p_bsz = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpAccessChain, 6, ac.t_ptr_psb_u32, p_bsz, aux, ac.c_u7, c_bi);
            uint32_t bsz = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpLoad, 6, ac.t_u32, bsz, p_bsz, SpvMemAccessAligned, 4);

            uint32_t vtx_bytes = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpIMul, 5, ac.t_u32, vtx_bytes, local_vtx, c_str);
            uint32_t bpos0 = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpIAdd, 5, ac.t_u32, bpos0, cur, vtx_bytes);
            uint32_t bpos = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpIAdd, 5, ac.t_u32, bpos, bpos0, c_off);
            uint32_t bend = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpIAdd, 5, ac.t_u32, bend, bpos, c_sz_bytes);
            uint32_t in_bounds = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpULessThanEqual, 5, ac.t_bool, in_bounds, bend, bsz);

            uint32_t lbl_wr = mod_new_id(&m);
            uint32_t lbl_next = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpSelectionMerge, 3, lbl_next, 0);
            sb_emit(&new_funcs, SpvOpBranchConditional, 4, in_bounds, lbl_wr, lbl_next);
            sb_emit(&new_funcs, SpvOpLabel, 2, lbl_wr);

            uint32_t p_xbuf = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpAccessChain, 6, ac.t_ptr_psb_ptr_raw, p_xbuf, aux, ac.c_u6, c_bi);
            uint32_t xbuf = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpLoad, 6, ac.t_ptr_raw_u32, xbuf, p_xbuf, SpvMemAccessAligned, 8);

            uint32_t src_ptr = xt->var_id;
            if (xt->member_idx >= 0) {
               uint32_t mptr_ty = mod_find_or_add_ptr(&m, SpvSCOutput, xt->pointee_ty);
               uint32_t cm = mod_find_const_u32(&m, ac.t_u32, (uint32_t)xt->member_idx, true);
               src_ptr = mod_new_id(&m);
               sb_emit(&new_funcs, SpvOpAccessChain, 5, mptr_ty, src_ptr, xt->var_id, cm);
            }
            uint32_t val = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpLoad, 4, xt->pointee_ty, val, src_ptr);

            uint32_t wbase = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpShiftRightLogical, 5, ac.t_u32, wbase, bpos, ac.c_u2);

            for (uint32_t c = 0; c < xt->ncomps; c++) {
               uint32_t comp = val;
               if (xt->ncomps > 1) {
                  comp = mod_new_id(&m);
                  sb_emit(&new_funcs, SpvOpCompositeExtract, 5, xt->elem_ty, comp, val, c);
               }
               uint32_t u32_val = comp;
               if (xt->elem_ty != ac.t_u32) {
                  u32_val = mod_new_id(&m);
                  sb_emit(&new_funcs, SpvOpBitcast, 4, ac.t_u32, u32_val, comp);
               }
               uint32_t widx = wbase;
               if (c > 0) {
                  widx = mod_new_id(&m);
                  sb_emit(&new_funcs, SpvOpIAdd, 5, ac.t_u32, widx, wbase,
                          mod_find_const_u32(&m, ac.t_u32, c, true));
               }
               uint32_t dp = mod_new_id(&m);
               sb_emit(&new_funcs, SpvOpAccessChain, 6, ac.t_ptr_psb_u32, dp, xbuf, ac.c_u0, widx);
               sb_emit(&new_funcs, SpvOpStore, 5, dp, u32_val, SpvMemAccessAligned, 4);
            }

            sb_emit(&new_funcs, SpvOpBranch, 2, lbl_next);
            sb_emit(&new_funcs, SpvOpLabel, 2, lbl_next);
         }

         sb_emit(&new_funcs, SpvOpBranch, 2, lbl_end);
         sb_emit(&new_funcs, SpvOpLabel, 2, lbl_end);
      }

      sb_append(&new_funcs, &m.funcs.w[i], wc);
      i += wc ? wc : 1;
   }

   sb_free(&prologue);
   sb_free(&m.funcs);
   m.funcs = new_funcs;

   mod_fix_single_nonzero_tex_channel(&m);

   bool ok = mod_serialize(&m, out_words, out_nwords);
   mod_free(&m);
   return ok;
}

/* ==========================================================================
 * Pass D: TBDR subpassLoad programmable dualSrcBlend & bitwise logicOp
 * ========================================================================== */

static uint32_t
emit_splat_v4f(struct spv_mod *m, struct spv_buf *b, uint32_t t_v4f, uint32_t s)
{
   uint32_t id = mod_new_id(m);
   sb_emit(b, SpvOpCompositeConstruct, 7, t_v4f, id, s, s, s, s);
   return id;
}

static uint32_t
emit_extract_splat_v4f(struct spv_mod *m, struct spv_buf *b, uint32_t t_f32, uint32_t t_v4f,
                       uint32_t vec, uint32_t comp)
{
   uint32_t s = mod_new_id(m);
   sb_emit(b, SpvOpCompositeExtract, 5, t_f32, s, vec, comp);
   return emit_splat_v4f(m, b, t_v4f, s);
}

static uint32_t
emit_one_minus_v4f(struct spv_mod *m, struct spv_buf *b, uint32_t t_v4f, uint32_t c_v4_1, uint32_t v)
{
   uint32_t id = mod_new_id(m);
   sb_emit(b, SpvOpFSub, 5, t_v4f, id, c_v4_1, v);
   return id;
}

static uint32_t
emit_blend_factor_v4f(struct spv_mod *m, struct spv_buf *b,
                      uint32_t t_f32, uint32_t t_v4f, uint32_t glsl_ext,
                      uint32_t c_v4_0, uint32_t c_v4_1, uint32_t c_v4_const,
                      uint32_t src0, uint32_t src1, uint32_t dst,
                      VkBlendFactor factor)
{
   switch (factor) {
   case VK_BLEND_FACTOR_ZERO:
      return c_v4_0;
   case VK_BLEND_FACTOR_ONE:
      return c_v4_1;
   case VK_BLEND_FACTOR_SRC_COLOR:
      return src0;
   case VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR:
      return emit_one_minus_v4f(m, b, t_v4f, c_v4_1, src0);
   case VK_BLEND_FACTOR_DST_COLOR:
      return dst;
   case VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR:
      return emit_one_minus_v4f(m, b, t_v4f, c_v4_1, dst);
   case VK_BLEND_FACTOR_SRC_ALPHA:
      return emit_extract_splat_v4f(m, b, t_f32, t_v4f, src0, 3);
   case VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA:
      return emit_one_minus_v4f(m, b, t_v4f, c_v4_1,
                                emit_extract_splat_v4f(m, b, t_f32, t_v4f, src0, 3));
   case VK_BLEND_FACTOR_DST_ALPHA:
      return emit_extract_splat_v4f(m, b, t_f32, t_v4f, dst, 3);
   case VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA:
      return emit_one_minus_v4f(m, b, t_v4f, c_v4_1,
                                emit_extract_splat_v4f(m, b, t_f32, t_v4f, dst, 3));
   case VK_BLEND_FACTOR_CONSTANT_COLOR:
      return c_v4_const;
   case VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR:
      return emit_one_minus_v4f(m, b, t_v4f, c_v4_1, c_v4_const);
   case VK_BLEND_FACTOR_CONSTANT_ALPHA:
      return emit_extract_splat_v4f(m, b, t_f32, t_v4f, c_v4_const, 3);
   case VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA:
      return emit_one_minus_v4f(m, b, t_v4f, c_v4_1,
                                emit_extract_splat_v4f(m, b, t_f32, t_v4f, c_v4_const, 3));
   case VK_BLEND_FACTOR_SRC_ALPHA_SATURATE: {
      uint32_t sa = mod_new_id(m);
      sb_emit(b, SpvOpCompositeExtract, 5, t_f32, sa, src0, 3);
      uint32_t da = mod_new_id(m);
      sb_emit(b, SpvOpCompositeExtract, 5, t_f32, da, dst, 3);
      uint32_t c_f1 = mod_find_const_f32(m, t_f32, 1.0f);
      uint32_t omda = mod_new_id(m);
      sb_emit(b, SpvOpFSub, 5, t_f32, omda, c_f1, da);
      uint32_t f = mod_new_id(m);
      sb_emit(b, SpvOpExtInst, 7, t_f32, f, glsl_ext, GLSLstd450FMin, sa, omda);
      uint32_t r = mod_new_id(m);
      sb_emit(b, SpvOpCompositeConstruct, 7, t_v4f, r, f, f, f, c_f1);
      return r;
   }
   case VK_BLEND_FACTOR_SRC1_COLOR:
      return src1;
   case VK_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR:
      return emit_one_minus_v4f(m, b, t_v4f, c_v4_1, src1);
   case VK_BLEND_FACTOR_SRC1_ALPHA:
      return emit_extract_splat_v4f(m, b, t_f32, t_v4f, src1, 3);
   case VK_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA:
      return emit_one_minus_v4f(m, b, t_v4f, c_v4_1,
                                emit_extract_splat_v4f(m, b, t_f32, t_v4f, src1, 3));
   default:
      return c_v4_1;
   }
}

static uint32_t
emit_blend_op_v4f(struct spv_mod *m, struct spv_buf *b, uint32_t t_v4f, uint32_t glsl_ext,
                  uint32_t s_term, uint32_t d_term, uint32_t raw_src, uint32_t raw_dst,
                  VkBlendOp op)
{
   uint32_t res = mod_new_id(m);
   switch (op) {
   case VK_BLEND_OP_SUBTRACT:
      sb_emit(b, SpvOpFSub, 5, t_v4f, res, s_term, d_term);
      break;
   case VK_BLEND_OP_REVERSE_SUBTRACT:
      sb_emit(b, SpvOpFSub, 5, t_v4f, res, d_term, s_term);
      break;
   case VK_BLEND_OP_MIN:
      sb_emit(b, SpvOpExtInst, 7, t_v4f, res, glsl_ext, GLSLstd450FMin, raw_src, raw_dst);
      break;
   case VK_BLEND_OP_MAX:
      sb_emit(b, SpvOpExtInst, 7, t_v4f, res, glsl_ext, GLSLstd450FMax, raw_src, raw_dst);
      break;
   case VK_BLEND_OP_ADD:
   default:
      sb_emit(b, SpvOpFAdd, 5, t_v4f, res, s_term, d_term);
      break;
   }
   return res;
}

bool
maleoon_spv_rewrite_fs_blend(const uint32_t *words, size_t nwords,
                             const struct maleoon_fs_blend_info *info,
                             uint32_t **out_words, size_t *out_nwords)
{
   *out_words = NULL;
   *out_nwords = 0;

   if (!info || (!info->emulate_dual_src && !info->emulate_logic_op))
      return true;

   struct spv_mod m;
   if (!mod_parse(&m, words, nwords))
      return false;

   if (m.exec_model != SpvExecFragment) {
      mod_free(&m);
      return true;
   }

   /* 1. Locate Fragment Output variables at Location 0 (Index 0 and optional Index 1) */
   uint32_t out0_var = 0, out0_ty = 0;
   uint32_t out1_var = 0, out1_ty = 0;
   for (size_t i = 0; i < m.types.len; ) {
      uint32_t wc = m.types.w[i] >> 16;
      uint32_t op = m.types.w[i] & 0xffffu;
      if (op == SpvOpVariable && wc >= 4 && m.types.w[i + 3] == SpvSCOutput) {
         uint32_t pty = m.types.w[i + 1];
         uint32_t vid = m.types.w[i + 2];
         uint32_t loc = 0xffffffffu, idx = 0;
         if (mod_get_var_dec_u32(&m, vid, SpvDecLocation, &loc) && loc == 0) {
            mod_get_var_dec_u32(&m, vid, SpvDecIndex, &idx);
            uint32_t pop = 0, psc = 0, pointee = 0;
            lookup_type_info(&m, pty, &pop, &psc, &pointee);
            if (idx == 0 && !out0_var) {
               out0_var = vid;
               out0_ty = pointee;
            } else if (idx == 1 && !out1_var) {
               out1_var = vid;
               out1_ty = pointee;
            }
         }
      }
      i += wc ? wc : 1;
   }

   if (!out0_var) {
      mod_free(&m);
      return true;
   }

   uint32_t t_f32 = mod_find_type_float(&m, 32, true);
   uint32_t t_i32 = mod_find_type_int(&m, 32, 1, true);
   uint32_t t_u32 = mod_find_type_int(&m, 32, 0, true);
   uint32_t t_v4f = mod_find_type_vec(&m, t_f32, 4);
   uint32_t t_v2i = mod_find_type_vec(&m, t_i32, 2);
   uint32_t t_v4u = mod_find_type_vec(&m, t_u32, 4);
   uint32_t glsl_ext = mod_ensure_glsl450(&m);

   /* Only handle float/vec4 color outputs (integer RT logicOp falls through cleanly) */
   uint32_t o0_op = 0, o0_a = 0, o0_b = 0;
   lookup_type_info(&m, out0_ty, &o0_op, &o0_a, &o0_b);
   bool out0_is_float = (o0_op == SpvOpTypeFloat && o0_a == 32) ||
                        (o0_op == SpvOpTypeVector && o0_a == t_f32);
   if (!out0_is_float) {
      mod_free(&m);
      return true;
   }

   /* 2. Convert out1_var (Index 1) from Output -> Private, and strip Index decorations */
   uint32_t out1_priv_ptr = 0;
   if (out1_var) {
      out1_priv_ptr = mod_find_or_add_ptr(&m, SpvSCPrivate, out1_ty);
      mod_entry_replace_interfaces(&m, &out1_var, 1, NULL, 0);
      struct spv_buf nt = {0};
      for (size_t i = 0; i < m.types.len; ) {
         uint32_t wc = m.types.w[i] >> 16;
         uint32_t op = m.types.w[i] & 0xffffu;
         if (op == SpvOpVariable && wc >= 4 && m.types.w[i + 2] == out1_var) {
            /* Relocate after out1_priv_ptr at end of m.types */
         } else {
            sb_append(&nt, &m.types.w[i], wc);
         }
         i += wc ? wc : 1;
      }
      sb_emit(&nt, SpvOpVariable, 4, out1_priv_ptr, out1_var, SpvSCPrivate);
      sb_free(&m.types);
      m.types = nt;

      /* Strip OpName on out1_var: Mesa's shader cache emits identical OpName
       * "FRAG_RESULT_DATA0" for both Index 0 and Index 1, and BiSheng aliases
       * SPIR-V variables by OpName string! */
      struct spv_buf nd = {0};
      for (size_t i = 0; i < m.debug.len; ) {
         uint32_t wc = m.debug.w[i] >> 16;
         uint32_t op = m.debug.w[i] & 0xffffu;
         if (!(op == SpvOpName && wc >= 2 && m.debug.w[i + 1] == out1_var))
            sb_append(&nd, &m.debug.w[i], wc);
         i += wc ? wc : 1;
      }
      sb_free(&m.debug);
      m.debug = nd;
   }

   {
      struct spv_buf na = {0};
      for (size_t a = 0; a < m.annots.len; ) {
         uint32_t awc = m.annots.w[a] >> 16;
         uint32_t aop = m.annots.w[a] & 0xffffu;
         bool drop = false;
         if (aop == SpvOpDecorate && awc >= 3) {
            if (m.annots.w[a + 2] == SpvDecIndex)
               drop = true;
            if (out1_var && m.annots.w[a + 1] == out1_var)
               drop = true;
         }
         if (!drop)
            sb_append(&na, &m.annots.w[a], awc);
         a += awc ? awc : 1;
      }
      sb_free(&m.annots);
      m.annots = na;
   }

   /* 3. Add TBDR subpassInput variable (InputAttachmentIndex 0, DescriptorSet tbdr_set, Binding 0) */
   mod_ensure_capability(&m, SpvCapInputAttachment);
   uint32_t t_subpass_img = mod_new_id(&m);
   /* OpTypeImage %float SubpassData(6) Depth(0) Arrayed(0) MS(0) Sampled(2) Unknown(0) */
   sb_emit(&m.types, SpvOpTypeImage, 9, t_subpass_img, t_f32, 6, 0, 0, 0, 2, 0);
   uint32_t t_ptr_img = mod_find_or_add_ptr(&m, SpvSCUniformConstant, t_subpass_img);
   uint32_t u_dst_var = mod_new_id(&m);
   sb_emit(&m.types, SpvOpVariable, 4, t_ptr_img, u_dst_var, SpvSCUniformConstant);

   sb_emit(&m.annots, SpvOpDecorate, 4, u_dst_var, SpvDecDescriptorSet, info->tbdr_set);
   sb_emit(&m.annots, SpvOpDecorate, 4, u_dst_var, SpvDecBinding, 0);
   sb_emit(&m.annots, SpvOpDecorate, 4, u_dst_var, SpvDecInputAttachmentIndex, 0);
   if (m.header[1] >= 0x00010400u)
      mod_entry_replace_interfaces(&m, NULL, 0, &u_dst_var, 1);

   uint32_t c_i0 = mod_find_const_u32(&m, t_i32, 0, true);
   uint32_t c_v2i_0 = mod_new_id(&m);
   sb_emit(&m.types, SpvOpConstantComposite, 5, t_v2i, c_v2i_0, c_i0, c_i0);

   uint32_t c_f0 = mod_find_const_f32(&m, t_f32, 0.0f);
   uint32_t c_f1 = mod_find_const_f32(&m, t_f32, 1.0f);
   uint32_t c_v4_0 = mod_new_id(&m);
   sb_emit(&m.types, SpvOpConstantComposite, 7, t_v4f, c_v4_0, c_f0, c_f0, c_f0, c_f0);
   uint32_t c_v4_1 = mod_new_id(&m);
   sb_emit(&m.types, SpvOpConstantComposite, 7, t_v4f, c_v4_1, c_f1, c_f1, c_f1, c_f1);

   uint32_t c_v4_const = c_v4_0;
   if (info->emulate_dual_src) {
      uint32_t cb0 = mod_find_const_f32(&m, t_f32, info->blend_constants[0]);
      uint32_t cb1 = mod_find_const_f32(&m, t_f32, info->blend_constants[1]);
      uint32_t cb2 = mod_find_const_f32(&m, t_f32, info->blend_constants[2]);
      uint32_t cb3 = mod_find_const_f32(&m, t_f32, info->blend_constants[3]);
      c_v4_const = mod_new_id(&m);
      sb_emit(&m.types, SpvOpConstantComposite, 7, t_v4f, c_v4_const, cb0, cb1, cb2, cb3);
   }

   /* 4. Rewrite main(): fix any out1_var AccessChain to Private, and inject blend/logicOp before OpReturn */
   struct spv_buf new_funcs = {0};
   bool in_main = false;
   for (size_t i = 0; i < m.funcs.len; ) {
      uint32_t wc = m.funcs.w[i] >> 16;
      uint32_t op = m.funcs.w[i] & 0xffffu;

      if (op == SpvOpFunction && wc >= 3)
         in_main = (m.funcs.w[i + 2] == m.entry_func_id);
      else if (op == SpvOpFunctionEnd)
         in_main = false;

      if (out1_var && (op == SpvOpAccessChain || op == SpvOpInBoundsAccessChain) &&
          wc >= 4 && m.funcs.w[i + 3] == out1_var) {
         uint32_t pop = 0, psc = 0, pointee = 0;
         lookup_type_info(&m, m.funcs.w[i + 1], &pop, &psc, &pointee);
         uint32_t new_pty = mod_find_or_add_ptr(&m, SpvSCPrivate, pointee);
         sb_push(&new_funcs, m.funcs.w[i]);
         sb_push(&new_funcs, new_pty);
         sb_append(&new_funcs, &m.funcs.w[i + 2], wc - 2);
         i += wc;
         continue;
      }

      if (in_main && op == SpvOpReturn) {
         /* Load dst from TBDR tile via subpassInput */
         uint32_t img_val = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpLoad, 4, t_subpass_img, img_val, u_dst_var);
         uint32_t dst_v4 = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpImageRead, 5, t_v4f, dst_v4, img_val, c_v2i_0);

         /* Load src0 (widen to v4f if out0 is scalar/vec2/vec3) */
         uint32_t raw_s0 = mod_new_id(&m);
         sb_emit(&new_funcs, SpvOpLoad, 4, out0_ty, raw_s0, out0_var);
         uint32_t src0_v4 = raw_s0;
         if (out0_ty != t_v4f) {
            uint32_t nc = (o0_op == SpvOpTypeVector) ? o0_b : 1;
            uint32_t c[4] = { c_f0, c_f0, c_f0, c_f1 };
            for (uint32_t k = 0; k < nc && k < 4; k++) {
               if (nc == 1) { c[k] = raw_s0; }
               else { c[k] = mod_new_id(&m); sb_emit(&new_funcs, SpvOpCompositeExtract, 5, t_f32, c[k], raw_s0, k); }
            }
            src0_v4 = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpCompositeConstruct, 7, t_v4f, src0_v4, c[0], c[1], c[2], c[3]);
         }

         uint32_t final_v4 = src0_v4;

         if (info->emulate_logic_op) {
            uint32_t c_255f = mod_find_const_f32(&m, t_f32, 255.0f);
            uint32_t c_inv255f = mod_find_const_f32(&m, t_f32, 1.0f / 255.0f);
            uint32_t c_v4_255f = mod_new_id(&m);
            sb_emit(&m.types, SpvOpConstantComposite, 7, t_v4f, c_v4_255f, c_255f, c_255f, c_255f, c_255f);
            uint32_t c_v4_inv255f = mod_new_id(&m);
            sb_emit(&m.types, SpvOpConstantComposite, 7, t_v4f, c_v4_inv255f, c_inv255f, c_inv255f, c_inv255f, c_inv255f);
            uint32_t c_u255 = mod_find_const_u32(&m, t_u32, 255u, true);
            uint32_t c_u0 = mod_find_const_u32(&m, t_u32, 0u, true);
            uint32_t c_v4_u255 = mod_new_id(&m);
            sb_emit(&m.types, SpvOpConstantComposite, 7, t_v4u, c_v4_u255, c_u255, c_u255, c_u255, c_u255);
            uint32_t c_v4_u0 = mod_new_id(&m);
            sb_emit(&m.types, SpvOpConstantComposite, 7, t_v4u, c_v4_u0, c_u0, c_u0, c_u0, c_u0);

            /* Quantize src & dst to 8-bit uint [0..255] */
            uint32_t s_cl = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpExtInst, 8, t_v4f, s_cl, glsl_ext, GLSLstd450FClamp, src0_v4, c_v4_0, c_v4_1);
            uint32_t s_sc = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpFMul, 5, t_v4f, s_sc, s_cl, c_v4_255f);
            uint32_t s_rd = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpExtInst, 6, t_v4f, s_rd, glsl_ext, GLSLstd450RoundEven, s_sc);
            uint32_t su = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpConvertFToU, 4, t_v4u, su, s_rd);

            uint32_t d_cl = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpExtInst, 8, t_v4f, d_cl, glsl_ext, GLSLstd450FClamp, dst_v4, c_v4_0, c_v4_1);
            uint32_t d_sc = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpFMul, 5, t_v4f, d_sc, d_cl, c_v4_255f);
            uint32_t d_rd = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpExtInst, 6, t_v4f, d_rd, glsl_ext, GLSLstd450RoundEven, d_sc);
            uint32_t du = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpConvertFToU, 4, t_v4u, du, d_rd);

            uint32_t ns = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpNot, 4, t_v4u, ns, su);
            uint32_t nd = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpNot, 4, t_v4u, nd, du);

            uint32_t ru = su;
            switch (info->logic_op) {
            case VK_LOGIC_OP_CLEAR:         ru = c_v4_u0; break;
            case VK_LOGIC_OP_SET:           ru = c_v4_u255; break;
            case VK_LOGIC_OP_COPY:          ru = su; break;
            case VK_LOGIC_OP_NO_OP:         ru = du; break;
            case VK_LOGIC_OP_COPY_INVERTED: ru = ns; break;
            case VK_LOGIC_OP_INVERT:        ru = nd; break;
            case VK_LOGIC_OP_AND:           ru = mod_new_id(&m); sb_emit(&new_funcs, SpvOpBitwiseAnd, 5, t_v4u, ru, su, du); break;
            case VK_LOGIC_OP_OR:            ru = mod_new_id(&m); sb_emit(&new_funcs, SpvOpBitwiseOr,  5, t_v4u, ru, su, du); break;
            case VK_LOGIC_OP_XOR:           ru = mod_new_id(&m); sb_emit(&new_funcs, SpvOpBitwiseXor, 5, t_v4u, ru, su, du); break;
            case VK_LOGIC_OP_AND_REVERSE:   ru = mod_new_id(&m); sb_emit(&new_funcs, SpvOpBitwiseAnd, 5, t_v4u, ru, su, nd); break;
            case VK_LOGIC_OP_AND_INVERTED:  ru = mod_new_id(&m); sb_emit(&new_funcs, SpvOpBitwiseAnd, 5, t_v4u, ru, ns, du); break;
            case VK_LOGIC_OP_OR_REVERSE:    ru = mod_new_id(&m); sb_emit(&new_funcs, SpvOpBitwiseOr,  5, t_v4u, ru, su, nd); break;
            case VK_LOGIC_OP_OR_INVERTED:   ru = mod_new_id(&m); sb_emit(&new_funcs, SpvOpBitwiseOr,  5, t_v4u, ru, ns, du); break;
            case VK_LOGIC_OP_NAND: {
               uint32_t t = mod_new_id(&m); sb_emit(&new_funcs, SpvOpBitwiseAnd, 5, t_v4u, t, su, du);
               ru = mod_new_id(&m); sb_emit(&new_funcs, SpvOpNot, 4, t_v4u, ru, t);
               break;
            }
            case VK_LOGIC_OP_NOR: {
               uint32_t t = mod_new_id(&m); sb_emit(&new_funcs, SpvOpBitwiseOr, 5, t_v4u, t, su, du);
               ru = mod_new_id(&m); sb_emit(&new_funcs, SpvOpNot, 4, t_v4u, ru, t);
               break;
            }
            case VK_LOGIC_OP_EQUIVALENT: {
               uint32_t t = mod_new_id(&m); sb_emit(&new_funcs, SpvOpBitwiseXor, 5, t_v4u, t, su, du);
               ru = mod_new_id(&m); sb_emit(&new_funcs, SpvOpNot, 4, t_v4u, ru, t);
               break;
            }
            default: break;
            }

            uint32_t masked = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpBitwiseAnd, 5, t_v4u, masked, ru, c_v4_u255);
            uint32_t rf = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpConvertUToF, 4, t_v4f, rf, masked);
            final_v4 = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpFMul, 5, t_v4f, final_v4, rf, c_v4_inv255f);
         } else if (info->emulate_dual_src && info->att0.blendEnable) {
            uint32_t src1_v4 = c_v4_0;
            if (out1_var) {
               uint32_t raw_s1 = mod_new_id(&m);
               sb_emit(&new_funcs, SpvOpLoad, 4, out1_ty, raw_s1, out1_var);
               src1_v4 = raw_s1;
               if (out1_ty != t_v4f) {
                  uint32_t o1_op = 0, o1_a = 0, o1_b = 0;
                  lookup_type_info(&m, out1_ty, &o1_op, &o1_a, &o1_b);
                  uint32_t nc = (o1_op == SpvOpTypeVector) ? o1_b : 1;
                  uint32_t c[4] = { c_f0, c_f0, c_f0, c_f1 };
                  for (uint32_t k = 0; k < nc && k < 4; k++) {
                     if (nc == 1) { c[k] = raw_s1; }
                     else { c[k] = mod_new_id(&m); sb_emit(&new_funcs, SpvOpCompositeExtract, 5, t_f32, c[k], raw_s1, k); }
                  }
                  src1_v4 = mod_new_id(&m);
                  sb_emit(&new_funcs, SpvOpCompositeConstruct, 7, t_v4f, src1_v4, c[0], c[1], c[2], c[3]);
               }
            }

            /* RGB channel blend */
            uint32_t sf_rgb = emit_blend_factor_v4f(&m, &new_funcs, t_f32, t_v4f, glsl_ext,
                                                    c_v4_0, c_v4_1, c_v4_const, src0_v4, src1_v4, dst_v4,
                                                    info->att0.srcColorBlendFactor);
            uint32_t df_rgb = emit_blend_factor_v4f(&m, &new_funcs, t_f32, t_v4f, glsl_ext,
                                                    c_v4_0, c_v4_1, c_v4_const, src0_v4, src1_v4, dst_v4,
                                                    info->att0.dstColorBlendFactor);
            uint32_t st_rgb = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpFMul, 5, t_v4f, st_rgb, src0_v4, sf_rgb);
            uint32_t dt_rgb = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpFMul, 5, t_v4f, dt_rgb, dst_v4, df_rgb);
            uint32_t res_rgb = emit_blend_op_v4f(&m, &new_funcs, t_v4f, glsl_ext,
                                                 st_rgb, dt_rgb, src0_v4, dst_v4,
                                                 info->att0.colorBlendOp);

            /* Alpha channel blend */
            uint32_t sf_a = emit_blend_factor_v4f(&m, &new_funcs, t_f32, t_v4f, glsl_ext,
                                                  c_v4_0, c_v4_1, c_v4_const, src0_v4, src1_v4, dst_v4,
                                                  info->att0.srcAlphaBlendFactor);
            uint32_t df_a = emit_blend_factor_v4f(&m, &new_funcs, t_f32, t_v4f, glsl_ext,
                                                  c_v4_0, c_v4_1, c_v4_const, src0_v4, src1_v4, dst_v4,
                                                  info->att0.dstAlphaBlendFactor);
            uint32_t st_a = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpFMul, 5, t_v4f, st_a, src0_v4, sf_a);
            uint32_t dt_a = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpFMul, 5, t_v4f, dt_a, dst_v4, df_a);
            uint32_t res_a = emit_blend_op_v4f(&m, &new_funcs, t_v4f, glsl_ext,
                                               st_a, dt_a, src0_v4, dst_v4,
                                               info->att0.alphaBlendOp);

            /* Combine RGB from res_rgb + A from res_a */
            final_v4 = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpVectorShuffle, 9, t_v4f, final_v4, res_rgb, res_a, 0, 1, 2, 7);
         }

         /* Respect colorWriteMask */
         VkColorComponentFlags mask = info->att0.colorWriteMask;
         if ((mask & 0xf) != 0xf) {
            uint32_t s0 = (mask & VK_COLOR_COMPONENT_R_BIT) ? 0 : 4;
            uint32_t s1 = (mask & VK_COLOR_COMPONENT_G_BIT) ? 1 : 5;
            uint32_t s2 = (mask & VK_COLOR_COMPONENT_B_BIT) ? 2 : 6;
            uint32_t s3 = (mask & VK_COLOR_COMPONENT_A_BIT) ? 3 : 7;
            uint32_t sh = mod_new_id(&m);
            sb_emit(&new_funcs, SpvOpVectorShuffle, 9, t_v4f, sh, final_v4, dst_v4, s0, s1, s2, s3);
            final_v4 = sh;
         }

         /* Store back into out0_var */
         uint32_t store_val = final_v4;
         if (out0_ty != t_v4f) {
            uint32_t nc = (o0_op == SpvOpTypeVector) ? o0_b : 1;
            if (nc == 1) {
               store_val = mod_new_id(&m);
               sb_emit(&new_funcs, SpvOpCompositeExtract, 5, t_f32, store_val, final_v4, 0);
            } else {
               uint32_t cs[4];
               for (uint32_t k = 0; k < nc; k++) {
                  cs[k] = mod_new_id(&m);
                  sb_emit(&new_funcs, SpvOpCompositeExtract, 5, t_f32, cs[k], final_v4, k);
               }
               store_val = mod_new_id(&m);
               sb_push(&new_funcs, ((uint32_t)(3 + nc) << 16) | SpvOpCompositeConstruct);
               sb_push(&new_funcs, out0_ty);
               sb_push(&new_funcs, store_val);
               for (uint32_t k = 0; k < nc; k++) sb_push(&new_funcs, cs[k]);
            }
         }
         sb_emit(&new_funcs, SpvOpStore, 3, out0_var, store_val);
      }

      sb_append(&new_funcs, &m.funcs.w[i], wc);
      i += wc ? wc : 1;
   }

   sb_free(&m.funcs);
   m.funcs = new_funcs;

   mod_fix_single_nonzero_tex_channel(&m);

   bool ok = mod_serialize(&m, out_words, out_nwords);
   mod_free(&m);
   return ok;
}

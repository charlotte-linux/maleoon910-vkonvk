/*
 * Copyright © 2026 charlotte-linux / maleoon910-vkonvk contributors
 * SPDX-License-Identifier: MIT
 */

#include "maleoon_private.h"
#include "maleoon_spirv.h"
#include "maleoon_entrypoints.h"

/* ---------------- Dynamic Rendering <-> VkRenderPass translation ---------------- */
static uint32_t
rp_key_hash(const void *key)
{
   return _mesa_hash_data(key, sizeof(struct maleoon_rp_key));
}

static bool
rp_key_equal(const void *a, const void *b)
{
   return memcmp(a, b, sizeof(struct maleoon_rp_key)) == 0;
}

static uint32_t
fb_key_hash(const void *key)
{
   return _mesa_hash_data(key, sizeof(struct maleoon_fb_key));
}

static bool
fb_key_equal(const void *a, const void *b)
{
   return memcmp(a, b, sizeof(struct maleoon_fb_key)) == 0;
}

void
maleoon_init_rp_fb_caches(struct maleoon_device *dev)
{
   dev->rp_map = _mesa_hash_table_create(NULL, rp_key_hash, rp_key_equal);
   dev->fb_map = _mesa_hash_table_create(NULL, fb_key_hash, fb_key_equal);
}

void
maleoon_evict_fbs_for_view(struct maleoon_device *dev, VkImageView imageView)
{
   if (!dev->fb_map || !imageView)
      return;
   VkFramebuffer stack_dead[32];
   VkFramebuffer *dead = stack_dead;
   uint32_t n_dead = 0, cap_dead = 32;

   simple_mtx_lock(&dev->rp_mutex);
   hash_table_foreach(dev->fb_map, he) {
      struct maleoon_fb_entry *e = he->data;
      bool hit = false;
      for (uint32_t j = 0; j < e->key.n_att; j++) {
         if (e->views[j] == imageView) {
            hit = true;
            break;
         }
      }
      if (hit) {
         _mesa_hash_table_remove(dev->fb_map, he);
         if (e->fb) {
            if (n_dead == cap_dead) {
               uint32_t nc = cap_dead * 2;
               VkFramebuffer *na = (dead == stack_dead)
                                      ? malloc(nc * sizeof(*na))
                                      : realloc(dead, nc * sizeof(*na));
               if (na) {
                  if (dead == stack_dead)
                     memcpy(na, stack_dead, n_dead * sizeof(*na));
                  dead = na;
                  cap_dead = nc;
               }
            }
            if (n_dead < cap_dead)
               dead[n_dead++] = e->fb;
         }
         free(e);
      }
   }
   simple_mtx_unlock(&dev->rp_mutex);

   for (uint32_t i = 0; i < n_dead; i++)
      dev->dispatch_table.DestroyFramebuffer(dev->dispatch_handle, dead[i], NULL);
   if (dead != stack_dead)
      free(dead);
}

void
maleoon_destroy_rp_fb_caches(struct maleoon_device *dev)
{
   VkDevice vdev = dev->dispatch_handle;
   if (dev->fb_map) {
      hash_table_foreach(dev->fb_map, he) {
         struct maleoon_fb_entry *e = he->data;
         if (e->fb)
            dev->dispatch_table.DestroyFramebuffer(vdev, e->fb, NULL);
         free(e);
      }
      _mesa_hash_table_destroy(dev->fb_map, NULL);
      dev->fb_map = NULL;
   }
   if (dev->rp_map) {
      hash_table_foreach(dev->rp_map, he) {
         struct maleoon_rp_entry *e = he->data;
         if (e->rp)
            dev->dispatch_table.DestroyRenderPass(vdev, e->rp, NULL);
         free(e);
      }
      _mesa_hash_table_destroy(dev->rp_map, NULL);
      dev->rp_map = NULL;
   }
}

VkRenderPass
maleoon_get_or_create_rp(struct maleoon_device *dev, const struct maleoon_rp_key *k)
{
   uint32_t hash = rp_key_hash(k);
   simple_mtx_lock(&dev->rp_mutex);
   struct hash_entry *he = _mesa_hash_table_search_pre_hashed(dev->rp_map, hash, k);
   if (he) {
      VkRenderPass rp = ((struct maleoon_rp_entry *)he->data)->rp;
      simple_mtx_unlock(&dev->rp_mutex);
      return rp;
   }
   simple_mtx_unlock(&dev->rp_mutex);

   VkAttachmentDescription atts[17];
   VkAttachmentReference crefs[8];
   VkAttachmentReference irefs[8];
   VkAttachmentReference rrefs[8];
   VkAttachmentReference dsref = {0};
   uint32_t n_att = 0;
   bool any_resolve = false;

   for (uint32_t i = 0; i < k->n_color && i < 8; i++) {
      rrefs[i].attachment = VK_ATTACHMENT_UNUSED;
      rrefs[i].layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
      if (k->c_fmt[i] == VK_FORMAT_UNDEFINED) {
         crefs[i].attachment = VK_ATTACHMENT_UNUSED;
         crefs[i].layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
         irefs[i].attachment = VK_ATTACHMENT_UNUSED;
         irefs[i].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
      } else {
         VkImageLayout lay = k->c_lay[i] ? k->c_lay[i] : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
         atts[n_att] = (VkAttachmentDescription){
            .format = k->c_fmt[i],
            .samples = k->c_samp[i] ? k->c_samp[i] : VK_SAMPLE_COUNT_1_BIT,
            .loadOp = maleoon_sanitize_load_op(k->c_load[i]),
            .storeOp = maleoon_sanitize_store_op(k->c_store[i]),
            .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
            .initialLayout = lay,
            .finalLayout = lay,
         };
         /* Preserve COLOR_ATTACHMENT_OPTIMAL so Maleoon 910's CrcHandler
          * (Transaction Elimination) stays active; only fall back to GENERAL
          * when feedback-loop/local-read explicitly requests GENERAL. */
         crefs[i].attachment = n_att;
         crefs[i].layout = lay;
         irefs[i].attachment = n_att;
         irefs[i].layout = (lay == VK_IMAGE_LAYOUT_GENERAL)
                              ? VK_IMAGE_LAYOUT_GENERAL
                              : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
         n_att++;

         if (k->c_has_resolve[i]) {
            any_resolve = true;
            atts[n_att] = (VkAttachmentDescription){
               .format = k->c_fmt[i],
               .samples = VK_SAMPLE_COUNT_1_BIT,
               .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
               .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
               .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
               .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
               .initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
               .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            };
            rrefs[i].attachment = n_att;
            rrefs[i].layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            n_att++;
         }
      }
   }

   bool has_ds = (k->ds_fmt != VK_FORMAT_UNDEFINED);
   if (has_ds) {
      VkImageLayout dlay = k->ds_lay ? k->ds_lay : VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
      atts[n_att] = (VkAttachmentDescription){
         .format = k->ds_fmt,
         .samples = k->ds_samp ? k->ds_samp : VK_SAMPLE_COUNT_1_BIT,
         .loadOp = maleoon_sanitize_load_op(k->d_load),
         .storeOp = maleoon_sanitize_store_op(k->d_store),
         .stencilLoadOp = maleoon_sanitize_load_op(k->s_load),
         .stencilStoreOp = maleoon_sanitize_store_op(k->s_store),
         .initialLayout = dlay,
         .finalLayout = dlay,
      };
      dsref.attachment = n_att;
      dsref.layout = dlay;
      n_att++;
   }

   VkSubpassDescription sp = {
      .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
      .inputAttachmentCount = k->n_color,
      .pInputAttachments = k->n_color ? irefs : NULL,
      .colorAttachmentCount = k->n_color,
      .pColorAttachments = k->n_color ? crefs : NULL,
      .pResolveAttachments = any_resolve ? rrefs : NULL,
      .pDepthStencilAttachment = has_ds ? &dsref : NULL,
   };
   VkSubpassDependency self_dep = {
      .srcSubpass = 0,
      .dstSubpass = 0,
      .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                      (has_ds ? (VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                                 VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT) : 0),
      .dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
                      (has_ds ? (VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                                 VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT) : 0),
      .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                       (has_ds ? VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT : 0),
      .dstAccessMask = VK_ACCESS_INPUT_ATTACHMENT_READ_BIT |
                       VK_ACCESS_SHADER_READ_BIT |
                       (has_ds ? VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT : 0),
      .dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT,
   };
   bool want_self_dep = (k->n_color > 0) || has_ds;
   VkRenderPassCreateInfo rpci = {
      .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
      .attachmentCount = n_att,
      .pAttachments = n_att ? atts : NULL,
      .subpassCount = 1,
      .pSubpasses = &sp,
      .dependencyCount = want_self_dep ? 1 : 0,
      .pDependencies = want_self_dep ? &self_dep : NULL,
   };

   VkRenderPass rp = VK_NULL_HANDLE;
   VkResult r = dev->dispatch_table.CreateRenderPass(dev->dispatch_handle, &rpci, NULL, &rp);
   if (r != VK_SUCCESS) {
      MLOG("CreateRenderPass failed: %d (n_att=%u)", r, n_att);
      return VK_NULL_HANDLE;
   }

   struct maleoon_rp_entry *ent = calloc(1, sizeof(*ent));
   if (!ent)
      return rp;
   ent->key = *k;
   ent->rp = rp;

   simple_mtx_lock(&dev->rp_mutex);
   he = _mesa_hash_table_search_pre_hashed(dev->rp_map, hash, k);
   if (he) {
      VkRenderPass existing = ((struct maleoon_rp_entry *)he->data)->rp;
      simple_mtx_unlock(&dev->rp_mutex);
      dev->dispatch_table.DestroyRenderPass(dev->dispatch_handle, rp, NULL);
      free(ent);
      return existing;
   }
   _mesa_hash_table_insert_pre_hashed(dev->rp_map, hash, &ent->key, ent);
   simple_mtx_unlock(&dev->rp_mutex);
   return rp;
}

VkFramebuffer
maleoon_get_or_create_fb(struct maleoon_device *dev,
                         const struct maleoon_fb_key *fk,
                         const VkImageView *views)
{
   uint32_t hash = fb_key_hash(fk);
   simple_mtx_lock(&dev->rp_mutex);
   struct hash_entry *he = _mesa_hash_table_search_pre_hashed(dev->fb_map, hash, fk);
   if (he) {
      VkFramebuffer fb = ((struct maleoon_fb_entry *)he->data)->fb;
      simple_mtx_unlock(&dev->rp_mutex);
      return fb;
   }
   simple_mtx_unlock(&dev->rp_mutex);

   VkFramebufferCreateInfo fbci = {
      .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
      .renderPass = fk->rp,
      .attachmentCount = fk->n_att,
      .pAttachments = fk->n_att ? views : NULL,
      .width = fk->width ? fk->width : 1,
      .height = fk->height ? fk->height : 1,
      .layers = fk->layers ? fk->layers : 1,
   };

   VkFramebuffer fb = VK_NULL_HANDLE;
   VkResult r = dev->dispatch_table.CreateFramebuffer(dev->dispatch_handle, &fbci, NULL, &fb);
   if (r != VK_SUCCESS) {
      MLOG("CreateFramebuffer failed: %d (%ux%u n_att=%u)", r, fk->width, fk->height, fk->n_att);
      return VK_NULL_HANDLE;
   }

   struct maleoon_fb_entry *ent = calloc(1, sizeof(*ent));
   if (!ent)
      return fb;
   ent->key = *fk;
   if (fk->n_att)
      memcpy(ent->views, views, fk->n_att * sizeof(VkImageView));
   ent->fb = fb;

   simple_mtx_lock(&dev->rp_mutex);
   he = _mesa_hash_table_search_pre_hashed(dev->fb_map, hash, fk);
   if (he) {
      VkFramebuffer existing = ((struct maleoon_fb_entry *)he->data)->fb;
      simple_mtx_unlock(&dev->rp_mutex);
      dev->dispatch_table.DestroyFramebuffer(dev->dispatch_handle, fb, NULL);
      free(ent);
      return existing;
   }
   _mesa_hash_table_insert_pre_hashed(dev->fb_map, hash, &ent->key, ent);
   simple_mtx_unlock(&dev->rp_mutex);
   return fb;
}

bool
maleoon_lookup_view(struct maleoon_device *dev, VkImageView view,
                    struct maleoon_view_meta *out)
{
   if (!view || !dev->view_map)
      return false;
   simple_mtx_lock(&dev->state_mutex);
   struct maleoon_view_meta *vm =
      _mesa_hash_table_u64_search(dev->view_map, (uint64_t)(uintptr_t)view);
   if (vm) {
      *out = *vm;
      simple_mtx_unlock(&dev->state_mutex);
      return true;
   }
   simple_mtx_unlock(&dev->state_mutex);
   return false;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBeginRendering(VkCommandBuffer commandBuffer,
                          const VkRenderingInfo *pRenderingInfo)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   struct maleoon_device *dev = cb->device;
   if (!pRenderingInfo)
      return;

   struct maleoon_rp_key k;
   memset(&k, 0, sizeof(k));
   struct maleoon_fb_key fk;
   memset(&fk, 0, sizeof(fk));
   VkImageView views[17] = {0};
   VkClearValue clears[17] = {0};
   uint32_t n_att = 0;
   uint32_t fb_w = (uint32_t)(pRenderingInfo->renderArea.offset.x +
                              (int32_t)pRenderingInfo->renderArea.extent.width);
   uint32_t fb_h = (uint32_t)(pRenderingInfo->renderArea.offset.y +
                              (int32_t)pRenderingInfo->renderArea.extent.height);

   k.n_color = pRenderingInfo->colorAttachmentCount > 8 ? 8 : pRenderingInfo->colorAttachmentCount;
   const VkRenderingAttachmentInfo *da = pRenderingInfo->pDepthAttachment;
   const VkRenderingAttachmentInfo *sa = pRenderingInfo->pStencilAttachment;

   /* Batch all view metadata lookups under a single lock acquisition */
   simple_mtx_lock(&dev->state_mutex);
   for (uint32_t i = 0; i < k.n_color; i++) {
      const VkRenderingAttachmentInfo *a = &pRenderingInfo->pColorAttachments[i];
      if (!a->imageView) {
         k.c_fmt[i] = VK_FORMAT_UNDEFINED;
         continue;
      }
      struct maleoon_view_meta *vm =
         dev->view_map ? _mesa_hash_table_u64_search(dev->view_map, (uint64_t)(uintptr_t)a->imageView)
                       : NULL;
      VkFormat fmt = VK_FORMAT_R8G8B8A8_UNORM;
      VkSampleCountFlagBits samp = VK_SAMPLE_COUNT_1_BIT;
      uint32_t vw = fb_w, vh = fb_h;
      uint64_t vid = (uint64_t)(uintptr_t)a->imageView;
      if (vm) {
         vm->used_in_fb = true;
         fmt = vm->format;
         samp = vm->samples;
         vw = vm->width;
         vh = vm->height;
         vid = vm->view_id;
      }
      k.c_fmt[i] = fmt;
      k.c_samp[i] = samp;
      k.c_load[i] = a->loadOp;
      k.c_store[i] = a->storeOp;
      k.c_lay[i] = maleoon_sanitize_image_layout(a->imageLayout);
      views[n_att] = a->imageView;
      fk.view_ids[n_att] = vid;
      clears[n_att] = a->clearValue;
      if (vw > fb_w) fb_w = vw;
      if (vh > fb_h) fb_h = vh;
      n_att++;

      if (a->resolveMode != VK_RESOLVE_MODE_NONE && a->resolveImageView != VK_NULL_HANDLE) {
         struct maleoon_view_meta *rvm =
            dev->view_map ? _mesa_hash_table_u64_search(dev->view_map, (uint64_t)(uintptr_t)a->resolveImageView)
                          : NULL;
         uint64_t rvid = (uint64_t)(uintptr_t)a->resolveImageView;
         if (rvm) {
            rvm->used_in_fb = true;
            rvid = rvm->view_id;
         }
         k.c_has_resolve[i] = 1;
         views[n_att] = a->resolveImageView;
         fk.view_ids[n_att] = rvid;
         n_att++;
      }
   }

   if ((da && da->imageView) || (sa && sa->imageView)) {
      VkImageView dv = (da && da->imageView) ? da->imageView : sa->imageView;
      struct maleoon_view_meta *vm =
         dev->view_map ? _mesa_hash_table_u64_search(dev->view_map, (uint64_t)(uintptr_t)dv)
                       : NULL;
      VkFormat fmt = VK_FORMAT_D24_UNORM_S8_UINT;
      VkSampleCountFlagBits samp = VK_SAMPLE_COUNT_1_BIT;
      uint32_t vw = fb_w, vh = fb_h;
      uint64_t vid = (uint64_t)(uintptr_t)dv;
      if (vm) {
         vm->used_in_fb = true;
         fmt = vm->format;
         samp = vm->samples;
         vw = vm->width;
         vh = vm->height;
         vid = vm->view_id;
      }
      k.ds_fmt = fmt;
      k.ds_samp = samp;
      k.d_load = (da && da->imageView) ? da->loadOp : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
      k.d_store = (da && da->imageView) ? da->storeOp : VK_ATTACHMENT_STORE_OP_DONT_CARE;
      k.s_load = (sa && sa->imageView) ? sa->loadOp : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
      k.s_store = (sa && sa->imageView) ? sa->storeOp : VK_ATTACHMENT_STORE_OP_DONT_CARE;
      k.ds_lay = maleoon_sanitize_image_layout((da && da->imageView) ? da->imageLayout : sa->imageLayout);
      views[n_att] = dv;
      fk.view_ids[n_att] = vid;
      clears[n_att].depthStencil.depth = (da && da->imageView) ? da->clearValue.depthStencil.depth : 1.0f;
      clears[n_att].depthStencil.stencil = (sa && sa->imageView) ? sa->clearValue.depthStencil.stencil : 0;
      if (vw > fb_w) fb_w = vw;
      if (vh > fb_h) fb_h = vh;
      n_att++;
   }
   simple_mtx_unlock(&dev->state_mutex);

   VkRenderPass rp = maleoon_get_or_create_rp(dev, &k);
   if (!rp)
      return;
   fk.rp = rp;
   fk.n_att = n_att;
   fk.width = fb_w;
   fk.height = fb_h;
   fk.layers = pRenderingInfo->layerCount ? pRenderingInfo->layerCount : 1;
   VkFramebuffer fb = maleoon_get_or_create_fb(dev, &fk, views);
   if (!fb)
      return;

   VkRenderPassBeginInfo rpbi = {
      .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
      .renderPass = rp,
      .framebuffer = fb,
      .renderArea = pRenderingInfo->renderArea,
      .clearValueCount = n_att,
      .pClearValues = n_att ? clears : NULL,
   };
   cb->in_render_pass = true;
   cb->active_n_color = k.n_color;
   for (uint32_t i = 0; i < k.n_color && i < MALEOON_MAX_COLOR_ATT; i++)
      cb->active_color_views[i] = pRenderingInfo->pColorAttachments[i].imageView;
   dev->dispatch_table.CmdBeginRenderPass(cb->dispatch_handle, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdEndRendering(VkCommandBuffer commandBuffer)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->device->dispatch_table.CmdEndRenderPass(cb->dispatch_handle);
   cb->in_render_pass = false;
   cb->active_n_color = 0;
   maleoon_flush_xfb_counter_updates(cb);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBeginRenderPass(VkCommandBuffer commandBuffer,
                           const VkRenderPassBeginInfo *pRenderPassBegin,
                           VkSubpassContents contents)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->in_render_pass = true;
   cb->device->dispatch_table.CmdBeginRenderPass(cb->dispatch_handle, pRenderPassBegin, contents);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdEndRenderPass(VkCommandBuffer commandBuffer)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->device->dispatch_table.CmdEndRenderPass(cb->dispatch_handle);
   cb->in_render_pass = false;
   maleoon_flush_xfb_counter_updates(cb);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBeginRenderPass2(VkCommandBuffer commandBuffer,
                            const VkRenderPassBeginInfo *pRenderPassBegin,
                            const VkSubpassBeginInfo *pSubpassBeginInfo)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->in_render_pass = true;
   cb->device->dispatch_table.CmdBeginRenderPass2(cb->dispatch_handle, pRenderPassBegin, pSubpassBeginInfo);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdEndRenderPass2(VkCommandBuffer commandBuffer,
                          const VkSubpassEndInfo *pSubpassEndInfo)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->device->dispatch_table.CmdEndRenderPass2(cb->dispatch_handle, pSubpassEndInfo);
   cb->in_render_pass = false;
   maleoon_flush_xfb_counter_updates(cb);
}

/* ---------------- Pipeline Layout (reserve PC [240..255] for VS-BDA aux_bda) ---------------- */
VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreatePipelineLayout(VkDevice _device,
                             const VkPipelineLayoutCreateInfo *pCreateInfo,
                             const VkAllocationCallbacks *pAllocator,
                             VkPipelineLayout *pPipelineLayout)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   VkPipelineLayoutCreateInfo ci = *pCreateInfo;

   bool overlap_aux = false;
   uint32_t pc_max = 0;
   for (uint32_t i = 0; i < ci.pushConstantRangeCount; i++) {
      uint32_t end = ci.pPushConstantRanges[i].offset + ci.pPushConstantRanges[i].size;
      if (end > pc_max) pc_max = end;
      if ((ci.pPushConstantRanges[i].stageFlags & VK_SHADER_STAGE_ALL_GRAPHICS) &&
          end > MALEOON_AUX_PC_OFFSET)
         overlap_aux = true;
   }

   VkPushConstantRange ranges[16];
   if (!overlap_aux && ci.pushConstantRangeCount < 15) {
      if (ci.pushConstantRangeCount)
         memcpy(ranges, ci.pPushConstantRanges,
                ci.pushConstantRangeCount * sizeof(VkPushConstantRange));
      ranges[ci.pushConstantRangeCount] = (VkPushConstantRange){
         .stageFlags = VK_SHADER_STAGE_ALL_GRAPHICS,
         .offset = MALEOON_AUX_PC_OFFSET,
         .size = MALEOON_AUX_PC_SIZE,
      };
      ci.pushConstantRangeCount++;
      ci.pPushConstantRanges = ranges;
   }

   VkResult r = dev->dispatch_table.CreatePipelineLayout(
      dev->dispatch_handle, &ci, NULL, pPipelineLayout);
   if (r == VK_SUCCESS && pPipelineLayout && *pPipelineLayout) {
      struct maleoon_layout_meta *lm = calloc(1, sizeof(*lm));
      if (lm) {
         lm->set_count = pCreateInfo->setLayoutCount < 6 ? pCreateInfo->setLayoutCount : 6;
         for (uint32_t i = 0; i < lm->set_count; i++)
            lm->sets[i] = pCreateInfo->pSetLayouts[i];
         lm->pc_max = pc_max;
         simple_mtx_lock(&dev->pipe_mutex);
         _mesa_hash_table_u64_insert(dev->layout_map, (uint64_t)(uintptr_t)*pPipelineLayout, lm);
         simple_mtx_unlock(&dev->pipe_mutex);
      }
   }
   return r;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyPipelineLayout(VkDevice _device, VkPipelineLayout pipelineLayout,
                              const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (!pipelineLayout)
      return;

   simple_mtx_lock(&dev->pipe_mutex);
   struct maleoon_layout_meta *lm =
      _mesa_hash_table_u64_search(dev->layout_map, (uint64_t)(uintptr_t)pipelineLayout);
   if (lm) {
      _mesa_hash_table_u64_remove(dev->layout_map, (uint64_t)(uintptr_t)pipelineLayout);
      free(lm);
   }
   /* Defer vendor DestroyPipelineLayout until DestroyDevice to avoid any
    * dangling raw pointers inside live vendor pipelines or command buffers. */
   bool dup = false;
   for (uint32_t i = 0; i < dev->n_deferred_pl_layouts; i++) {
      if (dev->deferred_pl_layouts[i] == pipelineLayout) {
         dup = true;
         break;
      }
   }
   if (!dup) {
      if (dev->n_deferred_pl_layouts == dev->cap_deferred_pl_layouts) {
         uint32_t nc = dev->cap_deferred_pl_layouts ? dev->cap_deferred_pl_layouts * 2 : 64;
         VkPipelineLayout *na = realloc(dev->deferred_pl_layouts, nc * sizeof(*na));
         if (na) {
            dev->deferred_pl_layouts = na;
            dev->cap_deferred_pl_layouts = nc;
         }
      }
      if (dev->n_deferred_pl_layouts < dev->cap_deferred_pl_layouts)
         dev->deferred_pl_layouts[dev->n_deferred_pl_layouts++] = pipelineLayout;
   }
   simple_mtx_unlock(&dev->pipe_mutex);
}

/* ---------------- Shader Module & Pipelines (SPIR-V sanitize + VS-BDA divisor/XFB + maintenance5) ---------------- */
static VkResult
create_vendor_shader_module_raw(struct maleoon_device *dev, const uint32_t *words,
                                size_t nwords, VkShaderModule *out_mod)
{
   VkShaderModuleCreateInfo ci = {
      .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = nwords * sizeof(uint32_t),
      .pCode = words,
   };
   return dev->dispatch_table.CreateShaderModule(dev->dispatch_handle, &ci, NULL, out_mod);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateShaderModule(VkDevice _device,
                           const VkShaderModuleCreateInfo *pCreateInfo,
                           const VkAllocationCallbacks *pAllocator,
                           VkShaderModule *pShaderModule)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (!pCreateInfo || !pCreateInfo->pCode || pCreateInfo->codeSize < 20)
      return dev->dispatch_table.CreateShaderModule(dev->dispatch_handle, pCreateInfo, NULL, pShaderModule);

   size_t nw = pCreateInfo->codeSize / 4;
   bool has_xfb = maleoon_spv_has_xfb(pCreateInfo->pCode, nw);
   bool has_idx1 = false;
   maleoon_spv_has_index0_or_dual_src(pCreateInfo->pCode, nw, &has_idx1);

   uint32_t *sanitized = NULL;
   size_t san_nw = 0;
   const uint32_t *vendor_words = pCreateInfo->pCode;
   size_t vendor_nw = nw;

   if (maleoon_spv_base_sanitize(pCreateInfo->pCode, nw, true, &sanitized, &san_nw) &&
       sanitized && san_nw >= 5) {
      vendor_words = sanitized;
      vendor_nw = san_nw;
   }

   /* If the shader has TransformFeedback, eagerly create the default vendor module
    * with Pass C applied so libhvgr.so accepts it immediately. */
   uint32_t *xfb_rewritten = NULL;
   size_t xfb_nw = 0;
   if (has_xfb) {
      struct maleoon_vs_rewrite_info xinfo = { .enable_xfb = true };
      if (maleoon_spv_rewrite_vs(vendor_words, vendor_nw, &xinfo, &xfb_rewritten, &xfb_nw) &&
          xfb_rewritten && xfb_nw >= 5) {
         vendor_words = xfb_rewritten;
         vendor_nw = xfb_nw;
      }
   }

   VkResult r = create_vendor_shader_module_raw(dev, vendor_words, vendor_nw, pShaderModule);

   /* Save original SPIR-V (post-base-sanitize, pre-XFB/div/blend) so CreateGraphicsPipelines
    * can re-specialize VS for vertex_attribute_divisor/XFB or FS for dualSrcBlend/logicOp. */
   if (r == VK_SUCCESS && pShaderModule && *pShaderModule) {
      struct maleoon_shader_meta *sm = calloc(1, sizeof(*sm));
      if (sm) {
         sm->words = malloc(nw * sizeof(uint32_t));
         if (sm->words) {
            memcpy(sm->words, pCreateInfo->pCode, nw * sizeof(uint32_t));
            sm->nwords = nw;
            sm->has_xfb = has_xfb;
            sm->has_index1 = has_idx1;
            simple_mtx_lock(&dev->state_mutex);
            _mesa_hash_table_u64_insert(dev->shader_map, (uint64_t)(uintptr_t)*pShaderModule, sm);
            simple_mtx_unlock(&dev->state_mutex);
         } else {
            free(sm);
         }
      }
   }

   free(xfb_rewritten);
   free(sanitized);
   return r;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyShaderModule(VkDevice _device, VkShaderModule shaderModule,
                            const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (shaderModule) {
      simple_mtx_lock(&dev->state_mutex);
      struct maleoon_shader_meta *sm =
         _mesa_hash_table_u64_search(dev->shader_map, (uint64_t)(uintptr_t)shaderModule);
      if (sm) {
         _mesa_hash_table_u64_remove(dev->shader_map, (uint64_t)(uintptr_t)shaderModule);
         free(sm->words);
         free(sm);
      }
      simple_mtx_unlock(&dev->state_mutex);
   }
   dev->dispatch_table.DestroyShaderModule(dev->dispatch_handle, shaderModule, NULL);
}

static VkShaderModule
materialize_inline_shader(VkDevice _device, VkPipelineShaderStageCreateInfo *st)
{
   if (st->module != VK_NULL_HANDLE)
      return VK_NULL_HANDLE;

   const VkShaderModuleCreateInfo *smci =
      vk_find_struct_const(st->pNext, SHADER_MODULE_CREATE_INFO);
   if (!smci)
      return VK_NULL_HANDLE;

   VkShaderModuleCreateInfo clean = *smci;
   clean.pNext = NULL;
   VkShaderModule mod = VK_NULL_HANDLE;
   if (maleoon_CreateShaderModule(_device, &clean, NULL, &mod) != VK_SUCCESS)
      return VK_NULL_HANDLE;

   st->module = mod;
   if (st->pNext == smci)
      st->pNext = smci->pNext;
   return mod;
}

static bool
is_dual_src_factor(VkBlendFactor f)
{
   return f == VK_BLEND_FACTOR_SRC1_COLOR ||
          f == VK_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR ||
          f == VK_BLEND_FACTOR_SRC1_ALPHA ||
          f == VK_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA;
}

static VkPipelineLayout
create_tbdr_companion_layout(struct maleoon_device *dev, VkPipelineLayout orig_layout,
                             uint32_t *out_tbdr_set)
{
   if (!dev->tbdr_dsl)
      return VK_NULL_HANDLE;
   struct maleoon_layout_meta lm_copy = {0};
   simple_mtx_lock(&dev->pipe_mutex);
   struct maleoon_layout_meta *lm =
      orig_layout ? _mesa_hash_table_u64_search(dev->layout_map, (uint64_t)(uintptr_t)orig_layout) : NULL;
   if (lm) lm_copy = *lm;
   simple_mtx_unlock(&dev->pipe_mutex);

   uint32_t tbdr_set = lm_copy.set_count < MALEOON_TBDR_INPUT_SET ? lm_copy.set_count : MALEOON_TBDR_INPUT_SET;
   VkDescriptorSetLayout dsls[6];
   for (uint32_t i = 0; i < tbdr_set; i++)
      dsls[i] = (i < lm_copy.set_count && lm_copy.sets[i]) ? lm_copy.sets[i] : dev->empty_dsl;
   dsls[tbdr_set] = dev->tbdr_dsl;

   VkPushConstantRange pcr = {
      .stageFlags = VK_SHADER_STAGE_ALL_GRAPHICS,
      .offset = 0,
      .size = 256,
   };
   VkPipelineLayoutCreateInfo plci = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .setLayoutCount = tbdr_set + 1,
      .pSetLayouts = dsls,
      .pushConstantRangeCount = 1,
      .pPushConstantRanges = &pcr,
   };
   VkPipelineLayout res = VK_NULL_HANDLE;
   if (dev->dispatch_table.CreatePipelineLayout(dev->dispatch_handle, &plci, NULL, &res) != VK_SUCCESS)
      return VK_NULL_HANDLE;
   *out_tbdr_set = tbdr_set;
   return res;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateGraphicsPipelines(VkDevice _device, VkPipelineCache pipelineCache,
                                uint32_t createInfoCount,
                                const VkGraphicsPipelineCreateInfo *pCreateInfos,
                                const VkAllocationCallbacks *pAllocator,
                                VkPipeline *pPipelines)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   VkGraphicsPipelineCreateInfo *cis = calloc(createInfoCount, sizeof(*cis));
   VkPipelineRasterizationStateCreateInfo *rast_copies = calloc(createInfoCount, sizeof(*rast_copies));
   VkPipelineMultisampleStateCreateInfo *ms_copies = calloc(createInfoCount, sizeof(*ms_copies));
   VkPipelineDepthStencilStateCreateInfo *ds_copies = calloc(createInfoCount, sizeof(*ds_copies));
   VkPipelineViewportStateCreateInfo *vp_copies = calloc(createInfoCount, sizeof(*vp_copies));
   VkPipelineColorBlendStateCreateInfo *cb_copies = calloc(createInfoCount, sizeof(*cb_copies));
   VkPipelineColorBlendAttachmentState **cb_att_arrs = calloc(createInfoCount, sizeof(void *));
   VkPipelineVertexInputStateCreateInfo *vi_copies = calloc(createInfoCount, sizeof(*vi_copies));
   VkVertexInputBindingDescription **vi_bind_arrs = calloc(createInfoCount, sizeof(void *));
   VkVertexInputAttributeDescription **vi_attr_arrs = calloc(createInfoCount, sizeof(void *));
   VkPipelineShaderStageCreateInfo **stage_arrs = calloc(createInfoCount, sizeof(void *));
   struct maleoon_pipe_meta *pmetas = calloc(createInfoCount, sizeof(*pmetas));
   VkShaderModule temp_mods[128];
   int n_temp_mods = 0;

   static const VkViewport dummy_vp = { 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f };
   static const VkRect2D dummy_sc = { { 0, 0 }, { 1, 1 } };

   for (uint32_t i = 0; i < createInfoCount; i++) {
      cis[i] = pCreateInfos[i];
      pmetas[i].layout = cis[i].layout;
      pmetas[i].topology = cis[i].pInputAssemblyState ?
         cis[i].pInputAssemblyState->topology : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

      const VkPipelineRenderingCreateInfo *pri = NULL;
      for (const VkBaseInStructure *n = (const VkBaseInStructure *)cis[i].pNext; n; n = n->pNext) {
         if (n->sType == VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO)
            pri = (const VkPipelineRenderingCreateInfo *)n;
         else if (n->sType == VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO)
            cis[i].flags |= (VkPipelineCreateFlags)((const VkPipelineCreateFlags2CreateInfo *)n)->flags;
      }

      if (cis[i].renderPass == VK_NULL_HANDLE && pri) {
         struct maleoon_rp_key k;
         memset(&k, 0, sizeof(k));
         VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
         if (cis[i].pMultisampleState && cis[i].pMultisampleState->rasterizationSamples)
            samples = cis[i].pMultisampleState->rasterizationSamples;

         k.n_color = pri->colorAttachmentCount > 8 ? 8 : pri->colorAttachmentCount;
         for (uint32_t c = 0; c < k.n_color; c++) {
            k.c_fmt[c] = pri->pColorAttachmentFormats[c];
            k.c_samp[c] = samples;
            k.c_load[c] = VK_ATTACHMENT_LOAD_OP_LOAD;
            k.c_store[c] = VK_ATTACHMENT_STORE_OP_STORE;
            k.c_lay[c] = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
         }
         VkFormat dsf = pri->depthAttachmentFormat ? pri->depthAttachmentFormat : pri->stencilAttachmentFormat;
         if (dsf != VK_FORMAT_UNDEFINED) {
            k.ds_fmt = dsf;
            k.ds_samp = samples;
            k.d_load = VK_ATTACHMENT_LOAD_OP_LOAD;
            k.d_store = VK_ATTACHMENT_STORE_OP_STORE;
            k.s_load = VK_ATTACHMENT_LOAD_OP_LOAD;
            k.s_store = VK_ATTACHMENT_STORE_OP_STORE;
            k.ds_lay = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
         }
         cis[i].renderPass = maleoon_get_or_create_rp(dev, &k);
         cis[i].subpass = 0;
      }

      /* Strip emulated pNext nodes (dynamic_rendering, local_read, maintenance5, feedback) */
      for (const VkBaseInStructure *n = (const VkBaseInStructure *)cis[i].pNext; n; n = n->pNext) {
         if (n->sType == VK_STRUCTURE_TYPE_PIPELINE_CREATION_FEEDBACK_CREATE_INFO) {
            const VkPipelineCreationFeedbackCreateInfo *fb =
               (const VkPipelineCreationFeedbackCreateInfo *)n;
            if (fb->pPipelineCreationFeedback) {
               fb->pPipelineCreationFeedback->flags = VK_PIPELINE_CREATION_FEEDBACK_VALID_BIT;
               fb->pPipelineCreationFeedback->duration = 0;
            }
            for (uint32_t s = 0; s < fb->pipelineStageCreationFeedbackCount; s++) {
               if (fb->pPipelineStageCreationFeedbacks) {
                  fb->pPipelineStageCreationFeedbacks[s].flags = VK_PIPELINE_CREATION_FEEDBACK_VALID_BIT;
                  fb->pPipelineStageCreationFeedbacks[s].duration = 0;
               }
            }
         }
      }
      cis[i].flags &= ~(VK_PIPELINE_CREATE_FAIL_ON_PIPELINE_COMPILE_REQUIRED_BIT |
                        VK_PIPELINE_CREATE_COLOR_ATTACHMENT_FEEDBACK_LOOP_BIT_EXT |
                        VK_PIPELINE_CREATE_DEPTH_STENCIL_ATTACHMENT_FEEDBACK_LOOP_BIT_EXT);
      const VkBaseInStructure *pn = cis[i].pNext;
      while (pn && (pn->sType == VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO ||
                    pn->sType == VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO ||
                    pn->sType == VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_LOCATION_INFO ||
                    pn->sType == VK_STRUCTURE_TYPE_RENDERING_INPUT_ATTACHMENT_INDEX_INFO ||
                    pn->sType == VK_STRUCTURE_TYPE_PIPELINE_CREATION_FEEDBACK_CREATE_INFO))
         pn = pn->pNext;
      cis[i].pNext = pn;

      /* Inspect ColorBlendState for TBDR dualSrcBlend or logicOp emulation */
      struct maleoon_fs_blend_info fs_blend = {0};
      if (cis[i].pColorBlendState) {
         const VkPipelineColorBlendStateCreateInfo *cb = cis[i].pColorBlendState;
         bool want_logic = cb->logicOpEnable && cb->logicOp != VK_LOGIC_OP_COPY;
         bool want_dual = false;
         if (cb->attachmentCount > 0 && cb->pAttachments && cb->pAttachments[0].blendEnable) {
            const VkPipelineColorBlendAttachmentState *a0 = &cb->pAttachments[0];
            want_dual = is_dual_src_factor(a0->srcColorBlendFactor) ||
                        is_dual_src_factor(a0->dstColorBlendFactor) ||
                        is_dual_src_factor(a0->srcAlphaBlendFactor) ||
                        is_dual_src_factor(a0->dstAlphaBlendFactor);
         }

         if (cb->logicOpEnable || want_dual) {
            cb_copies[i] = *cb;
            cb_copies[i].logicOpEnable = VK_FALSE;
            cb_copies[i].logicOp = VK_LOGIC_OP_COPY;
            if (cb->attachmentCount > 0 && cb->pAttachments) {
               cb_att_arrs[i] = calloc(cb->attachmentCount, sizeof(VkPipelineColorBlendAttachmentState));
               memcpy(cb_att_arrs[i], cb->pAttachments,
                      cb->attachmentCount * sizeof(VkPipelineColorBlendAttachmentState));
               if (want_logic || want_dual) {
                  cb_att_arrs[i][0].blendEnable = VK_FALSE;
                  cb_att_arrs[i][0].srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
                  cb_att_arrs[i][0].dstColorBlendFactor = VK_BLEND_FACTOR_ZERO;
                  cb_att_arrs[i][0].srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
                  cb_att_arrs[i][0].dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
                  cb_att_arrs[i][0].colorWriteMask = 0xf;
               }
               cb_copies[i].pAttachments = cb_att_arrs[i];
            }
            cis[i].pColorBlendState = &cb_copies[i];

            if (want_logic || want_dual) {
               uint32_t tbdr_set = MALEOON_TBDR_INPUT_SET;
               VkPipelineLayout tlay = create_tbdr_companion_layout(dev, cis[i].layout, &tbdr_set);
               if (tlay) {
                  pmetas[i].tbdr_blend = true;
                  pmetas[i].tbdr_layout = tlay;
                  pmetas[i].tbdr_set = tbdr_set;
                  cis[i].layout = tlay;

                  fs_blend.emulate_dual_src = want_dual && !want_logic;
                  fs_blend.emulate_logic_op = want_logic;
                  fs_blend.logic_op = cb->logicOp;
                  if (cb->attachmentCount > 0 && cb->pAttachments)
                     fs_blend.att0 = cb->pAttachments[0];
                  else
                     fs_blend.att0.colorWriteMask = 0xf;
                  memcpy(fs_blend.blend_constants, cb->blendConstants, sizeof(fs_blend.blend_constants));
                  fs_blend.tbdr_set = tbdr_set;
               }
            }
         }
      }

      /* Strip emulated rasterization pNext structs (provoking_vertex, line_rasterization, depth_clip_enable) */
      if (cis[i].pRasterizationState && cis[i].pRasterizationState->pNext) {
         rast_copies[i] = *cis[i].pRasterizationState;
         for (const VkBaseInStructure *rn = (const VkBaseInStructure *)rast_copies[i].pNext; rn; rn = rn->pNext) {
            if (rn->sType == VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_DEPTH_CLIP_STATE_CREATE_INFO_EXT) {
               const VkPipelineRasterizationDepthClipStateCreateInfoEXT *dc =
                  (const VkPipelineRasterizationDepthClipStateCreateInfoEXT *)rn;
               if (!dc->depthClipEnable)
                  rast_copies[i].depthClampEnable = VK_TRUE;
            }
         }
         rast_copies[i].pNext = NULL;
         cis[i].pRasterizationState = &rast_copies[i];
      }

      /* Parse VK_EXT_vertex_attribute_divisor on pVertexInputState */
      struct maleoon_vs_rewrite_info vs_rw = {0};
      if (cis[i].pVertexInputState) {
         const VkPipelineVertexInputStateCreateInfo *vi = cis[i].pVertexInputState;
         for (uint32_t b = 0; b < vi->vertexBindingDescriptionCount; b++) {
            uint32_t bind = vi->pVertexBindingDescriptions[b].binding;
            if (bind < 16)
               pmetas[i].binding_strides[bind] = vi->pVertexBindingDescriptions[b].stride;
         }

         const VkPipelineVertexInputDivisorStateCreateInfo *div_ci = NULL;
         for (const VkBaseInStructure *vn = (const VkBaseInStructure *)vi->pNext; vn; vn = vn->pNext) {
            if (vn->sType == VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_DIVISOR_STATE_CREATE_INFO ||
                vn->sType == VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_DIVISOR_STATE_CREATE_INFO_EXT) {
               div_ci = (const VkPipelineVertexInputDivisorStateCreateInfo *)vn;
               break;
            }
         }

         if (div_ci) {
            bool div_bind_active[16] = {0};
            uint32_t div_bind_val[16] = {0};
            for (uint32_t d = 0; d < div_ci->vertexBindingDivisorCount; d++) {
               uint32_t b = div_ci->pVertexBindingDivisors[d].binding;
               uint32_t dv = div_ci->pVertexBindingDivisors[d].divisor;
               if (b < 16 && dv != 1) {
                  div_bind_active[b] = true;
                  div_bind_val[b] = dv;
               }
            }

            vi_copies[i] = *vi;
            vi_copies[i].pNext = NULL;

            /* Collect divisored attributes & filter them out of vendor pVertexInputState */
            uint32_t kept_attr_cnt = 0;
            bool kept_bind_used[16] = {0};
            if (vi->vertexAttributeDescriptionCount) {
               vi_attr_arrs[i] = calloc(vi->vertexAttributeDescriptionCount,
                                        sizeof(VkVertexInputAttributeDescription));
               for (uint32_t a = 0; a < vi->vertexAttributeDescriptionCount; a++) {
                  const VkVertexInputAttributeDescription *ad = &vi->pVertexAttributeDescriptions[a];
                  if (ad->binding < 16 && div_bind_active[ad->binding] &&
                      vs_rw.n_div_attrs < MALEOON_MAX_DIV_ATTRS) {
                     vs_rw.div_attrs[vs_rw.n_div_attrs++] = (struct maleoon_div_attr_desc){
                        .location = ad->location,
                        .binding = ad->binding,
                        .format = ad->format,
                        .offset = ad->offset,
                        .divisor = div_bind_val[ad->binding],
                        .stride = pmetas[i].binding_strides[ad->binding],
                     };
                  } else {
                     vi_attr_arrs[i][kept_attr_cnt++] = *ad;
                     if (ad->binding < 16)
                        kept_bind_used[ad->binding] = true;
                  }
               }
            }

            uint32_t kept_bind_cnt = 0;
            if (vi->vertexBindingDescriptionCount) {
               vi_bind_arrs[i] = calloc(vi->vertexBindingDescriptionCount,
                                        sizeof(VkVertexInputBindingDescription));
               for (uint32_t b = 0; b < vi->vertexBindingDescriptionCount; b++) {
                  uint32_t bind = vi->pVertexBindingDescriptions[b].binding;
                  if (bind >= 16 || !div_bind_active[bind] || kept_bind_used[bind])
                     vi_bind_arrs[i][kept_bind_cnt++] = vi->pVertexBindingDescriptions[b];
               }
            }

            vi_copies[i].vertexBindingDescriptionCount = kept_bind_cnt;
            vi_copies[i].pVertexBindingDescriptions = kept_bind_cnt ? vi_bind_arrs[i] : NULL;
            vi_copies[i].vertexAttributeDescriptionCount = kept_attr_cnt;
            vi_copies[i].pVertexAttributeDescriptions = kept_attr_cnt ? vi_attr_arrs[i] : NULL;
            cis[i].pVertexInputState = &vi_copies[i];

            if (vs_rw.n_div_attrs > 0)
               pmetas[i].has_div = true;
         }
      }

      if (cis[i].stageCount && cis[i].pStages) {
         bool has_tess_stage = false;
         for (uint32_t s = 0; s < cis[i].stageCount; s++) {
            if (cis[i].pStages[s].stage & (VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT |
                                           VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT))
               has_tess_stage = true;
         }

         stage_arrs[i] = calloc(cis[i].stageCount, sizeof(VkPipelineShaderStageCreateInfo));
         memcpy(stage_arrs[i], cis[i].pStages,
                cis[i].stageCount * sizeof(VkPipelineShaderStageCreateInfo));
         for (uint32_t s = 0; s < cis[i].stageCount; s++) {
            VkPipelineShaderStageCreateInfo *st = &stage_arrs[i][s];
            const VkShaderModuleCreateInfo *inline_smci =
               (st->module == VK_NULL_HANDLE)
                  ? vk_find_struct_const(st->pNext, SHADER_MODULE_CREATE_INFO)
                  : NULL;

            if (st->stage == VK_SHADER_STAGE_VERTEX_BIT) {
               /* Obtain raw VS SPIR-V (from inline smci or shader_map) to check XFB & divisor */
               const uint32_t *raw_w = NULL;
               size_t raw_nw = 0;
               if (inline_smci && inline_smci->pCode && inline_smci->codeSize >= 20) {
                  raw_w = inline_smci->pCode;
                  raw_nw = inline_smci->codeSize / 4;
               } else if (st->module) {
                  simple_mtx_lock(&dev->state_mutex);
                  struct maleoon_shader_meta *sm =
                     _mesa_hash_table_u64_search(dev->shader_map, (uint64_t)(uintptr_t)st->module);
                  if (sm) { raw_w = sm->words; raw_nw = sm->nwords; }
                  simple_mtx_unlock(&dev->state_mutex);
               }

               bool has_xfb = raw_w && maleoon_spv_has_xfb(raw_w, raw_nw);
               if (has_xfb) {
                  pmetas[i].has_xfb = true;
                  maleoon_spv_extract_xfb_strides(raw_w, raw_nw, pmetas[i].xfb_strides);
                  vs_rw.enable_xfb = true;
                  memcpy(vs_rw.xfb_strides, pmetas[i].xfb_strides, sizeof(vs_rw.xfb_strides));
               }

               if (raw_w && (vs_rw.n_div_attrs > 0 || (has_xfb && inline_smci) || has_tess_stage)) {
                  uint32_t *san_w = NULL;
                  size_t san_nw = 0;
                  const uint32_t *cur_w = raw_w;
                  size_t cur_nw = raw_nw;
                  if (maleoon_spv_base_sanitize(cur_w, cur_nw, false, &san_w, &san_nw) &&
                      san_w && san_nw >= 5) {
                     cur_w = san_w;
                     cur_nw = san_nw;
                  }

                  uint32_t *pv_wrapped = NULL;
                  size_t pv_nw = 0;
                  if (has_tess_stage &&
                      maleoon_spv_wrap_vs_per_vertex(cur_w, cur_nw, &pv_wrapped, &pv_nw) &&
                      pv_wrapped && pv_nw >= 5) {
                     cur_w = pv_wrapped;
                     cur_nw = pv_nw;
                  }

                  uint32_t *rewritten = NULL;
                  size_t rw_nw = 0;
                  const uint32_t *final_w = cur_w;
                  size_t final_nw = cur_nw;
                  if ((vs_rw.n_div_attrs > 0 || (has_xfb && inline_smci)) &&
                      maleoon_spv_rewrite_vs(cur_w, cur_nw, &vs_rw, &rewritten, &rw_nw) &&
                      rewritten && rw_nw >= 5) {
                     final_w = rewritten;
                     final_nw = rw_nw;
                  }

                  if (final_w != raw_w) {
                     VkShaderModule new_mod = VK_NULL_HANDLE;
                     if (create_vendor_shader_module_raw(dev, final_w, final_nw, &new_mod) == VK_SUCCESS) {
                        st->module = new_mod;
                        if (inline_smci && st->pNext == inline_smci)
                           st->pNext = inline_smci->pNext;
                        if (n_temp_mods < 128)
                           temp_mods[n_temp_mods++] = new_mod;
                     }
                     free(rewritten);
                     free(pv_wrapped);
                     free(san_w);
                     continue;
                  }
                  free(rewritten);
                  free(pv_wrapped);
                  free(san_w);
               }
            } else if (st->stage == VK_SHADER_STAGE_FRAGMENT_BIT && pmetas[i].tbdr_blend) {
               const uint32_t *raw_w = NULL;
               size_t raw_nw = 0;
               if (inline_smci && inline_smci->pCode && inline_smci->codeSize >= 20) {
                  raw_w = inline_smci->pCode;
                  raw_nw = inline_smci->codeSize / 4;
               } else if (st->module) {
                  simple_mtx_lock(&dev->state_mutex);
                  struct maleoon_shader_meta *sm =
                     _mesa_hash_table_u64_search(dev->shader_map, (uint64_t)(uintptr_t)st->module);
                  if (sm) { raw_w = sm->words; raw_nw = sm->nwords; }
                  simple_mtx_unlock(&dev->state_mutex);
               }

               if (raw_w) {
                  uint32_t *san_w = NULL;
                  size_t san_nw = 0;
                  const uint32_t *cur_w = raw_w;
                  size_t cur_nw = raw_nw;
                  if (maleoon_spv_base_sanitize(cur_w, cur_nw, false, &san_w, &san_nw) &&
                      san_w && san_nw >= 5) {
                     cur_w = san_w;
                     cur_nw = san_nw;
                  }

                  uint32_t *rewritten = NULL;
                  size_t rw_nw = 0;
                  if (maleoon_spv_rewrite_fs_blend(cur_w, cur_nw, &fs_blend, &rewritten, &rw_nw) &&
                      rewritten && rw_nw >= 5) {
                     VkShaderModule new_mod = VK_NULL_HANDLE;
                     if (create_vendor_shader_module_raw(dev, rewritten, rw_nw, &new_mod) == VK_SUCCESS) {
                        st->module = new_mod;
                        if (inline_smci && st->pNext == inline_smci)
                           st->pNext = inline_smci->pNext;
                        if (n_temp_mods < 128)
                           temp_mods[n_temp_mods++] = new_mod;
                     }
                     free(rewritten);
                     free(san_w);
                     continue;
                  }
                  free(rewritten);
                  free(san_w);
               }
            }

            VkShaderModule m = materialize_inline_shader(_device, st);
            if (m && n_temp_mods < 128)
               temp_mods[n_temp_mods++] = m;
         }
         cis[i].pStages = stage_arrs[i];
      }

      /* libhvgr.so skips executing the vertex shader entirely when rasterizerDiscardEnable
       * is VK_TRUE (assuming no transform feedback). When XFB is present, run the pipeline
       * with rasterizerDiscardEnable=VK_FALSE and all color/depth/stencil writes masked off
       * so the VS always runs and writes XFB outputs via BDA without touching attachments. */
      if (pmetas[i].has_xfb && cis[i].pRasterizationState &&
          cis[i].pRasterizationState->rasterizerDiscardEnable == VK_TRUE) {
         if (cis[i].pRasterizationState != &rast_copies[i])
            rast_copies[i] = *cis[i].pRasterizationState;
         rast_copies[i].rasterizerDiscardEnable = VK_FALSE;
         cis[i].pRasterizationState = &rast_copies[i];

         if (!cis[i].pMultisampleState || !cis[i].pMultisampleState->rasterizationSamples) {
            ms_copies[i] = (VkPipelineMultisampleStateCreateInfo){
               .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
               .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
            };
            cis[i].pMultisampleState = &ms_copies[i];
         }
         if (!cis[i].pViewportState) {
            vp_copies[i] = (VkPipelineViewportStateCreateInfo){
               .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
               .viewportCount = 1,
               .pViewports = &dummy_vp,
               .scissorCount = 1,
               .pScissors = &dummy_sc,
            };
            cis[i].pViewportState = &vp_copies[i];
         }
         ds_copies[i] = (VkPipelineDepthStencilStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
            .depthTestEnable = VK_FALSE,
            .depthWriteEnable = VK_FALSE,
            .stencilTestEnable = VK_FALSE,
         };
         cis[i].pDepthStencilState = &ds_copies[i];

         uint32_t n_col = pri ? pri->colorAttachmentCount :
                          (cis[i].pColorBlendState ? cis[i].pColorBlendState->attachmentCount : 1);
         if (n_col > 8) n_col = 8;
         free(cb_att_arrs[i]);
         cb_att_arrs[i] = n_col ? calloc(n_col, sizeof(VkPipelineColorBlendAttachmentState)) : NULL;
         /* Zero-initialized => blendEnable=FALSE, colorWriteMask=0 (no color writes!) */
         cb_copies[i] = (VkPipelineColorBlendStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
            .attachmentCount = n_col,
            .pAttachments = cb_att_arrs[i],
         };
         cis[i].pColorBlendState = &cb_copies[i];
      }
   }

   VkResult r = dev->dispatch_table.CreateGraphicsPipelines(
      dev->dispatch_handle, pipelineCache, createInfoCount, cis, NULL, pPipelines);

   if (r == VK_SUCCESS) {
      bool any_special = false;
      for (uint32_t i = 0; i < createInfoCount; i++) {
         if (pPipelines[i] && (pmetas[i].has_div || pmetas[i].has_xfb || pmetas[i].tbdr_blend)) {
            any_special = true;
            break;
         }
      }
      if (any_special) {
         simple_mtx_lock(&dev->pipe_mutex);
         for (uint32_t i = 0; i < createInfoCount; i++) {
            if (pPipelines[i] && (pmetas[i].has_div || pmetas[i].has_xfb || pmetas[i].tbdr_blend)) {
               struct maleoon_pipe_meta *pm = calloc(1, sizeof(*pm));
               if (pm) {
                  *pm = pmetas[i];
                  if (!_mesa_hash_table_u64_search(dev->pipe_map, (uint64_t)(uintptr_t)pPipelines[i]))
                     __atomic_add_fetch(&dev->special_pipe_count, 1, __ATOMIC_RELEASE);
                  _mesa_hash_table_u64_insert(dev->pipe_map, (uint64_t)(uintptr_t)pPipelines[i], pm);
               }
            }
         }
         simple_mtx_unlock(&dev->pipe_mutex);
      }
   }

   for (int i = 0; i < n_temp_mods; i++)
      maleoon_DestroyShaderModule(_device, temp_mods[i], NULL);
   for (uint32_t i = 0; i < createInfoCount; i++) {
      if (r != VK_SUCCESS && pmetas[i].tbdr_layout)
         dev->dispatch_table.DestroyPipelineLayout(dev->dispatch_handle, pmetas[i].tbdr_layout, NULL);
      free(stage_arrs[i]);
      free(vi_bind_arrs[i]);
      free(vi_attr_arrs[i]);
      free(cb_att_arrs[i]);
   }
   free(pmetas);
   free(stage_arrs);
   free(vi_attr_arrs);
   free(vi_bind_arrs);
   free(vi_copies);
   free(cb_att_arrs);
   free(cb_copies);
   free(vp_copies);
   free(ds_copies);
   free(ms_copies);
   free(rast_copies);
   free(cis);
   return r;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyPipeline(VkDevice _device, VkPipeline pipeline,
                        const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (pipeline && __atomic_load_n(&dev->special_pipe_count, __ATOMIC_ACQUIRE) > 0) {
      VkPipelineLayout tlay = VK_NULL_HANDLE;
      simple_mtx_lock(&dev->pipe_mutex);
      struct maleoon_pipe_meta *pm =
         _mesa_hash_table_u64_search(dev->pipe_map, (uint64_t)(uintptr_t)pipeline);
      if (pm) {
         _mesa_hash_table_u64_remove(dev->pipe_map, (uint64_t)(uintptr_t)pipeline);
         __atomic_sub_fetch(&dev->special_pipe_count, 1, __ATOMIC_RELEASE);
         tlay = pm->tbdr_layout;
         free(pm);
      }
      simple_mtx_unlock(&dev->pipe_mutex);
      if (tlay)
         dev->dispatch_table.DestroyPipelineLayout(dev->dispatch_handle, tlay, NULL);
   }
   dev->dispatch_table.DestroyPipeline(dev->dispatch_handle, pipeline, NULL);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateComputePipelines(VkDevice _device, VkPipelineCache pipelineCache,
                               uint32_t createInfoCount,
                               const VkComputePipelineCreateInfo *pCreateInfos,
                               const VkAllocationCallbacks *pAllocator,
                               VkPipeline *pPipelines)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   VkComputePipelineCreateInfo *cis = calloc(createInfoCount, sizeof(*cis));
   VkShaderModule temp_mods[32];
   int n_temp_mods = 0;

   for (uint32_t i = 0; i < createInfoCount; i++) {
      cis[i] = pCreateInfos[i];
      for (const VkBaseInStructure *n = (const VkBaseInStructure *)cis[i].pNext; n; n = n->pNext) {
         if (n->sType == VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO)
            cis[i].flags |= (VkPipelineCreateFlags)((const VkPipelineCreateFlags2CreateInfo *)n)->flags;
      }
      if (cis[i].pNext &&
          ((const VkBaseInStructure *)cis[i].pNext)->sType == VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO)
         cis[i].pNext = ((const VkBaseInStructure *)cis[i].pNext)->pNext;

      VkShaderModule m = materialize_inline_shader(_device, &cis[i].stage);
      if (m && n_temp_mods < 32)
         temp_mods[n_temp_mods++] = m;
   }

   VkResult r = dev->dispatch_table.CreateComputePipelines(
      dev->dispatch_handle, pipelineCache, createInfoCount, cis, NULL, pPipelines);

   for (int i = 0; i < n_temp_mods; i++)
      dev->dispatch_table.DestroyShaderModule(dev->dispatch_handle, temp_mods[i], NULL);
   free(cis);
   return r;
}

/* ---------------- Maintenance5 & null vertex/index buffer guards ---------------- */
VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBindIndexBuffer2(VkCommandBuffer commandBuffer, VkBuffer buffer,
                            VkDeviceSize offset, VkDeviceSize size, VkIndexType indexType)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   struct maleoon_device *dev = cb->device;
   dev->dispatch_table.CmdBindIndexBuffer(
      cb->dispatch_handle,
      buffer ? buffer : dev->dummy_buf,
      buffer ? offset : 0,
      indexType);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBindVertexBuffers(VkCommandBuffer commandBuffer,
                             uint32_t firstBinding, uint32_t bindingCount,
                             const VkBuffer *pBuffers, const VkDeviceSize *pOffsets)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   struct maleoon_device *dev = cb->device;
   for (uint32_t i = 0; i < bindingCount; i++) {
      uint32_t b = firstBinding + i;
      if (b < 16) {
         cb->vbo_buf[b] = pBuffers[i];
         cb->vbo_off[b] = pOffsets[i];
         cb->vbo_has_dyn_stride[b] = false;
      }
   }

   bool has_null = false;
   for (uint32_t i = 0; i < bindingCount && i < 32; i++) {
      if (pBuffers[i] == VK_NULL_HANDLE) { has_null = true; break; }
   }
   if (!has_null || bindingCount > 32) {
      dev->dispatch_table.CmdBindVertexBuffers(cb->dispatch_handle, firstBinding,
                                               bindingCount, pBuffers, pOffsets);
      return;
   }
   VkBuffer bufs[32];
   VkDeviceSize offs[32];
   for (uint32_t i = 0; i < bindingCount; i++) {
      bufs[i] = pBuffers[i] ? pBuffers[i] : dev->dummy_buf;
      offs[i] = pBuffers[i] ? pOffsets[i] : 0;
   }
   dev->dispatch_table.CmdBindVertexBuffers(cb->dispatch_handle, firstBinding,
                                            bindingCount, bufs, offs);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBindVertexBuffers2(VkCommandBuffer commandBuffer,
                              uint32_t firstBinding, uint32_t bindingCount,
                              const VkBuffer *pBuffers, const VkDeviceSize *pOffsets,
                              const VkDeviceSize *pSizes, const VkDeviceSize *pStrides)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   struct maleoon_device *dev = cb->device;
   bool has_null = false;
   for (uint32_t i = 0; i < bindingCount; i++) {
      uint32_t b = firstBinding + i;
      if (b < 16) {
         cb->vbo_buf[b] = pBuffers[i];
         cb->vbo_off[b] = pBuffers[i] ? pOffsets[i] : 0;
         if (pStrides) {
            cb->vbo_stride[b] = (uint32_t)pStrides[i];
            cb->vbo_has_dyn_stride[b] = true;
         }
      }
      if (pBuffers[i] == VK_NULL_HANDLE)
         has_null = true;
   }

   if (dev->dispatch_table.CmdBindVertexBuffers2) {
      if (!has_null || bindingCount > 32) {
         dev->dispatch_table.CmdBindVertexBuffers2(
            cb->dispatch_handle, firstBinding, bindingCount,
            pBuffers, pOffsets, pSizes, pStrides);
         return;
      }
      VkBuffer bufs[32];
      VkDeviceSize offs[32], szs[32];
      for (uint32_t i = 0; i < bindingCount; i++) {
         bufs[i] = pBuffers[i] ? pBuffers[i] : dev->dummy_buf;
         offs[i] = pBuffers[i] ? pOffsets[i] : 0;
         if (pSizes)
            szs[i] = pBuffers[i] ? pSizes[i] : 4096;
      }
      dev->dispatch_table.CmdBindVertexBuffers2(
         cb->dispatch_handle, firstBinding, bindingCount,
         bufs, offs, pSizes ? szs : NULL, pStrides);
      return;
   }
   maleoon_CmdBindVertexBuffers(commandBuffer, firstBinding, bindingCount, pBuffers, pOffsets);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdSetPrimitiveTopology(VkCommandBuffer commandBuffer,
                                VkPrimitiveTopology primitiveTopology)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->dyn_topology = primitiveTopology;
   cb->has_dyn_topology = true;
   if (cb->device->dispatch_table.CmdSetPrimitiveTopology)
      cb->device->dispatch_table.CmdSetPrimitiveTopology(cb->dispatch_handle, primitiveTopology);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdSetRasterizerDiscardEnable(VkCommandBuffer commandBuffer,
                                      VkBool32 rasterizerDiscardEnable)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->dyn_rast_discard = rasterizerDiscardEnable;
   VkBool32 effective = rasterizerDiscardEnable;
   if (cb->has_bound_pipe && cb->bound_pipe.has_xfb && effective)
      effective = VK_FALSE;
   if (cb->device->dispatch_table.CmdSetRasterizerDiscardEnable)
      cb->device->dispatch_table.CmdSetRasterizerDiscardEnable(cb->dispatch_handle, effective);
}

/* ---------------- VS-BDA Divisor / Transform Feedback / Query Emulation ---------------- */
static uint64_t
calc_prim_count(VkPrimitiveTopology topo, uint32_t vtx_count, uint32_t inst_count)
{
   uint64_t prims = 0;
   switch (topo) {
   case VK_PRIMITIVE_TOPOLOGY_POINT_LIST:
      prims = vtx_count;
      break;
   case VK_PRIMITIVE_TOPOLOGY_LINE_LIST:
      prims = vtx_count / 2;
      break;
   case VK_PRIMITIVE_TOPOLOGY_LINE_STRIP:
      prims = vtx_count >= 2 ? vtx_count - 1 : 0;
      break;
   case VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST:
      prims = vtx_count / 3;
      break;
   case VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP:
   case VK_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN:
      prims = vtx_count >= 3 ? vtx_count - 2 : 0;
      break;
   default:
      prims = vtx_count / 3;
      break;
   }
   return prims * (uint64_t)(inst_count ? inst_count : 1);
}

static VkDescriptorSet
maleoon_get_tbdr_ds_for_view(struct maleoon_device *dev, VkImageView view)
{
   if (!view)
      view = dev->dummy_img_view;
   simple_mtx_lock(&dev->state_mutex);
   for (uint32_t i = 0; i < MALEOON_MAX_TBDR_DS; i++) {
      if (dev->tbdr_ds_cache[i].view == view && dev->tbdr_ds_cache[i].ds) {
         VkDescriptorSet ds = dev->tbdr_ds_cache[i].ds;
         simple_mtx_unlock(&dev->state_mutex);
         return ds;
      }
   }
   uint32_t slot = dev->tbdr_ds_next % MALEOON_MAX_TBDR_DS;
   dev->tbdr_ds_next++;
   VkDescriptorSet ds = dev->tbdr_ds_cache[slot].ds;
   dev->tbdr_ds_cache[slot].view = view;
   simple_mtx_unlock(&dev->state_mutex);

   if (ds) {
      VkDescriptorImageInfo dii = {
         .imageView = view,
         .imageLayout = VK_IMAGE_LAYOUT_GENERAL,
      };
      VkWriteDescriptorSet wds = {
         .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
         .dstSet = ds,
         .dstBinding = 0,
         .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT,
         .pImageInfo = &dii,
      };
      dev->dispatch_table.UpdateDescriptorSets(dev->dispatch_handle, 1, &wds, 0, NULL);
   }
   return ds;
}

static void
maleoon_prepare_draw_aux(struct maleoon_cmd_buffer *cb,
                         uint32_t vertex_count, uint32_t instance_count,
                         uint32_t first_vertex, uint32_t first_instance)
{
   struct maleoon_device *dev = cb->device;
   if (!cb->has_bound_pipe)
      return;
   const struct maleoon_pipe_meta *pm = &cb->bound_pipe;

   /* Bind TBDR subpassInput descriptor & tile barrier for dualSrcBlend / logicOp */
   if (pm->tbdr_blend && pm->tbdr_layout) {
      VkMemoryBarrier mb = {
         .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
         .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
         .dstAccessMask = VK_ACCESS_INPUT_ATTACHMENT_READ_BIT,
      };
      dev->dispatch_table.CmdPipelineBarrier(
         cb->dispatch_handle,
         VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
         VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
         VK_DEPENDENCY_BY_REGION_BIT, 1, &mb, 0, NULL, 0, NULL);

      VkImageView cv = cb->active_n_color > 0 ? cb->active_color_views[0] : dev->dummy_img_view;
      VkDescriptorSet tds = maleoon_get_tbdr_ds_for_view(dev, cv);
      if (tds) {
         dev->dispatch_table.CmdBindDescriptorSets(
            cb->dispatch_handle, VK_PIPELINE_BIND_POINT_GRAPHICS,
            pm->tbdr_layout, pm->tbdr_set, 1, &tds, 0, NULL);
      }
   }

   bool need_aux = pm->has_div || (pm->has_xfb && cb->xfb_active);
   if (!need_aux || !pm->layout)
      return;
   maleoon_ensure_aux_ring(dev);
   if (!dev->aux_ptr || !dev->aux_bda)
      return;

   uint32_t slot_off = __sync_fetch_and_add(&dev->aux_cursor, MALEOON_AUX_SLOT_ALIGN) %
                       MALEOON_AUX_RING_SIZE;
   struct maleoon_draw_aux_gpu *aux = (struct maleoon_draw_aux_gpu *)(dev->aux_ptr + slot_off);
   memset(aux, 0, sizeof(*aux));
   aux->first_instance = first_instance;
   aux->first_vertex = first_vertex;
   aux->draw_vertex_count = vertex_count;
   aux->xfb_active = (pm->has_xfb && cb->xfb_active) ? 1u : 0u;

   if (pm->has_div) {
      for (uint32_t b = 0; b < 16; b++) {
         if (cb->vbo_buf[b]) {
            VkDeviceAddress bda = maleoon_lookup_buf_bda(dev, cb->vbo_buf[b], NULL);
            if (bda)
               aux->vbo_bda[b] = bda + cb->vbo_off[b];
         }
         aux->vbo_stride[b] = cb->vbo_has_dyn_stride[b] ? cb->vbo_stride[b] : pm->binding_strides[b];
      }
   }

   if (pm->has_xfb && cb->xfb_active) {
      for (uint32_t b = 0; b < MALEOON_MAX_XFB_BUFS; b++) {
         if (cb->xfb_buf[b]) {
            VkDeviceSize bsz = 0;
            VkDeviceAddress bda = maleoon_lookup_buf_bda(dev, cb->xfb_buf[b], &bsz);
            if (bda) {
               aux->xfb_bda[b] = bda + cb->xfb_off[b];
               VkDeviceSize cap = cb->xfb_size[b];
               if (cap == VK_WHOLE_SIZE || cap == 0)
                  cap = (bsz > cb->xfb_off[b]) ? (bsz - cb->xfb_off[b]) : 0;
               aux->xfb_size[b] = (uint32_t)(cap > 0xffffffffu ? 0xffffffffu : cap);
               aux->xfb_cursor[b] = cb->xfb_cursor[b];
            }
         }
      }
   }

   uint64_t draw_aux_bda = dev->aux_bda + slot_off;
   VkPipelineLayout pc_layout = pm->tbdr_layout ? pm->tbdr_layout : pm->layout;
   dev->dispatch_table.CmdPushConstants(
      cb->dispatch_handle, pc_layout, VK_SHADER_STAGE_ALL_GRAPHICS,
      MALEOON_AUX_PC_OFFSET, sizeof(draw_aux_bda), &draw_aux_bda);

   /* Advance CPU-side XFB cursors & XFB primitive query counts */
   if (pm->has_xfb && cb->xfb_active) {
      VkPrimitiveTopology eff_topo = cb->has_dyn_topology ? cb->dyn_topology : pm->topology;
      uint64_t total_verts = (uint64_t)vertex_count * (uint64_t)(instance_count ? instance_count : 1);
      uint64_t prims_gen = calc_prim_count(eff_topo, vertex_count, instance_count);
      uint64_t prims_wr = prims_gen;

      for (uint32_t b = 0; b < MALEOON_MAX_XFB_BUFS; b++) {
         if (cb->xfb_buf[b] && pm->xfb_strides[b]) {
            uint64_t bytes = total_verts * (uint64_t)pm->xfb_strides[b];
            uint64_t cap = aux->xfb_size[b];
            uint64_t avail = (cap > cb->xfb_cursor[b]) ? (cap - cb->xfb_cursor[b]) : 0;
            if (bytes > avail) {
               uint64_t fit_verts = avail / pm->xfb_strides[b];
               uint64_t fit_prims = calc_prim_count(eff_topo, (uint32_t)fit_verts, 1);
               if (fit_prims < prims_wr) prims_wr = fit_prims;
               cb->xfb_cursor[b] += (uint32_t)(fit_verts * pm->xfb_strides[b]);
            } else {
               cb->xfb_cursor[b] += (uint32_t)bytes;
            }
         }
      }

      if (cb->xfb_query_active && cb->active_xfb_qpool) {
         simple_mtx_lock(&dev->state_mutex);
         struct maleoon_qpool_meta *qm =
            _mesa_hash_table_u64_search(dev->qpool_map, (uint64_t)(uintptr_t)cb->active_xfb_qpool);
         if (qm && cb->active_xfb_query < qm->count) {
            qm->written[cb->active_xfb_query] += prims_wr;
            qm->generated[cb->active_xfb_query] += prims_gen;
         }
         simple_mtx_unlock(&dev->state_mutex);
      }
   }
}

void
maleoon_flush_xfb_counter_updates(struct maleoon_cmd_buffer *cb)
{
   if (!cb->n_xfb_upd || cb->in_render_pass)
      return;
   struct maleoon_device *dev = cb->device;
   /* Ensure VS BDA writes are visible to subsequent transfers/VBO/host reads */
   VkMemoryBarrier mb = {
      .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
      .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
      .dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT |
                       VK_ACCESS_TRANSFER_READ_BIT |
                       VK_ACCESS_HOST_READ_BIT |
                       VK_ACCESS_SHADER_READ_BIT |
                       VK_ACCESS_INDIRECT_COMMAND_READ_BIT,
   };
   dev->dispatch_table.CmdPipelineBarrier(
      cb->dispatch_handle,
      VK_PIPELINE_STAGE_VERTEX_SHADER_BIT,
      VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
      0, 1, &mb, 0, NULL, 0, NULL);

   for (uint32_t i = 0; i < cb->n_xfb_upd; i++) {
      if (cb->xfb_upd_buf[i]) {
         dev->dispatch_table.CmdUpdateBuffer(
            cb->dispatch_handle, cb->xfb_upd_buf[i], cb->xfb_upd_off[i],
            sizeof(uint32_t), &cb->xfb_upd_val[i]);
      }
   }
   cb->n_xfb_upd = 0;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBindPipeline(VkCommandBuffer commandBuffer,
                        VkPipelineBindPoint pipelineBindPoint,
                        VkPipeline pipeline)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   struct maleoon_device *dev = cb->device;
   if (pipelineBindPoint == VK_PIPELINE_BIND_POINT_GRAPHICS) {
      cb->bound_gfx_pipe = pipeline;
      if (pipeline && __atomic_load_n(&dev->special_pipe_count, __ATOMIC_ACQUIRE) > 0) {
         simple_mtx_lock(&dev->pipe_mutex);
         struct maleoon_pipe_meta *pm =
            _mesa_hash_table_u64_search(dev->pipe_map, (uint64_t)(uintptr_t)pipeline);
         if (pm) {
            cb->bound_pipe = *pm;
            cb->has_bound_pipe = true;
         } else {
            cb->has_bound_pipe = false;
         }
         simple_mtx_unlock(&dev->pipe_mutex);
      } else {
         cb->has_bound_pipe = false;
      }
   } else if (pipelineBindPoint == VK_PIPELINE_BIND_POINT_COMPUTE) {
      cb->bound_comp_pipe = pipeline;
   }
   dev->dispatch_table.CmdBindPipeline(cb->dispatch_handle, pipelineBindPoint, pipeline);
   if (pipelineBindPoint == VK_PIPELINE_BIND_POINT_GRAPHICS &&
       cb->has_bound_pipe && cb->bound_pipe.has_xfb && cb->dyn_rast_discard &&
       dev->dispatch_table.CmdSetRasterizerDiscardEnable) {
      dev->dispatch_table.CmdSetRasterizerDiscardEnable(cb->dispatch_handle, VK_FALSE);
   }
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBindDescriptorSets(VkCommandBuffer commandBuffer,
                              VkPipelineBindPoint pipelineBindPoint,
                              VkPipelineLayout layout,
                              uint32_t firstSet,
                              uint32_t descriptorSetCount,
                              const VkDescriptorSet *pDescriptorSets,
                              uint32_t dynamicOffsetCount,
                              const uint32_t *pDynamicOffsets)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   if (pipelineBindPoint == VK_PIPELINE_BIND_POINT_COMPUTE &&
       firstSet == 0 && descriptorSetCount > 0 && pDescriptorSets) {
      cb->bound_comp_layout = layout;
      cb->bound_comp_ds[0] = pDescriptorSets[0];
      uint32_t dc = dynamicOffsetCount <= 16 ? dynamicOffsetCount : 16;
      cb->bound_comp_dyn_count[0] = dc;
      if (dc && pDynamicOffsets)
         memcpy(cb->bound_comp_dyn_off[0], pDynamicOffsets, dc * sizeof(uint32_t));
   }
   cb->device->dispatch_table.CmdBindDescriptorSets(
      cb->dispatch_handle, pipelineBindPoint, layout, firstSet,
      descriptorSetCount, pDescriptorSets, dynamicOffsetCount, pDynamicOffsets);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdDraw(VkCommandBuffer commandBuffer, uint32_t vertexCount,
                uint32_t instanceCount, uint32_t firstVertex, uint32_t firstInstance)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   maleoon_prepare_draw_aux(cb, vertexCount, instanceCount, firstVertex, firstInstance);
   cb->device->dispatch_table.CmdDraw(cb->dispatch_handle, vertexCount, instanceCount,
                                      firstVertex, firstInstance);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdDrawIndexed(VkCommandBuffer commandBuffer, uint32_t indexCount,
                       uint32_t instanceCount, uint32_t firstIndex,
                       int32_t vertexOffset, uint32_t firstInstance)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   maleoon_prepare_draw_aux(cb, indexCount, instanceCount, (uint32_t)vertexOffset, firstInstance);
   cb->device->dispatch_table.CmdDrawIndexed(cb->dispatch_handle, indexCount, instanceCount,
                                             firstIndex, vertexOffset, firstInstance);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdDrawIndirect(VkCommandBuffer commandBuffer, VkBuffer buffer,
                        VkDeviceSize offset, uint32_t drawCount, uint32_t stride)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   maleoon_prepare_draw_aux(cb, 0, 1, 0, 0);
   cb->device->dispatch_table.CmdDrawIndirect(cb->dispatch_handle, buffer, offset, drawCount, stride);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdDrawIndexedIndirect(VkCommandBuffer commandBuffer, VkBuffer buffer,
                               VkDeviceSize offset, uint32_t drawCount, uint32_t stride)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   maleoon_prepare_draw_aux(cb, 0, 1, 0, 0);
   cb->device->dispatch_table.CmdDrawIndexedIndirect(cb->dispatch_handle, buffer, offset, drawCount, stride);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdDrawIndirectCount(VkCommandBuffer commandBuffer, VkBuffer buffer, VkDeviceSize offset,
                             VkBuffer countBuffer, VkDeviceSize countBufferOffset,
                             uint32_t maxDrawCount, uint32_t stride)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   maleoon_prepare_draw_aux(cb, 0, 1, 0, 0);
   cb->device->dispatch_table.CmdDrawIndirectCount(cb->dispatch_handle, buffer, offset,
                                                   countBuffer, countBufferOffset, maxDrawCount, stride);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdDrawIndexedIndirectCount(VkCommandBuffer commandBuffer, VkBuffer buffer, VkDeviceSize offset,
                                    VkBuffer countBuffer, VkDeviceSize countBufferOffset,
                                    uint32_t maxDrawCount, uint32_t stride)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   maleoon_prepare_draw_aux(cb, 0, 1, 0, 0);
   cb->device->dispatch_table.CmdDrawIndexedIndirectCount(cb->dispatch_handle, buffer, offset,
                                                          countBuffer, countBufferOffset, maxDrawCount, stride);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBindTransformFeedbackBuffersEXT(VkCommandBuffer commandBuffer,
                                           uint32_t firstBinding, uint32_t bindingCount,
                                           const VkBuffer *pBuffers,
                                           const VkDeviceSize *pOffsets,
                                           const VkDeviceSize *pSizes)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   for (uint32_t i = 0; i < bindingCount; i++) {
      uint32_t b = firstBinding + i;
      if (b < MALEOON_MAX_XFB_BUFS) {
         cb->xfb_buf[b] = pBuffers[i];
         cb->xfb_off[b] = pOffsets[i];
         cb->xfb_size[b] = pSizes ? pSizes[i] : VK_WHOLE_SIZE;
         cb->xfb_cursor[b] = 0;
      }
   }
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBeginTransformFeedbackEXT(VkCommandBuffer commandBuffer,
                                     uint32_t firstCounterBuffer, uint32_t counterBufferCount,
                                     const VkBuffer *pCounterBuffers,
                                     const VkDeviceSize *pCounterBufferOffsets)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   struct maleoon_device *dev = cb->device;
   cb->xfb_active = true;
   for (uint32_t i = 0; i < counterBufferCount; i++) {
      uint32_t b = firstCounterBuffer + i;
      if (b >= MALEOON_MAX_XFB_BUFS)
         continue;
      if (pCounterBuffers && pCounterBuffers[i] != VK_NULL_HANDLE) {
         simple_mtx_lock(&dev->state_mutex);
         struct maleoon_buf_meta *bm =
            _mesa_hash_table_u64_search(dev->buf_map, (uint64_t)(uintptr_t)pCounterBuffers[i]);
         cb->xfb_cursor[b] = bm ? bm->xfb_counter_bytes : 0;
         simple_mtx_unlock(&dev->state_mutex);
      } else {
         cb->xfb_cursor[b] = 0;
      }
   }
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdEndTransformFeedbackEXT(VkCommandBuffer commandBuffer,
                                   uint32_t firstCounterBuffer, uint32_t counterBufferCount,
                                   const VkBuffer *pCounterBuffers,
                                   const VkDeviceSize *pCounterBufferOffsets)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   struct maleoon_device *dev = cb->device;
   cb->xfb_active = false;

   for (uint32_t i = 0; i < counterBufferCount; i++) {
      uint32_t b = firstCounterBuffer + i;
      if (b >= MALEOON_MAX_XFB_BUFS)
         continue;
      if (pCounterBuffers && pCounterBuffers[i] != VK_NULL_HANDLE) {
         simple_mtx_lock(&dev->state_mutex);
         struct maleoon_buf_meta *bm =
            _mesa_hash_table_u64_search(dev->buf_map, (uint64_t)(uintptr_t)pCounterBuffers[i]);
         if (bm)
            bm->xfb_counter_bytes = cb->xfb_cursor[b];
         simple_mtx_unlock(&dev->state_mutex);

         if (cb->n_xfb_upd < 16) {
            cb->xfb_upd_buf[cb->n_xfb_upd] = pCounterBuffers[i];
            cb->xfb_upd_off[cb->n_xfb_upd] = pCounterBufferOffsets ? pCounterBufferOffsets[i] : 0;
            cb->xfb_upd_val[cb->n_xfb_upd] = cb->xfb_cursor[b];
            cb->n_xfb_upd++;
         }
      }
   }
   /* Ensure barrier even if no counter buffer was supplied */
   if (cb->n_xfb_upd == 0 && !cb->in_render_pass) {
      cb->xfb_upd_buf[0] = VK_NULL_HANDLE;
      cb->n_xfb_upd = 1;
      maleoon_flush_xfb_counter_updates(cb);
   } else if (!cb->in_render_pass) {
      maleoon_flush_xfb_counter_updates(cb);
   }
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdDrawIndirectByteCountEXT(VkCommandBuffer commandBuffer,
                                    uint32_t instanceCount, uint32_t firstInstance,
                                    VkBuffer counterBuffer, VkDeviceSize counterBufferOffset,
                                    uint32_t counterOffset, uint32_t vertexStride)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   struct maleoon_device *dev = cb->device;
   if (!vertexStride)
      return;
   simple_mtx_lock(&dev->state_mutex);
   struct maleoon_buf_meta *bm =
      _mesa_hash_table_u64_search(dev->buf_map, (uint64_t)(uintptr_t)counterBuffer);
   uint32_t bytes = bm ? bm->xfb_counter_bytes : 0;
   simple_mtx_unlock(&dev->state_mutex);
   uint32_t vtx_cnt = (bytes > counterOffset) ? ((bytes - counterOffset) / vertexStride) : 0;
   if (vtx_cnt > 0)
      maleoon_CmdDraw(commandBuffer, vtx_cnt, instanceCount, 0, firstInstance);
}

/* ---------------- Software VK_QUERY_TYPE_TRANSFORM_FEEDBACK_STREAM_EXT QueryPools ---------------- */
static bool
is_fake_qpool(VkQueryPool qp)
{
   return (((uint64_t)(uintptr_t)qp) & 0xffffffff00000000ULL) == MALEOON_FAKE_QPOOL_TAG;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateQueryPool(VkDevice _device, const VkQueryPoolCreateInfo *pCreateInfo,
                        const VkAllocationCallbacks *pAllocator, VkQueryPool *pQueryPool)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (pCreateInfo->queryType != VK_QUERY_TYPE_TRANSFORM_FEEDBACK_STREAM_EXT &&
       pCreateInfo->queryType != VK_QUERY_TYPE_PRIMITIVES_GENERATED_EXT) {
      return dev->dispatch_table.CreateQueryPool(dev->dispatch_handle, pCreateInfo, NULL, pQueryPool);
   }
   struct maleoon_qpool_meta *qm = calloc(1, sizeof(*qm));
   if (!qm)
      return VK_ERROR_OUT_OF_HOST_MEMORY;
   qm->type = pCreateInfo->queryType;
   qm->count = pCreateInfo->queryCount ? pCreateInfo->queryCount : 1;
   qm->written = calloc(qm->count, sizeof(uint64_t));
   qm->generated = calloc(qm->count, sizeof(uint64_t));

   simple_mtx_lock(&dev->state_mutex);
   uint64_t handle_val = MALEOON_FAKE_QPOOL_TAG | (++dev->fake_qpool_seq);
   _mesa_hash_table_u64_insert(dev->qpool_map, handle_val, qm);
   simple_mtx_unlock(&dev->state_mutex);

   *pQueryPool = (VkQueryPool)(uintptr_t)handle_val;
   return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_DestroyQueryPool(VkDevice _device, VkQueryPool queryPool,
                         const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (!queryPool)
      return;
   if (is_fake_qpool(queryPool)) {
      simple_mtx_lock(&dev->state_mutex);
      struct maleoon_qpool_meta *qm =
         _mesa_hash_table_u64_search(dev->qpool_map, (uint64_t)(uintptr_t)queryPool);
      if (qm) {
         _mesa_hash_table_u64_remove(dev->qpool_map, (uint64_t)(uintptr_t)queryPool);
         free(qm->written);
         free(qm->generated);
         free(qm);
      }
      simple_mtx_unlock(&dev->state_mutex);
      return;
   }
   dev->dispatch_table.DestroyQueryPool(dev->dispatch_handle, queryPool, NULL);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_ResetQueryPool(VkDevice _device, VkQueryPool queryPool,
                       uint32_t firstQuery, uint32_t queryCount)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (is_fake_qpool(queryPool)) {
      simple_mtx_lock(&dev->state_mutex);
      struct maleoon_qpool_meta *qm =
         _mesa_hash_table_u64_search(dev->qpool_map, (uint64_t)(uintptr_t)queryPool);
      if (qm) {
         for (uint32_t i = 0; i < queryCount && firstQuery + i < qm->count; i++) {
            qm->written[firstQuery + i] = 0;
            qm->generated[firstQuery + i] = 0;
         }
      }
      simple_mtx_unlock(&dev->state_mutex);
      return;
   }
   if (dev->dispatch_table.ResetQueryPool)
      dev->dispatch_table.ResetQueryPool(dev->dispatch_handle, queryPool, firstQuery, queryCount);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdResetQueryPool(VkCommandBuffer commandBuffer, VkQueryPool queryPool,
                          uint32_t firstQuery, uint32_t queryCount)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   if (is_fake_qpool(queryPool)) {
      maleoon_ResetQueryPool(maleoon_device_to_handle(cb->device), queryPool, firstQuery, queryCount);
      return;
   }
   cb->device->dispatch_table.CmdResetQueryPool(cb->dispatch_handle, queryPool, firstQuery, queryCount);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBeginQuery(VkCommandBuffer commandBuffer, VkQueryPool queryPool,
                      uint32_t query, VkQueryControlFlags flags)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   if (is_fake_qpool(queryPool)) {
      cb->active_xfb_qpool = queryPool;
      cb->active_xfb_query = query;
      cb->xfb_query_active = true;
      return;
   }
   cb->device->dispatch_table.CmdBeginQuery(cb->dispatch_handle, queryPool, query, flags);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdEndQuery(VkCommandBuffer commandBuffer, VkQueryPool queryPool, uint32_t query)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   if (is_fake_qpool(queryPool)) {
      cb->xfb_query_active = false;
      return;
   }
   cb->device->dispatch_table.CmdEndQuery(cb->dispatch_handle, queryPool, query);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdBeginQueryIndexedEXT(VkCommandBuffer commandBuffer, VkQueryPool queryPool,
                                uint32_t query, VkQueryControlFlags flags, uint32_t index)
{
   (void)index;
   maleoon_CmdBeginQuery(commandBuffer, queryPool, query, flags);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdEndQueryIndexedEXT(VkCommandBuffer commandBuffer, VkQueryPool queryPool,
                              uint32_t query, uint32_t index)
{
   (void)index;
   maleoon_CmdEndQuery(commandBuffer, queryPool, query);
}

static size_t
pack_fake_query_results(const struct maleoon_qpool_meta *qm, uint32_t firstQuery,
                        uint32_t queryCount, void *pData, VkDeviceSize stride,
                        VkQueryResultFlags flags)
{
   bool is64 = (flags & VK_QUERY_RESULT_64_BIT) != 0;
   bool avail = (flags & VK_QUERY_RESULT_WITH_AVAILABILITY_BIT) != 0;
   bool two_vals = (qm->type == VK_QUERY_TYPE_TRANSFORM_FEEDBACK_STREAM_EXT);
   size_t elem_sz = is64 ? 8 : 4;
   size_t nvals = (two_vals ? 2 : 1) + (avail ? 1 : 0);
   size_t eff_stride = stride ? (size_t)stride : (nvals * elem_sz);

   for (uint32_t i = 0; i < queryCount && firstQuery + i < qm->count; i++) {
      uint8_t *dst = (uint8_t *)pData + (size_t)i * eff_stride;
      uint64_t vals[3] = {
         qm->written[firstQuery + i],
         two_vals ? qm->generated[firstQuery + i] : 1,
         1,
      };
      for (size_t k = 0; k < nvals; k++) {
         if (is64)
            ((uint64_t *)dst)[k] = vals[k];
         else
            ((uint32_t *)dst)[k] = (uint32_t)vals[k];
      }
   }
   return queryCount * eff_stride;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_GetQueryPoolResults(VkDevice _device, VkQueryPool queryPool,
                            uint32_t firstQuery, uint32_t queryCount,
                            size_t dataSize, void *pData, VkDeviceSize stride,
                            VkQueryResultFlags flags)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (is_fake_qpool(queryPool)) {
      simple_mtx_lock(&dev->state_mutex);
      struct maleoon_qpool_meta *qm =
         _mesa_hash_table_u64_search(dev->qpool_map, (uint64_t)(uintptr_t)queryPool);
      if (qm && pData)
         pack_fake_query_results(qm, firstQuery, queryCount, pData, stride, flags);
      simple_mtx_unlock(&dev->state_mutex);
      return VK_SUCCESS;
   }
   return dev->dispatch_table.GetQueryPoolResults(dev->dispatch_handle, queryPool,
                                                  firstQuery, queryCount, dataSize,
                                                  pData, stride, flags);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdCopyQueryPoolResults(VkCommandBuffer commandBuffer, VkQueryPool queryPool,
                                uint32_t firstQuery, uint32_t queryCount,
                                VkBuffer dstBuffer, VkDeviceSize dstOffset,
                                VkDeviceSize stride, VkQueryResultFlags flags)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   struct maleoon_device *dev = cb->device;
   if (is_fake_qpool(queryPool)) {
      uint8_t tmp[1024];
      size_t nbytes = 0;
      simple_mtx_lock(&dev->state_mutex);
      struct maleoon_qpool_meta *qm =
         _mesa_hash_table_u64_search(dev->qpool_map, (uint64_t)(uintptr_t)queryPool);
      if (qm && queryCount <= 32)
         nbytes = pack_fake_query_results(qm, firstQuery, queryCount, tmp, stride, flags);
      simple_mtx_unlock(&dev->state_mutex);
      if (nbytes > 0 && nbytes <= sizeof(tmp) && !cb->in_render_pass) {
         dev->dispatch_table.CmdUpdateBuffer(cb->dispatch_handle, dstBuffer, dstOffset,
                                             (VkDeviceSize)((nbytes + 3) & ~3u), tmp);
      }
      return;
   }
   dev->dispatch_table.CmdCopyQueryPoolResults(cb->dispatch_handle, queryPool,
                                               firstQuery, queryCount, dstBuffer,
                                               dstOffset, stride, flags);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdSetRenderingAttachmentLocations(VkCommandBuffer commandBuffer,
                                           const VkRenderingAttachmentLocationInfo *pLocationInfo)
{
   (void)commandBuffer;
   (void)pLocationInfo;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdSetRenderingInputAttachmentIndices(VkCommandBuffer commandBuffer,
                                              const VkRenderingInputAttachmentIndexInfo *pInputAttachmentIndexInfo)
{
   (void)commandBuffer;
   (void)pInputAttachmentIndexInfo;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetRenderingAreaGranularity(VkDevice _device,
                                    const VkRenderingAreaInfo *pRenderingAreaInfo,
                                    VkExtent2D *pGranularity)
{
   pGranularity->width = 1;
   pGranularity->height = 1;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetImageSubresourceLayout2(VkDevice _device, VkImage image,
                                   const VkImageSubresource2 *pSubresource,
                                   VkSubresourceLayout2 *pLayout)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   dev->dispatch_table.GetImageSubresourceLayout(
      dev->dispatch_handle, image, &pSubresource->imageSubresource,
      &pLayout->subresourceLayout);
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateRenderPass(VkDevice _device,
                         const VkRenderPassCreateInfo *pCreateInfo,
                         const VkAllocationCallbacks *pAllocator,
                         VkRenderPass *pRenderPass)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   bool need = false;
   for (uint32_t i = 0; i < pCreateInfo->attachmentCount; i++) {
      const VkAttachmentDescription *a = &pCreateInfo->pAttachments[i];
      if (a->loadOp == VK_ATTACHMENT_LOAD_OP_NONE ||
          a->storeOp == VK_ATTACHMENT_STORE_OP_NONE ||
          a->stencilLoadOp == VK_ATTACHMENT_LOAD_OP_NONE ||
          a->stencilStoreOp == VK_ATTACHMENT_STORE_OP_NONE ||
          a->initialLayout == VK_IMAGE_LAYOUT_ATTACHMENT_FEEDBACK_LOOP_OPTIMAL_EXT ||
          a->finalLayout == VK_IMAGE_LAYOUT_ATTACHMENT_FEEDBACK_LOOP_OPTIMAL_EXT) {
         need = true;
         break;
      }
   }
   if (!need)
      return dev->dispatch_table.CreateRenderPass(dev->dispatch_handle, pCreateInfo, NULL, pRenderPass);

   uint32_t cnt = pCreateInfo->attachmentCount;
   VkAttachmentDescription stack_atts[16];
   VkAttachmentDescription *atts = cnt <= 16 ? stack_atts : calloc(cnt, sizeof(*atts));
   if (!atts)
      return VK_ERROR_OUT_OF_HOST_MEMORY;
   memcpy(atts, pCreateInfo->pAttachments, cnt * sizeof(*atts));
   for (uint32_t i = 0; i < cnt; i++) {
      atts[i].loadOp = maleoon_sanitize_load_op(atts[i].loadOp);
      atts[i].storeOp = maleoon_sanitize_store_op(atts[i].storeOp);
      atts[i].stencilLoadOp = maleoon_sanitize_load_op(atts[i].stencilLoadOp);
      atts[i].stencilStoreOp = maleoon_sanitize_store_op(atts[i].stencilStoreOp);
      atts[i].initialLayout = maleoon_sanitize_image_layout(atts[i].initialLayout);
      atts[i].finalLayout = maleoon_sanitize_image_layout(atts[i].finalLayout);
   }
   VkRenderPassCreateInfo ci = *pCreateInfo;
   ci.pAttachments = atts;
   VkResult r = dev->dispatch_table.CreateRenderPass(dev->dispatch_handle, &ci, NULL, pRenderPass);
   if (atts != stack_atts)
      free(atts);
   return r;
}

VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateRenderPass2(VkDevice _device,
                          const VkRenderPassCreateInfo2 *pCreateInfo,
                          const VkAllocationCallbacks *pAllocator,
                          VkRenderPass *pRenderPass)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   bool need = false;
   for (uint32_t i = 0; i < pCreateInfo->attachmentCount; i++) {
      const VkAttachmentDescription2 *a = &pCreateInfo->pAttachments[i];
      if (a->loadOp == VK_ATTACHMENT_LOAD_OP_NONE ||
          a->storeOp == VK_ATTACHMENT_STORE_OP_NONE ||
          a->stencilLoadOp == VK_ATTACHMENT_LOAD_OP_NONE ||
          a->stencilStoreOp == VK_ATTACHMENT_STORE_OP_NONE ||
          a->initialLayout == VK_IMAGE_LAYOUT_ATTACHMENT_FEEDBACK_LOOP_OPTIMAL_EXT ||
          a->finalLayout == VK_IMAGE_LAYOUT_ATTACHMENT_FEEDBACK_LOOP_OPTIMAL_EXT) {
         need = true;
         break;
      }
   }
   if (!need)
      return dev->dispatch_table.CreateRenderPass2(dev->dispatch_handle, pCreateInfo, NULL, pRenderPass);

   uint32_t cnt = pCreateInfo->attachmentCount;
   VkAttachmentDescription2 stack_atts[16];
   VkAttachmentDescription2 *atts = cnt <= 16 ? stack_atts : calloc(cnt, sizeof(*atts));
   if (!atts)
      return VK_ERROR_OUT_OF_HOST_MEMORY;
   memcpy(atts, pCreateInfo->pAttachments, cnt * sizeof(*atts));
   for (uint32_t i = 0; i < cnt; i++) {
      atts[i].loadOp = maleoon_sanitize_load_op(atts[i].loadOp);
      atts[i].storeOp = maleoon_sanitize_store_op(atts[i].storeOp);
      atts[i].stencilLoadOp = maleoon_sanitize_load_op(atts[i].stencilLoadOp);
      atts[i].stencilStoreOp = maleoon_sanitize_store_op(atts[i].stencilStoreOp);
      atts[i].initialLayout = maleoon_sanitize_image_layout(atts[i].initialLayout);
      atts[i].finalLayout = maleoon_sanitize_image_layout(atts[i].finalLayout);
   }
   VkRenderPassCreateInfo2 ci = *pCreateInfo;
   ci.pAttachments = atts;
   VkResult r = dev->dispatch_table.CreateRenderPass2(dev->dispatch_handle, &ci, NULL, pRenderPass);
   if (atts != stack_atts)
      free(atts);
   return r;
}

VKAPI_ATTR void VKAPI_CALL
maleoon_GetDeviceImageSubresourceLayout(VkDevice _device,
                                        const VkDeviceImageSubresourceInfo *pInfo,
                                        VkSubresourceLayout2 *pLayout)
{
   memset(&pLayout->subresourceLayout, 0, sizeof(pLayout->subresourceLayout));
   if (!pInfo || !pInfo->pCreateInfo || !pInfo->pSubresource)
      return;
   VkImage img = VK_NULL_HANDLE;
   if (maleoon_CreateImage(_device, pInfo->pCreateInfo, NULL, &img) != VK_SUCCESS)
      return;
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   dev->dispatch_table.GetImageSubresourceLayout(
      dev->dispatch_handle, img, &pInfo->pSubresource->imageSubresource,
      &pLayout->subresourceLayout);
   maleoon_DestroyImage(_device, img, NULL);
}

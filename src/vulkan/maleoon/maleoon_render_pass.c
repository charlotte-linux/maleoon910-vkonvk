/*
 * Copyright © 2026 charlotte-linux / maleoon910-vkonvk contributors
 * SPDX-License-Identifier: MIT
 */

#include "maleoon_private.h"
#include "maleoon_entrypoints.h"

/* ---------------- Dynamic Rendering <-> VkRenderPass translation ---------------- */
VkRenderPass
maleoon_get_or_create_rp(struct maleoon_device *dev, const struct maleoon_rp_key *k)
{
   simple_mtx_lock(&dev->state_mutex);
   for (uint32_t i = 0; i < dev->n_rps; i++) {
      if (memcmp(&dev->rps[i].key, k, sizeof(*k)) == 0) {
         VkRenderPass rp = dev->rps[i].rp;
         simple_mtx_unlock(&dev->state_mutex);
         return rp;
      }
   }
   simple_mtx_unlock(&dev->state_mutex);

   VkAttachmentDescription atts[17];
   VkAttachmentReference crefs[8];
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
      } else {
         VkImageLayout lay = k->c_lay[i] ? k->c_lay[i] : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
         atts[n_att] = (VkAttachmentDescription){
            .format = k->c_fmt[i],
            .samples = k->c_samp[i] ? k->c_samp[i] : VK_SAMPLE_COUNT_1_BIT,
            .loadOp = k->c_load[i],
            .storeOp = k->c_store[i],
            .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
            .initialLayout = lay,
            .finalLayout = lay,
         };
         crefs[i].attachment = n_att;
         crefs[i].layout = lay;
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
         .loadOp = k->d_load,
         .storeOp = k->d_store,
         .stencilLoadOp = k->s_load,
         .stencilStoreOp = k->s_store,
         .initialLayout = dlay,
         .finalLayout = dlay,
      };
      dsref.attachment = n_att;
      dsref.layout = dlay;
      n_att++;
   }

   VkSubpassDescription sp = {
      .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
      .colorAttachmentCount = k->n_color,
      .pColorAttachments = k->n_color ? crefs : NULL,
      .pResolveAttachments = any_resolve ? rrefs : NULL,
      .pDepthStencilAttachment = has_ds ? &dsref : NULL,
   };
   VkRenderPassCreateInfo rpci = {
      .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
      .attachmentCount = n_att,
      .pAttachments = n_att ? atts : NULL,
      .subpassCount = 1,
      .pSubpasses = &sp,
   };

   VkRenderPass rp = VK_NULL_HANDLE;
   VkResult r = dev->dispatch_table.CreateRenderPass(dev->dispatch_handle, &rpci, NULL, &rp);
   if (r != VK_SUCCESS) {
      MLOG("CreateRenderPass failed: %d (n_att=%u)", r, n_att);
      return VK_NULL_HANDLE;
   }

   simple_mtx_lock(&dev->state_mutex);
   if (dev->n_rps < MALEOON_MAX_RPS) {
      dev->rps[dev->n_rps].key = *k;
      dev->rps[dev->n_rps].rp = rp;
      dev->n_rps++;
   }
   simple_mtx_unlock(&dev->state_mutex);
   return rp;
}

VkFramebuffer
maleoon_get_or_create_fb(struct maleoon_device *dev, VkRenderPass rp,
                         uint32_t n_att, const VkImageView *views,
                         uint32_t w, uint32_t h, uint32_t layers)
{
   simple_mtx_lock(&dev->state_mutex);
   for (uint32_t i = 0; i < dev->n_fbs; i++) {
      struct maleoon_fb_entry *e = &dev->fbs[i];
      if (e->rp == rp && e->n_att == n_att && e->width == w &&
          e->height == h && e->layers == layers &&
          memcmp(e->views, views, n_att * sizeof(VkImageView)) == 0) {
         VkFramebuffer fb = e->fb;
         simple_mtx_unlock(&dev->state_mutex);
         return fb;
      }
   }
   simple_mtx_unlock(&dev->state_mutex);

   VkFramebufferCreateInfo fbci = {
      .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
      .renderPass = rp,
      .attachmentCount = n_att,
      .pAttachments = n_att ? views : NULL,
      .width = w ? w : 1,
      .height = h ? h : 1,
      .layers = layers ? layers : 1,
   };

   VkFramebuffer fb = VK_NULL_HANDLE;
   VkResult r = dev->dispatch_table.CreateFramebuffer(dev->dispatch_handle, &fbci, NULL, &fb);
   if (r != VK_SUCCESS) {
      MLOG("CreateFramebuffer failed: %d (%ux%u n_att=%u)", r, w, h, n_att);
      return VK_NULL_HANDLE;
   }

   simple_mtx_lock(&dev->state_mutex);
   if (dev->n_fbs == MALEOON_MAX_FBS) {
      if (dev->fbs[0].fb)
         dev->dispatch_table.DestroyFramebuffer(dev->dispatch_handle, dev->fbs[0].fb, NULL);
      memmove(&dev->fbs[0], &dev->fbs[1], (MALEOON_MAX_FBS - 1) * sizeof(dev->fbs[0]));
      dev->n_fbs--;
   }
   struct maleoon_fb_entry *e = &dev->fbs[dev->n_fbs++];
   e->rp = rp;
   e->n_att = n_att;
   e->width = w;
   e->height = h;
   e->layers = layers;
   e->fb = fb;
   memcpy(e->views, views, n_att * sizeof(VkImageView));
   simple_mtx_unlock(&dev->state_mutex);
   return fb;
}

bool
maleoon_lookup_view(struct maleoon_device *dev, VkImageView view,
                    struct maleoon_view_meta *out)
{
   simple_mtx_lock(&dev->state_mutex);
   for (int i = 0; i < MALEOON_MAX_VIEWS; i++) {
      if (dev->views[i].view == view) {
         *out = dev->views[i];
         simple_mtx_unlock(&dev->state_mutex);
         return true;
      }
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

   struct maleoon_rp_key k = {0};
   VkImageView views[17] = {0};
   VkClearValue clears[17] = {0};
   uint32_t n_att = 0;
   uint32_t fb_w = (uint32_t)(pRenderingInfo->renderArea.offset.x +
                              (int32_t)pRenderingInfo->renderArea.extent.width);
   uint32_t fb_h = (uint32_t)(pRenderingInfo->renderArea.offset.y +
                              (int32_t)pRenderingInfo->renderArea.extent.height);

   k.n_color = pRenderingInfo->colorAttachmentCount > 8 ? 8 : pRenderingInfo->colorAttachmentCount;
   for (uint32_t i = 0; i < k.n_color; i++) {
      const VkRenderingAttachmentInfo *a = &pRenderingInfo->pColorAttachments[i];
      if (!a->imageView) {
         k.c_fmt[i] = VK_FORMAT_UNDEFINED;
         continue;
      }
      struct maleoon_view_meta vm = {0};
      if (!maleoon_lookup_view(dev, a->imageView, &vm)) {
         vm.format = VK_FORMAT_R8G8B8A8_UNORM;
         vm.samples = VK_SAMPLE_COUNT_1_BIT;
         vm.width = fb_w;
         vm.height = fb_h;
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

      if (a->resolveMode != VK_RESOLVE_MODE_NONE && a->resolveImageView != VK_NULL_HANDLE) {
         k.c_has_resolve[i] = 1;
         views[n_att] = a->resolveImageView;
         n_att++;
      }
   }

   const VkRenderingAttachmentInfo *da = pRenderingInfo->pDepthAttachment;
   const VkRenderingAttachmentInfo *sa = pRenderingInfo->pStencilAttachment;
   if ((da && da->imageView) || (sa && sa->imageView)) {
      VkImageView dv = (da && da->imageView) ? da->imageView : sa->imageView;
      struct maleoon_view_meta vm = {0};
      if (!maleoon_lookup_view(dev, dv, &vm)) {
         vm.format = VK_FORMAT_D24_UNORM_S8_UINT;
         vm.samples = VK_SAMPLE_COUNT_1_BIT;
         vm.width = fb_w;
         vm.height = fb_h;
      }
      k.ds_fmt = vm.format;
      k.ds_samp = vm.samples;
      k.d_load = (da && da->imageView) ? da->loadOp : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
      k.d_store = (da && da->imageView) ? da->storeOp : VK_ATTACHMENT_STORE_OP_DONT_CARE;
      k.s_load = (sa && sa->imageView) ? sa->loadOp : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
      k.s_store = (sa && sa->imageView) ? sa->storeOp : VK_ATTACHMENT_STORE_OP_DONT_CARE;
      k.ds_lay = (da && da->imageView) ? da->imageLayout : sa->imageLayout;
      views[n_att] = dv;
      clears[n_att].depthStencil.depth = (da && da->imageView) ? da->clearValue.depthStencil.depth : 1.0f;
      clears[n_att].depthStencil.stencil = (sa && sa->imageView) ? sa->clearValue.depthStencil.stencil : 0;
      if (vm.width > fb_w) fb_w = vm.width;
      if (vm.height > fb_h) fb_h = vm.height;
      n_att++;
   }

   VkRenderPass rp = maleoon_get_or_create_rp(dev, &k);
   if (!rp)
      return;
   VkFramebuffer fb = maleoon_get_or_create_fb(dev, rp, n_att, views, fb_w, fb_h,
                                               pRenderingInfo->layerCount ? pRenderingInfo->layerCount : 1);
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
   dev->dispatch_table.CmdBeginRenderPass(cb->dispatch_handle, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
}

VKAPI_ATTR void VKAPI_CALL
maleoon_CmdEndRendering(VkCommandBuffer commandBuffer)
{
   VK_FROM_HANDLE(maleoon_cmd_buffer, cb, commandBuffer);
   cb->device->dispatch_table.CmdEndRenderPass(cb->dispatch_handle);
}

/* ---------------- Shader Module & Pipelines (Index 0 strip + maintenance5 inline shaders) ---------------- */
VKAPI_ATTR VkResult VKAPI_CALL
maleoon_CreateShaderModule(VkDevice _device,
                           const VkShaderModuleCreateInfo *pCreateInfo,
                           const VkAllocationCallbacks *pAllocator,
                           VkShaderModule *pShaderModule)
{
   VK_FROM_HANDLE(maleoon_device, dev, _device);
   if (pCreateInfo && pCreateInfo->pCode && pCreateInfo->codeSize >= 20) {
      size_t nw = pCreateInfo->codeSize / 4;
      /* Check if shader has OpDecorate <id> Index 0 (dec=32, dualSrcBlend-only) */
      bool has_index0 = false;
      for (size_t i = 5; i < nw; ) {
         uint32_t wc = pCreateInfo->pCode[i] >> 16;
         uint32_t op = pCreateInfo->pCode[i] & 0xffffu;
         if (wc == 0 || i + wc > nw) break;
         if (op == 71 && wc == 4 && pCreateInfo->pCode[i + 2] == 32 && pCreateInfo->pCode[i + 3] == 0) {
            has_index0 = true;
            break;
         }
         i += wc;
      }
      if (has_index0) {
         uint32_t *buf = malloc(nw * sizeof(uint32_t));
         if (buf) {
            size_t o = 0;
            for (size_t k = 0; k < 5; k++) buf[o++] = pCreateInfo->pCode[k];
            for (size_t i = 5; i < nw; ) {
               uint32_t wc = pCreateInfo->pCode[i] >> 16;
               uint32_t op = pCreateInfo->pCode[i] & 0xffffu;
               if (wc == 0 || i + wc > nw) break;
               if (op == 71 && wc == 4 && pCreateInfo->pCode[i + 2] == 32 && pCreateInfo->pCode[i + 3] == 0) {
                  i += wc;
                  continue;
               }
               memcpy(&buf[o], &pCreateInfo->pCode[i], wc * sizeof(uint32_t));
               o += wc;
               i += wc;
            }
            VkShaderModuleCreateInfo ci = *pCreateInfo;
            ci.codeSize = o * 4;
            ci.pCode = buf;
            VkResult r = dev->dispatch_table.CreateShaderModule(dev->dispatch_handle, &ci, NULL, pShaderModule);
            free(buf);
            return r;
         }
      }
   }
   return dev->dispatch_table.CreateShaderModule(dev->dispatch_handle, pCreateInfo, NULL, pShaderModule);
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
   VkPipelineShaderStageCreateInfo **stage_arrs = calloc(createInfoCount, sizeof(void *));
   VkShaderModule temp_mods[64];
   int n_temp_mods = 0;

   for (uint32_t i = 0; i < createInfoCount; i++) {
      cis[i] = pCreateInfos[i];
      const VkPipelineRenderingCreateInfo *pri = NULL;
      for (const VkBaseInStructure *n = (const VkBaseInStructure *)cis[i].pNext; n; n = n->pNext) {
         if (n->sType == VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO)
            pri = (const VkPipelineRenderingCreateInfo *)n;
         else if (n->sType == VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO)
            cis[i].flags |= (VkPipelineCreateFlags)((const VkPipelineCreateFlags2CreateInfo *)n)->flags;
      }

      if (cis[i].renderPass == VK_NULL_HANDLE && pri) {
         struct maleoon_rp_key k = {0};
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

      /* Strip emulated pNext nodes at head */
      const VkBaseInStructure *pn = cis[i].pNext;
      while (pn && (pn->sType == VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO ||
                    pn->sType == VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO))
         pn = pn->pNext;
      cis[i].pNext = pn;

      /* Strip emulated VK_EXT_provoking_vertex state from pRasterizationState->pNext */
      if (cis[i].pRasterizationState && cis[i].pRasterizationState->pNext) {
         rast_copies[i] = *cis[i].pRasterizationState;
         const VkBaseInStructure *rpn = rast_copies[i].pNext;
         while (rpn && rpn->sType == VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_PROVOKING_VERTEX_STATE_CREATE_INFO_EXT)
            rpn = rpn->pNext;
         rast_copies[i].pNext = rpn;
         cis[i].pRasterizationState = &rast_copies[i];
      }

      if (cis[i].stageCount && cis[i].pStages) {
         stage_arrs[i] = calloc(cis[i].stageCount, sizeof(VkPipelineShaderStageCreateInfo));
         memcpy(stage_arrs[i], cis[i].pStages,
                cis[i].stageCount * sizeof(VkPipelineShaderStageCreateInfo));
         for (uint32_t s = 0; s < cis[i].stageCount; s++) {
            VkShaderModule m = materialize_inline_shader(_device, &stage_arrs[i][s]);
            if (m && n_temp_mods < 64)
               temp_mods[n_temp_mods++] = m;
         }
         cis[i].pStages = stage_arrs[i];
      }
   }

   VkResult r = dev->dispatch_table.CreateGraphicsPipelines(
      dev->dispatch_handle, pipelineCache, createInfoCount, cis, NULL, pPipelines);

   for (int i = 0; i < n_temp_mods; i++)
      dev->dispatch_table.DestroyShaderModule(dev->dispatch_handle, temp_mods[i], NULL);
   for (uint32_t i = 0; i < createInfoCount; i++)
      free(stage_arrs[i]);
   free(stage_arrs);
   free(rast_copies);
   free(cis);
   return r;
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
   maleoon_CmdBindVertexBuffers(commandBuffer, firstBinding, bindingCount, pBuffers, pOffsets);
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

VKAPI_ATTR void VKAPI_CALL
maleoon_GetDeviceImageSubresourceLayout(VkDevice _device,
                                        const VkDeviceImageSubresourceInfo *pInfo,
                                        VkSubresourceLayout2 *pLayout)
{
   memset(&pLayout->subresourceLayout, 0, sizeof(pLayout->subresourceLayout));
}

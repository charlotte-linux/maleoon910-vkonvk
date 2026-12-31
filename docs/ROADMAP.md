# maleoon910-vkonvk 实施路线图（路线 A / 精简版 v2）

> 基于 Phase 0 实机门控（`8a7d69b`）与 `libhvgr.so` 全量 Vulkan 1.2 特性/限制审计修订。

## 1. 架构决策与关键减法

1. **路线 A（Mesa 26.3 `src/vulkan/wrapper` 改制单文件 ICD，零 LLVM / 零 `mesa_clc`）**
   - 直接借鉴社区开源项目 **`leegao/bionic-vulkan-wrapper`** 与 **`xMeM/mesa`**（MIT 协议）的 `src/vulkan/wrapper` 架构（`wrapper_trampolines_gen.py` 自动跳板 + `vk_runtime` + 上游 `src/vulkan/wsi/`）。
   - 仅编译 `-Dvulkan-drivers=maleoon -Dgallium-drivers= -Dllvm=disabled`，在 8 GiB RAM 本机即可几分钟完成编译；不替换系统自带的发行版 Mesa EGL/GBM/Zink。
2. **砍掉 `SPIR-V -> NIR -> SPIR-V` 通用编译主路径**
   - Mesa 上游无通用 Vulkan `nir_to_spirv`（仅 Zink 内部私有 Gallium NIR→SPIR-V），且 Phase 0 已证实 **仅靠 `cmpbe` 垫片设置 FS Pass 8 `OPTIMIZATION_LEVEL=1`** 即可让 Zink 原始 SPIR-V 100/100 通过。
   - 99% 常规着色器零拷贝直通；仅对少数需模拟的特性使用系统 **`SPIRV-Tools`** 做定点 SPIR-V 字节码改写（参考 Google ANGLE `spv_utils.cpp`）。
3. **砍掉 `libpoly` + `mesa_clc`**
   - Phase 0 已实机验证 `libhvgr.so` 原生 `geometryShader` 正确且零崩溃，且 `tessellationShader = TRUE`（由 Phase 0.5 实机复核），无需引入重型 `libpoly`。
4. **务实分层目标**
   - 鉴于硬件实测上限 `maxComputeWorkGroupInvocations = 512`、`maxViewports = 1`、`shaderFloat64 = FALSE`，核心里程碑聚焦 **「完整 OpenGL ES 3.2 + 桌面 OpenGL 3.3 Core + Vulkan 1.3 + BC1–BC7 压缩纹理」**，覆盖 99% 现代 Linux 桌面与主力应用（KWin 6、Firefox、Chromium、GTK4、Qt6、OBS、Blender、Godot、Xwayland Glamor、Flatpak）。

## 2. `libhvgr.so` 实测能力与核心缺口

- **原生已支持（零代码透传）**：`VK_KHR_synchronization2`、`VK_KHR_timeline_semaphore`、`VK_KHR_imageless_framebuffer`、`VK_KHR_create_renderpass2`、`VK_KHR_buffer_device_address`、`VK_EXT_descriptor_indexing`、`VK_EXT_scalar_block_layout`、`VK_KHR_draw_indirect_count`、`VK_KHR_spirv_1_4`、`geometryShader`、`tessellationShader`、`independentBlend`、`timestampComputeAndGraphics = 1`、`strictLines = 1`、`maxColorAttachments = 8`、`maxPerStageDescriptorInputAttachments = 8`、`maxPushConstantsSize = 256`、`maxBoundDescriptorSets = 6`。
- **必须注意的硬件边界**：
  - `vertexPipelineStoresAndAtomics = FALSE`（**Phase 0.5 已实测确认**：Maleoon 910 硬件原生支持 VS 内通过 `PhysicalStorageBuffer` BDA 与 SSBO 精确写出内存，无需 Compute 旁路！）；
  - `maxBoundDescriptorSets = 6`（驱动内部模拟不额外占用 Descriptor Set，统一使用 BDA + Push Constants，且 PushConstant 指针结构无需 `shaderInt64`）。
- **核心缺口清单**：
  1. WSI（用 Mesa 上游 `src/vulkan/wsi/` 绕开华为坏 WSI、解锁 Kopper）
  2. DMA-BUF / Modifier / DRM 选卡 + Dynamic Rendering + `robustness2` + `maintenance5`（直接迁入已有 `phase0/vk_layer_maleoon_zink.c` 并对接 `HVGR_IOCTL_EXPORT_CQ_SYNC_FD`）
  3. **`VK_EXT_transform_feedback`**（VS-BDA 直写，无需 Compute 旁路）+ **`VK_EXT_vertex_attribute_divisor`**（VS-BDA 顶点拉取，解锁 GLES 3.0–3.2 与 GL 3.0+）
  4. **`dualSrcBlend`** + **`logicOp`**（基于 TBDR `subpassInput` 解锁 GL 3.3 Core）+ `VK_EXT_line_rasterization` / `VK_EXT_custom_border_color`
  5. **`textureCompressionBC`**（直接移植 `leegao/bionic-vulkan-wrapper` 的 GPU Compute BC1–BC7 解码着色器）

## 3. 分阶段实施计划（3–5 周）

- **Phase 0（✅ 完成）**：BiSheng 驯服、87 项选项映射、100/100 批量回归、直连 Vulkan GS 与 80k-word 超大着色器压测（见 `docs/PHASE0-REPORT.md`）。
- **Phase 0.5（✅ 完成）**：实机验证 `tess_tri_subdiv`（TCS+TES 逐位一致）、`vs_bda_load`（零 VBO/零 `Int64` 顶点拉取逐位一致）、`vs_bda_store` & `vs_ssbo_store`（VS 直写内存精确通过），全部 4/4 PASS（见 `phase0/test_vk_tess_vsstore.c` 与 `docs/PHASE0-REPORT.md`）。
- **Phase 1（✅ 完成）**：基于 Mesa 26.3.2 搭建 `src/vulkan/maleoon` 单文件 ICD（零 LLVM，2.77 MiB），接入上游 `vk_wsi`（Wayland 原生 `vkcube` 与 Kopper `es2gears_wayland` 贯通）、内建 FS Pass 8 `-O1` 自动驯服、迁入 DMA-BUF / Dynamic Rendering / `robustness2` / `maintenance4,5` / `copy_commands2` / `provoking_vertex`，全量 7 组回归 100% 通过（见 `docs/PHASE1-REPORT.md`）。
- **Phase 2（✅ 完成）**：内置纯 C 10 段 SPIR-V 二进制变换器（`maleoon_spirv.c`），完整实现 `VK_EXT_vertex_attribute_divisor`、`VK_EXT_transform_feedback`（VS-BDA + 零写掩码保活）、Pass A `gl_PerVertex` 包装与标量 `Position` 合并、TBDR `subpassLoad` `dualSrcBlend`/`logicOp`、`KHR_dynamic_rendering_local_read`、原生 1024 线程 Compute 与轻扩展，正式解锁 **OpenGL ES 3.2 + 桌面 OpenGL 4.0 Core/Compat**（超额达成 GL 3.3 Core 目标，0 条 Zink 基础告警，8/8 Phase 2 套件 + 全量 8 组回归全绿，见 `docs/PHASE2-REPORT.md`）。
- **Phase 3（✅ 完成）**：实现 GPU Compute BC1–BC7 全 16 格式纹理解码（`maleoon_bc.c` + `shaders/bc*.comp`，`test_vk_bc` 17/17 PASS）、发掘并启用 `libhvgr.so` 原生硬件 EDS1/EDS2、正式升级 **Vulkan 1.3 (`1.3.250`)** + SPIR-V 1.6→1.4 降级、修复 WSI `SYNC_FD` 兼容、配合 `kirin9000c-hvgr-dkms` `8306a89` 死锁修复通过 `glmark2` 27/27 + `vkmark` 6/6（Score 746）与 1,200+ 着色器压测，并交付无侵入系统安装脚本与 RPM spec（见 `docs/PHASE3-REPORT.md`）。

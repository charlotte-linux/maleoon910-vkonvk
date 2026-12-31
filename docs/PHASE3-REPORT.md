# Phase 3 阶段性成果报告：Vulkan 1.3、硬件 EDS1/EDS2、GPU Compute BC1–BC7 与真实桌面/3D 验证

> 测试硬件：HUAWEI QingYun W515x-B016（Kirin 9000C / HiSilicon Maleoon 910 `hvgr_v200`），Linux `6.18.68-kirin9000c-lts`（配套 `kirin9000c-hvgr-dkms` `8306a89` 死锁修复内核模块），Fedora 45 aarch64，Mesa 26.3.2。

---

## 1. Phase 3 核心突破总览

Phase 3 在 Phase 2（OpenGL ES 3.2 + OpenGL 4.0 Core）基础上，完成了面向真实桌面、浏览器与现代 3D/游戏工作负载的最后 4 块关键拼图：

| 特性 / 里程碑 | 实现方式 | 实机验证结果 |
|---|---|---|
| **GPU Compute BC1–BC7 硬解**（`textureCompressionBC`） | 4 个 GLSL 450 Compute 着色器（7 条管线，构建期编成内嵌 SPIR-V，`GL_EXT_buffer_reference_uvec2` 零 `Int64` 依赖）+ 每 `(image, mip)` 缓存 `STORAGE_IMAGE` 描述符集，覆盖全部 **16 种 Vulkan BC 格式** | `test_vk_bc` **17/17 PASS**（误差 ≤ 0.0001），且 OpenGL 4.0 `glCompressedTexImage2D` 经 Zink 直走 GPU 硬解 |
| **原生硬件 EDS1 + EDS2**（`VK_EXT_extended_dynamic_state{,2}`） | 逆向符号审计发现 `libhvgr.so` 内部已编译完整硬件编码器（`GpuRsdSetCullModeEncode` / `DynamicState::BuildPsoForDraw`）并可通过 `vkGetDeviceProcAddr` 取得全部 15 个核心入口；经像素级硬件探针 5/5 实证可用后零开销直通暴露（同时保护 XFB 动态 `rasterizerDiscardEnable` 与动态 `topology` 计数） | 原生硬件探针 **5/5 PASS**，Zink 直接启用 EDS1/EDS2 动态状态降管线重编 |
| **Vulkan 1.3 正式升级**（`apiVersion = 1.3.250`） | 补齐 `VkPhysicalDeviceVulkan13Features/Properties`、`KHR_format_feature_flags2`、`EXT_private_data`、`EXT_pipeline_creation_cache_control`、`EXT_pipeline_creation_feedback`、`EXT_subgroup_size_control`、`EXT_texel_buffer_alignment`、`EXT_tooling_info`、`KHR_shader_non_semantic_info`；Pass 0 自动将 SPIR-V 1.5/1.6 降级到 1.4 并将 `OpTerminateInvocation`/`OpDemoteToHelperInvocation` 改写为 `OpKill` | `vulkaninfo` 报告 **Vulkan 1.3.250**（88 项设备扩展），Zink 识别为 `zink Vulkan 1.3(Maleoon 910 (vkonvk))` |
| **Wayland WSI `SYNC_FD` 兼容修复** | 捕获并修复 `vkmark [vertex]` 的 `MESA: failed to import sync file 'Invalid argument'`：当 `libhvgr.so` 对已触发信号量返回 `fd=-1` 或非 `sync_file` FD 时，`maleoon_GetSemaphoreFdKHR` 通过空闲 DMA-BUF `DMA_BUF_IOCTL_EXPORT_SYNC_FILE` 合成内核合法已触发 `sync_file` FD | `vkmark --winsys wayland` **6/6 PASS**（Score **746**，`cube` 达 **1,098 FPS**） |
| **伴生内核驱动 AB-BA 死锁根治** | 在 `kirin9000c-hvgr-dkms` 提交 `8306a89`（已推上游 `origin/main`），用 `sameva_ops_list` FIFO + `sameva_work` 彻底解耦 `mm->mmap_lock <-> area_mutex` 锁环并修复延迟释页 | 累计 **1,200+ 着色器**（含双进程并发无缓存压测）**0 死锁 / 0 D-state / 0 内存泄漏 / 0 `dmesg` 报错** |
| **系统级无侵入安装与 RPM 打包** | 新增 `scripts/install_system.sh`、`packaging/maleoon910-vkonvk.spec` 与 `maleoon-zink` 启动脚本，安装至独立目录 `/usr/lib64/maleoon910-vkonvk/`，不修改 `/usr/lib64/maleoon910/`、不分发闭源二进制 | ICD 体积 **3.02 MiB**，严格仅导出 3 个标准 ICD 符号，0 编译警告 |

---

## 2. 关键技术细节

### 2.1 GPU Compute BC1–BC7 解码器（`maleoon_bc.c` + `shaders/bc*.comp`）

- **16 种格式全覆盖与底层存储映射**：
  - `BC1_RGB` / `BC1_RGBA` / `BC2` / `BC3` / `BC7`（UNORM → `R8G8B8A8_UNORM`；SRGB → `R8G8B8A8_SRGB` + `MUTABLE_FORMAT | EXTENDED_USAGE` + `VkImageFormatListCreateInfo` + `R8G8B8A8_UNORM` 存储视图，采样阶段由 Maleoon 910 硬件纹理单元执行 sRGB-to-linear 转换与双线性滤波）。
  - `BC4_UNORM` / `BC4_SNORM` → `R8_UNORM` / `R8_SNORM`；`BC5_UNORM` / `BC5_SNORM` → `R8G8_UNORM` / `R8G8_SNORM`。
  - `BC6H_UFLOAT` / `BC6H_SFLOAT` → `R16G16B16A16_SFLOAT`（完整实现 Khronos Data Format Spec 1.3 全部 14 种模式、32 套 2-subset 分区表、delta 符号扩展、无/有符号反量化与 IEEE 754 binary16 输出）。
- **零描述符池抖动设计**：
  - 源 BC 缓冲直接通过 64 位 BDA（`GL_EXT_buffer_reference_uvec2`，无需 `shaderInt64`）经 Push Constants 传入，描述符集仅绑定目标 `(image, mip)` 的 `STORAGE_IMAGE`（`VK_IMAGE_VIEW_TYPE_2D_ARRAY`，同时兼容 2D / 2D Array / Cube / 3D `2D_ARRAY_COMPATIBLE`），按 `(image, mip)` 缓存在 `bc_img_meta` 上，销毁图像时自动归还，避免频繁分配与多帧描述符复用竞态。
  - 解码结束后自动恢复调用方此前绑定的 Compute 管线与描述符集状态。

### 2.2 Vulkan 1.3 与 SPIR-V 1.6 → 1.4 降级

- 升级 `apiVersion = 1.3.250` 后，Mesa Zink 会按 SPIR-V 1.6 规范把 GLSL `discard` 编译为 `OpTerminateInvocation`（opcode 4416），触发 BiSheng 后端崩溃（`LLVM ERROR: Cannot select: intrinsic %llvm.hivoyager.terminate`）。
- 在 `maleoon_spirv.c` Pass 0 中将 SPIR-V 1.5/1.6 头部版本降级为 `0x00010400`（SPIR-V 1.4），原地将 `OpTerminateInvocation`（4416）与 `OpDemoteToHelperInvocation`（238）改写为 `OpKill`（252），并剥离 `SPV_KHR_terminate_invocation` / `SPV_EXT_demote_to_helper_invocation` / `SPV_KHR_non_semantic_info` 扩展声明，彻底消除崩溃。

### 2.3 `libhvgr.so` 隐藏原生硬件 EDS1/EDS2 的发掘与 XFB 协同

- 硬件实测确认 `libhvgr.so` 通过 `vkGetDeviceProcAddr` 暴露全部 15 个 EDS1 + EDS2 核心动态状态命令（`CmdSetCullMode`、`CmdSetFrontFace`、`CmdSetPrimitiveTopology`、`CmdSetViewportWithCount`、`CmdSetScissorWithCount`、`CmdBindVertexBuffers2`、`CmdSetDepthTestEnable`、`CmdSetDepthWriteEnable`、`CmdSetDepthCompareOp`、`CmdSetDepthBoundsTestEnable`、`CmdSetStencilTestEnable`、`CmdSetStencilOp`、`CmdSetRasterizerDiscardEnable`、`CmdSetDepthBiasEnable`、`CmdSetPrimitiveRestartEnable`），且硬件实际生效（5/5 像素级验证通过）。
- 与 Phase 2 特性协同：
  - `maleoon_CmdBindVertexBuffers2` 在更新 `vbo_stride`/`vbo_has_dyn_stride` 后直接下发硬件 `CmdBindVertexBuffers2`；
  - `maleoon_CmdSetPrimitiveTopology` 实时同步动态图元拓扑给 XFB 图元计数；
  - `maleoon_CmdSetRasterizerDiscardEnable` 与 `maleoon_CmdBindPipeline` 联动：仅在绑定了 `has_xfb` 管线时把 `rasterizerDiscardEnable = VK_TRUE` 抑制为 `VK_FALSE`，避免 `libhvgr.so` 跳过 VS 执行，同时常规管线完全享受硬件动态丢弃。

---

## 3. 实机全量验证数据

### 3.1 `make test-icd-full`（9/9 全绿）

| 序号 | 套件 | 结果 | 备注 |
|---|---|---|---|
| 1/9 | `vulkaninfo --summary` | **PASS** | `apiVersion = 1.3.250`, 88 项设备扩展 |
| 2/9 | `test_varying_repro` | **5/5 PASS** | `zink Vulkan 1.3` |
| 3/9 | `test_shader_suite` | **10/10 PASS** | `max_err <= 1`（含 `05_discard` SPIR-V 1.6 降级） |
| 4/9 | `test_gs_probe` | **4/4 PASS** | Desktop GL 2.1 图元回归 |
| 5/9 | `test_vk_gs_large` | **14/14 PASS** | GS + 80k-word 超大 FS |
| 6/9 | `test_vk_tess_vsstore` | **4/4 PASS** | Tessellation + VS-BDA Load/Store |
| 7/9 | `test_phase2_features` | **8/8 PASS** | GLES 3.2 + GL 4.0 Core（含 EDS2 下 XFB/DualSrc/LogicOp） |
| 8/9 | `test_vk_bc` | **17/17 PASS** | 全部 16 种 BC1–BC7 格式 + mipmap + 2D 数组，`err <= 0.0001` |
| 9/9 | `test_batch_stress` | **100/100 PASS** | 全 10 族着色器零失败（冷编 `44.28s`，热缓 `~2.1s`） |

### 3.2 真实桌面 / 3D 基准测试（Wayland 原生呈现）

- **`eglinfo -p wayland -B`**：
  - OpenGL Core Profile：**4.0 (Core Profile) Mesa 26.3.2**（GLSL 4.00）
  - OpenGL Compatibility Profile：**4.0 (Compatibility Profile) Mesa 26.3.2**（GLSL 4.00）
  - OpenGL ES：**OpenGL ES 3.2 Mesa 26.3.2**（GLSL ES 3.20）
  - Renderer：`zink Vulkan 1.3(Maleoon 910 (vkonvk) (ARM_PROPRIETARY))`（0 条 Zink 基础特性告警）
- **`glmark2-wayland --validate`**（Desktop OpenGL 4.0 on Wayland Kopper）：**27/27 可校验场景 100% `Validation: Success`**。
- **`glmark2-es2-wayland`**（OpenGL ES 3.2 on Wayland Kopper，800×600，10 项核心场景）：
  - `build`: 153 FPS · `texture(mipmap)`: 144 FPS · `shading(phong)`: 134 FPS · `bump(high-poly)`: 128 FPS · `effect2d`: 161 FPS · `desktop(blur)`: 82 FPS · `shadow`: 157 FPS · `refract`: 141 FPS · `terrain`: 32 FPS · `jellyfish`: **381 FPS**（Score **150**）。
- **`vkmark --winsys wayland`**（原生 Vulkan 1.3）：
  - `vertex`: 531 FPS · `texture`: 785 FPS · `shading`: 908 FPS · `effect2d`: 479 FPS · `desktop`: 680 FPS · `cube`: **1,098 FPS**（Score **746**，6/6 PASS）。

---

## 4. 已知硬件边界说明

- **OpenGL 4.1–4.6 版本号门控**：当前已实际开放 **242 项 OpenGL Core 扩展**（含 `ARB_compute_shader`、`ARB_shader_storage_buffer_object`、`ARB_shader_image_load_store`、`ARB_direct_state_access`、`ARB_buffer_storage`、`ARB_clip_control`、`ARB_cull_distance`、`ARB_gl_spirv`、`ARB_indirect_parameters`、`ARB_texture_compression_bptc` 等绝大部分 GL 4.1–4.6 特性）。版本号停在 `4.0` 是因为 Maleoon 910 真实硬件上限为 `maxImageDimension2D = 8192`（GL 4.1 要求 16384）和 `maxViewports = 1`（GL 4.1 要求 `ARB_viewport_array >= 16`），我们选择如实上报硬件边界而不虚报；若个别应用仅检查版本号字符串，可按需配合 `MESA_GL_VERSION_OVERRIDE=4.5`。
- **Xwayland GLX**：在当前以原厂 EGL 启动的 Wayland 会话中，Xwayland 未启用 DRI3/Glamor；完整 Xwayland 硬件加速需在会话启动层将默认 EGL/Vulkan 切换至 `maleoon910-vkonvk` + Mesa Zink（可通过 `scripts/install_system.sh` 安装后按需测试）。

# Phase 2 阶段报告：SPIR-V 定点变换器与 OpenGL ES 3.2 / Desktop OpenGL 4.0 解锁

- **构建与测试平台**：HUAWEI QingYun W515x-B016（海思麒麟 9000C / Maleoon 910 `hvgr_v200`，7.2 GiB RAM + 8 GiB swap）
- **软件栈**：Linux `6.18.68-kirin9000c-lts` (aarch64)、Fedora 45、Mesa `26.3.2`、GCC `16.2.1`、Meson `1.12.1`、Ninja `1.13.2`、`mold 2.41.0`
- **交付产物**：单文件 Vulkan ICD `work/libvulkan_maleoon910.so`（代码+数据 **2.83 MiB**，0 编译告警，严格导出 3 个 ICD 入口，零 LLVM / 零 `mesa_clc` / 零 `libpoly`）+ [phase0/test_phase2_features.c](../phase0/test_phase2_features.c) 端到端一致性套件
- **阶段结论**：**Phase 2 全面完成并超额达成目标**——系统发行版原版 Mesa Zink 已在 Maleoon 910 真机上正式解锁 **OpenGL ES 3.2 (`GLSL ES 3.20`)** 与 **Desktop OpenGL 4.0 Core & Compatibility Profile (`GLSL 4.00`)**（超越原定 OpenGL 3.3 Core 目标），Zink 基础需求缺失告警清零，Phase 2 八项特性测试 **8/8 PASS**，全套 8 组回归验证全部通过。

---

## 1. 架构与新增实现总览（纯 C 二进制 SPIR-V 变换，零重型编译依赖）

Phase 2 在保持路线 A「零 LLVM、零 `SPIR-V -> NIR -> SPIR-V` 通用重编译」的前提下，新增了约 3,086 行自包含规范 10 段 SPIR-V 二进制解析/重写引擎（[maleoon_spirv.h](../src/vulkan/maleoon/maleoon_spirv.h) / [maleoon_spirv.c](../src/vulkan/maleoon/maleoon_spirv.c)），配合有限的管线/绘制状态侧表，精准补齐 Zink 迈向 GLES 3.2 与 GL 4.0 Core 所需的全部硬件缺口：

| 模块 | 文件 | 行数 | Phase 2 新增职责 |
|---|---|---:|---|
| 10 段 SPIR-V 变换器 | [maleoon_spirv.h](../src/vulkan/maleoon/maleoon_spirv.h) / [maleoon_spirv.c](../src/vulkan/maleoon/maleoon_spirv.c) | 115 / 2,971 | **Pass 0**（全局 `OpName`/`OpMemberName` 剥离、`Index 0/1` 默认清理、CS `StorageBufferArrayDynamicIndexing` 剥离）、**Pass A**（`gl_PerVertex` Block 包装 + 标量 `Position` 分量写合并）、**Pass B**（VS-BDA `vertex_attribute_divisor` 顶点拉取）、**Pass C**（VS-BDA `transform_feedback` 直写）、**Pass D**（TBDR `subpassInput` `dualSrcBlend` 与按位 `logicOp`） |
| 物理设备与能力通告 | [maleoon_physical_device.c](../src/vulkan/maleoon/maleoon_physical_device.c) | 667 | 放开 Zink `geometryShader=TRUE`、`dualSrcBlend=TRUE`、`logicOp=TRUE`；预留 `maxBoundDescriptorSets=5`（自动触发 Zink `compact_descriptors` 仅用 Set `0..3`，干净留出 Set 5 给 TBDR）与 `maxPushConstantsSize=240`（留出 `[240..255]` 传 `aux_bda`）；基于实机验证将 `maxComputeWorkGroupInvocations` / `Size[0..1]` 提升至 `1024`、`maxFragmentDualSrcAttachments=1`；通告 `custom_border_color`、`line_rasterization`、`depth_clip_enable`、`primitive_topology_list_restart`、`vertex_attribute_divisor` (EXT/KHR)、`transform_feedback`、`dynamic_rendering_local_read`、`image_robustness` |
| 设备与内存/描述符设施 | [maleoon_device.c](../src/vulkan/maleoon/maleoon_device.c) | 1,687 | 自动在后端启用 `bufferDeviceAddress=TRUE`（剥离模拟特性结构体）、惰性 1 MiB 持久映射 `aux_buf` 环形缓冲与惰性 `vkGetBufferDeviceAddress` 查询（无需 `SHADER_DEVICE_ADDRESS_BIT` / `MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT`）、TBDR `subpassInput` 描述符集缓存（64 槽）、为 `COLOR_ATTACHMENT_BIT` 图像自动附加 `INPUT_ATTACHMENT_BIT`、`CreateSampler` 自定义边界色映射、`CmdSetLineStipple`、`RTLD_NODELETE` 与 `DeviceWaitIdle` 退出加固 |
| 渲染通道与管线/绘制桥接 | [maleoon_render_pass.c](../src/vulkan/maleoon/maleoon_render_pass.c) | 1,818 | Dynamic Rendering `VkRenderPass` 自动挂接 `pInputAttachments` (`GENERAL`) 与 `BY_REGION_BIT` 自依赖；`CreatePipelineLayout` 预留 PC `[240..255]`；`CreateGraphicsPipelines` 串联 Pass A/B/C/D、TBDR 伴随管线布局、XFB `rasterizerDiscardEnable` 零写掩码保活；`CmdDraw*` 注入 `aux_bda` 与 TBDR 描述符绑定；完整 `CmdBind/Begin/EndTransformFeedbackEXT`、`CmdDrawIndirectByteCountEXT` 与软件 `TRANSFORM_FEEDBACK_STREAM_EXT` QueryPool |
| Phase 2 一致性套件 | [phase0/test_phase2_features.c](../phase0/test_phase2_features.c) | 678 | 8 项端到端测试（均先通过 `llvmpipe` 金标准 8/8 校验），覆盖 GLES 3.2 与 Desktop GL 4.0 Core 全部新特性 |

### 二进制与符号洁净度核验
- **体积**：`size work/libvulkan_maleoon910.so` → `text=2,714,154`、`data=243,064`、`bss=9,906`（总计 **2.83 MiB**，较 Phase 1 仅增加 ~74 KiB）。
- **编译告警**：**0 warnings**。
- **导出符号**：`nm -D --defined-only work/libvulkan_maleoon910.so` 严格仅导出 3 个标准 ICD 符号（`vk_icdGetInstanceProcAddr`、`vk_icdGetPhysicalDeviceProcAddr`、`vk_icdNegotiateLoaderICDInterfaceVersion`），系统 `/usr/lib64/maleoon910/` 零修改。

---

## 2. Phase 2 真机深水区发现与根治清单

Phase 2 开发过程中通过实机探测与 SPIR-V 反汇编，定位并根治了 7 个关键厂商驱动 / BiSheng 编译器坑点：

1. **BiSheng SPIR-V 前端按 `OpName` 字符串而非 ID 索引符号表（重大通用发现）**：
   - **现象**：(a) Mesa 磁盘缓存反序列化后对双源混合的 `Index 0` / `Index 1` 均发出同名 `OpName "FRAG_RESULT_DATA0"`，导致 BiSheng 将 `src1` 覆盖进 `src0`（像素由 `(153,140,102)` 错算为 `(229,179,217)` = `src1 + dst*(1-src1)`）；(b) GLES 3.2 下 `test_shader_suite` 案例 `09_struct_varying_helpers` 的 NIR varying 打包对 `Location 0` 与 `Location 1` 均发出同名 `OpName "packed:vCol.yz"`，导致 R/G 通道归零。
   - **根治**：`OpName`/`OpMemberName` 在 SPIR-V 规范中完全无语义；在 **Pass 0** 对所有着色器全局剥离 `OpName`/`OpMemberName` 后，BiSheng 统一按 SPIR-V ID 建表，上述两类静默错渲染彻底消失（`09_struct_varying_helpers` `max_err=0`，`gl33_dual_src_blend` 冷/热缓存 100% 稳定 `(153,140,102,255)`）。
2. **BiSheng GS/TCS/TES 裸 `BuiltIn Position` 崩溃 + 标量分量写丢失顶点**：
   - **现象**：(a) Zink 对 GS/TCS/TES 发出裸 `BuiltIn Position` 变量（未包裹在 `Block gl_PerVertex` 结构体），BiSheng 前端直接 `SIGSEGV`（`RC=139`）；(b) 即使包裹结构体后，当 GLSL `gl_Position` 的 `.z/.w` 为常量时，Zink NIR 会将 VS/TCS 标量化为仅写 `.x/.y` 分量（`OpAccessChain %_ptr_Output_float` + `OpStore`），BiSheng 细分前端在此模式下丢弃全部图元（黑屏 `(0,0,0,255)`）。
   - **根治**：**Pass A** 统一将裸 `Position`/`PointSize`/`ClipDistance`/`CullDistance` 包裹进 `Block gl_PerVertex`，并检测对 `Output Position` 的标量分量写，自动经由初始化为 `(0,0,0,1)` 的 `Private vec4` 影子变量合并为整向量 `vec4 OpStore`。修复后 GLES 3.2 GS (`(77,178,229,255)`)、GLES 3.2 Tessellation (`(126,65,65,255)`) 与 GL Compat `GL_QUADS` (`(204,102,51,255)`) 全部一次通过。
3. **`libhvgr.so` 在 `rasterizerDiscardEnable == VK_TRUE` 时跳过 VS 执行**：
   - **现象**：GLES 3.2 Transform Feedback 常规用法开启 `GL_RASTERIZER_DISCARD`，`libhvgr.so` 因不支持原生 XFB 直接跳过 VS 调度（XFB 缓冲区全 0）并因 `pMultisampleState=NULL` 打印 `Not supported sampleCount: 0`。
   - **根治**：对含 XFB 的管线自动将 `rasterizerDiscardEnable` 改写为 `VK_FALSE`，同时将所有颜色附件 `colorWriteMask` 置 `0`、关闭深度/模板写入并补齐默认 `pMultisampleState=1x`/`pViewportState`。实测 `gles32_xfb_append_query` 双次 `DrawArrays` 追加与 `PRIMITIVES_WRITTEN=2` 查询 100% 逐位一致。
4. **Maleoon 910 原生支持 1024 线程 Compute Workgroup + BiSheng 拒绝 `OpCapability 30`**：
   - **实机探测**：尽管 `libhvgr.so` 保守上报 `maxComputeWorkGroupInvocations=512`，硬件实测 `32x32`、`1024x1`、`1x1024` 全部 **1024/1024 逐元素精确通过**；将限值提升至 `1024` 后，Mesa `st_extensions.c` 自动解锁 `ARB_compute_shader`、`ARB_ES3_1_compatibility`、`OES_primitive_bounding_box` 与 `OES_texture_cube_map_array`，一举补齐 **OpenGL ES 3.2** 最后一块拼图。
   - **BiSheng 兼容**：Zink 对 SSBO 运行时数组动态下标保守发出 `OpCapability StorageBufferArrayDynamicIndexing (30)` 导致 BiSheng Compute 编译失败；Pass 0 对 Compute 着色器剥离该能力后 `32x32` Compute 1024/1024 通过。
5. **TBDR `subpassLoad` 自读统一解锁 `KHR_dynamic_rendering_local_read`、`dualSrcBlend` 与 `logicOp`**：
   - 通过实机验证 Maleoon 910 TBDR 同子通道 `subpassLoad` 自读与 `BY_REGION_BIT` tile 屏障；设置 `maxFragmentDualSrcAttachments=1` 后，Mesa Zink 从 OpenGL 3.2 一步跨越至 **OpenGL 4.0 Core & Compatibility Profile (`GLSL 4.00`)**！
   - Pass D 完整实现全部 19 种 `VkBlendFactor` × 5 种 `VkBlendOp`（双源混合）与全部 16 种 `VkLogicOp`（8-bit UNORM 量化按位运算），并在默认着色器模块中安全将未启用双源混合时的 `Index 1` 降级为 `Private` 变量。
6. **10-bit `A2R10G10B10` / `A2B10G10R10` 与 Wayland WSI 协商修复**：
   - Phase 1 的 `fixup_fmt_props` 清空了 10-bit 格式的 `optimalTilingFeatures`/`linearTilingFeatures`，分别导致 GLES 3.0+ 缺少 `GL_RGB10_A2` 以及 GLES 3.2 下 `es2gears_wayland` 触发 `wsi_configure_native_image: drmFormatModifierCount > 0` 断言。完整保留原厂 10-bit 线性/最优平铺属性后，GLES 3.2 与 Wayland Kopper 均恢复正常。
7. **意外捕获 `kirin9000c-hvgr-dkms` 内核模块 AB-BA 锁序死锁（极重要稳定性发现）**：
   - **现象**：Phase 2 解锁 GLES 3.2 后，Zink 开启多线程异步管线编译（`zcfq0..3` + `zfq0`），高频执行 `test_batch_stress`（1.46s 销毁 100 管线）时可触发进程卡死在内核不可中断 `D` 状态。
   - **内核源码逐行定位**：`libhvgr.so` 后台 `memory-purge` 线程调用 `hvgr_mem_free()`（持有 `ctx->mem_ctx.area_mutex`）→ `hvgr_mem_4gva_free()` → `hvgr_mem_zap_ptes()` → 申请 `mm->mmap_lock` 写锁；并发地，Zink `zfq0` 线程执行 `mmap()`（内核已持 `mm->mmap_lock` 写锁）→ `hvgr_mem_mmap()` → 申请 `ctx->mem_ctx.area_mutex`，构成经典 **`area_mutex <-> mmap_lock` AB-BA 死锁**。
   - **应对**：用户态 ICD 侧已改为**惰性 `vkGetBufferDeviceAddress`（不强制注入 `SHADER_DEVICE_ADDRESS_BIT` / `MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT`）+ 惰性 1 MiB `aux_buf` + `RTLD_NODELETE` + `DeviceWaitIdle`**，消除非 BDA 路径的额外压力；内核根治补丁同步提交至配套仓库 `kirin9000c-hvgr-dkms`。

---

## 3. 全量实测与验收结果

全部测试均通过 `./scripts/run_zink.sh` 直接加载单文件 `work/libvulkan_maleoon910.so`（零自定义 Vulkan Layer、零 `LIBGL_KOPPER_DISABLE`）：

| 测试项 | 类别 | 结果 | 关键实测数据 |
|---|---|---|---|
| `eglinfo -p wayland -B` | Mesa EGL + Zink + Wayland | **PASS** | **OpenGL 4.0 Core (`GLSL 4.00`)**、**OpenGL 4.0 Compat**、**OpenGL ES 3.2 (`GLSL ES 3.20`)**，**0 条 Zink 基础需求告警** |
| `vulkaninfo --summary` | Vulkan Loader / ICD 合规性 | **PASS** | 18 项实例扩展，0 告警，`Maleoon 910 (vkonvk)` |
| `vkcube --wsi wayland --c 30` | 原生 Vulkan Wayland WSI | **PASS** | 正常渲染 30 帧并退出（exit 0） |
| `es2gears_wayland`（**Kopper ON**） | Zink + Wayland Kopper | **PASS** | EGL 1.5 原生 Wayland Kopper 正常渲染退出（exit 0） |
| **`test_phase2_features`** | **Phase 2 GLES 3.2 + GL 4.0 套件** | **8 / 8 PASS** | 详见下表（冷缓存/热缓存连续 3 轮全部 8/8 位级通过） |
| `test_varying_repro` | Varying 归零回归 | **5 / 5 PASS** | GLES 3.2 上下文下自动 FS Pass 8 `-O1` 修复 |
| `test_shader_suite` | 10 组桌面/3D/KWin 着色器 | **10 / 10 PASS** | 对比 `llvmpipe` 金标准 `max_err <= 1/255`（连续 10 轮退出 exit 0） |
| `test_gs_probe` | 桌面 GL 4.0 Compat 图元 | **4 / 4 PASS** | 启用 Zink GS 后 `GL_QUADS` `(204,102,51,255)` 等精确匹配 |
| `test_vk_gs_large` | 直连 Vulkan 1.2 GS + 80k ALU + 500 CFG | **14 / 14 PASS** | 全绿，0 崩溃 |
| `test_vk_tess_vsstore` | Phase 0.5 曲面细分 + VS-BDA | **4 / 4 PASS** | 逐位一致 |
| `test_batch_stress 100` | 100 组程序化着色器压测 | **100 / 100 PASS** | 10 大族 `f0..f9` 全部 0 失败（命中缓存 `1.46s`；高频多轮并发压测需配合 `kirin9000c-hvgr-dkms` AB-BA 死锁修复） |

### `test_phase2_features` 逐项明细

| # | 测试用例 | 上下文 | 模拟/硬件路径 | 实测结果 | 期望值 | 状态 |
|---|---|---|---|---|---|---|
| 1 | `gles32_divisor_2_and_0` | GLES 3.2 | Pass B VS-BDA 顶点拉取（`div=1,2,4` + `UNORM8`） | `s0=(204,51,0) s2=(0,102,204)` | `(204,51,0)` / `(0,102,204)` | **PASS** |
| 2 | `gles32_xfb_append_query` | GLES 3.2 | Pass C VS-BDA 直写 + 追加 + 零写掩码保活 + Query | `prims=2 v0=(1,4,3,6\|0.5) v5=(11,14,23,6\|50.5)` | 精确逐位匹配 | **PASS** |
| 3 | `gles32_geometry_shader` | GLES 3.2 | Pass A `gl_PerVertex` Block 包装 + 原生硬件 GS | `(77,178,229,255)` | `(77,179,230,255)` | **PASS** |
| 4 | `gles32_tessellation` | GLES 3.2 | Pass A 标量 `Position` 整向量合并 + 原生 TCS/TES | `(126,65,65,255)` | `(126,65,65,255)` | **PASS** |
| 5 | `gles32_compute_1024` | GLES 3.2 | 原生 `32x32` Compute + Pass 0 剥离 `OpCap 30` | `matched=1024/1024` | `1024/1024` | **PASS** |
| 6 | `gl33_dual_src_blend` | GL 4.0 Core | Pass D TBDR `subpassLoad` + Pass 0 `OpName` 剥离 | `(153,140,102,255)` | `(153,140,102,255)` | **PASS** |
| 7 | `gl33_logic_op_xor` | GL 4.0 Core | Pass D TBDR `subpassLoad` 8-bit UNORM `GL_XOR` | `(85,90,165,0)` | `(85,90,165,0)` | **PASS** |
| 8 | `gles32_blend_multiply_khr` | GLES 3.2 | `VK_KHR_dynamic_rendering_local_read` 自读 | `(51,102,51,255)` | `(51,102,51,255)` | **PASS** |

---

## 4. 下一步（Phase 3 入口状态）

Phase 2 已打通完整 **OpenGL ES 3.2 + Desktop OpenGL 4.0 Core/Compat**，下一步进入 **Phase 3**（应用生态与发行版打包）：
1. 移植 `leegao/bionic-vulkan-wrapper` 的 **BC1–BC7 GPU Compute 实时解码着色器**（`textureCompressionBC`），覆盖桌面游戏、Blender、Godot 与现代浏览器/WebGL 压缩纹理。
2. 按需补齐 `VK_EXT_extended_dynamic_state` 减少管线重建卡顿。
3. 在合入 `kirin9000c-hvgr-dkms` AB-BA 死锁修复后，实机验收 KWin 6、Firefox/Chromium、GTK4/Qt6、OBS、Xwayland Glamor 与 Flatpak，并完成发行版打包。

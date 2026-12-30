# Phase 1 阶段报告：`maleoon-vkonvk` 单文件 Mesa 26.3.2 Vulkan ICD 与 Wayland WSI / Kopper 贯通

- **构建与测试平台**：HUAWEI QingYun W515x-B016（海思麒麟 9000C / Maleoon 910 `hvgr_v200`，7.2 GiB RAM + 8 GiB swap）
- **软件栈**：Linux `6.18.68-kirin9000c-lts` (aarch64)、Fedora 45、Mesa `26.3.2`（`mesa-26.3.2` 浅克隆于 `work/mesa/`）、GCC `16.2.1`、Meson `1.12.1`、Ninja `1.13.2`、`mold 2.41.0`
- **交付产物**：单文件 Vulkan ICD `work/libvulkan_maleoon910.so` + `work/maleoon_vkonvk_icd.json` + 一键启动脚本 [scripts/run_zink.sh](../scripts/run_zink.sh)
- **阶段结论**：**Phase 1 全面完成（100% 回归通过，原生 Wayland WSI 与 Kopper 正式跑通，彻底摆脱 Phase 0 自定义 Vulkan Layer 与环境变量 hack）**

---

## 1. 架构实现总览（路线 A：零 LLVM / 零 `mesa_clc` / 零 `libpoly`）

借鉴社区 MIT 许可项目 `leegao/bionic-vulkan-wrapper` / `xMeM/mesa` 的 `src/vulkan/wrapper` 分层思路，在 [src/vulkan/maleoon/](../src/vulkan/maleoon/) 中以纯 C + Python 代码生成实现了标准 Mesa Vulkan ICD：

| 文件 | 行数 | 职责 |
|---|---:|---|
| [meson.build](../src/vulkan/maleoon/meson.build) | 77 | 接入 Mesa `idep_vulkan_runtime` + `idep_vulkan_wsi` + `vulkan.sym`，仅构建 `libvulkan_maleoon910.so` |
| [maleoon_trampolines_gen.py](../src/vulkan/maleoon/maleoon_trampolines_gen.py) | 201 | 从 `vk.xml` 自动生成 `VkPhysicalDevice`/`VkDevice`/`VkQueue`/`VkCommandBuffer` 透传跳板，并统一将发往 `libhvgr.so` 的 `pAllocator` 置 `NULL` |
| [maleoon_private.h](../src/vulkan/maleoon/maleoon_private.h) | 213 | `maleoon_{instance,physical_device,device,queue,cmd_buffer}` 包装对象及状态侧表定义 |
| [maleoon_instance.c](../src/vulkan/maleoon/maleoon_instance.c) | 262 | `RTLD_LOCAL \| RTLD_DEEPBIND` 隔离加载 `libhvgr.so`、自动注入 FS Pass 8 `OPTIMIZATION_LEVEL=1`、创建无厂商 WSI 污染的后端 `VkInstance` |
| [maleoon_physical_device.c](../src/vulkan/maleoon/maleoon_physical_device.c) | 521 | 上游 `wsi_device_init`（Wayland/XCB/Xlib/Headless）、`VK_EXT_physical_device_drm`、`DMA-BUF` / `DRM_FORMAT_MOD_LINEAR`、核心扩展与特性过滤 |
| [maleoon_device.c](../src/vulkan/maleoon/maleoon_device.c) | 1,276 | `VkQueue`/`VkCommandBuffer` 解包、`AcquireNextImage2KHR` 后端同步桥接、`DMA-BUF <-> OPAQUE_FD` 转换、`nullDescriptor`（dummy 资源 + Descriptor/Template 改写）、`copy_commands2` 与 `maintenance4` |
| [maleoon_render_pass.c](../src/vulkan/maleoon/maleoon_render_pass.c) | 561 | `VK_KHR_dynamic_rendering` → 缓存 `VkRenderPass`/`VkFramebuffer`、`maintenance5` 内联 `ShaderModule` 物化、SPIR-V `Index 0` 剥离与 `VK_EXT_provoking_vertex` 管线状态剥离 |

### 构建产物质量检查
- **构建配置**：`-Dplatforms=wayland,x11 -Dgallium-drivers= -Dvulkan-drivers=maleoon -Dglx=disabled -Degl=disabled -Dgles1=disabled -Dgles2=disabled -Dllvm=disabled`（不编译 LLVM、Gallium、NIR 后端或 OpenCL）。
- **编译告警**：**0 warnings**。
- **二进制体积**：`size work/libvulkan_maleoon910.so` 代码+数据段仅 **2.77 MiB**（`text=2,638,886`, `data=243,064`, `bss=19,666`）。
- **导出符号洁净度**：`nm -D --defined-only work/libvulkan_maleoon910.so` **严格仅导出 3 个 ICD 入口**（`vk_icdGetInstanceProcAddr`、`vk_icdGetPhysicalDeviceProcAddr`、`vk_icdNegotiateLoaderICDInterfaceVersion`），无任何 `libhvgr.so` 静态/动态 `DT_NEEDED` 依赖，系统 `/usr/lib64/maleoon910/` 全程零触碰。

---

## 2. Phase 1 攻克的 4 个关键工程问题

1. **`libhvgr.so` 分配器不对称导致的 `wsi_destroy_image` 堆损坏（`double free or corruption`）**：
   - **根因**：手工覆写的 `Create*`/`AllocateMemory` 向 `libhvgr.so` 传 `pAllocator=NULL`（走厂商内部 `malloc`），而自动生成的销毁跳板把 `wsi_common` 传入的非空 `&chain->alloc` 原样透传给 `libhvgr.so` `vkFreeMemory`，导致 glibc 堆崩溃。
   - **修复**：在 [maleoon_trampolines_gen.py](../src/vulkan/maleoon/maleoon_trampolines_gen.py) 中对所有 `VkAllocationCallbacks` 参数统一传 `NULL`，彻底消除分配/释放不对称。
2. **`cmpbe_shim.c` 在三阶段管线（Pass 15）后的悬空栈指针写坏内存**：
   - **根因**：`libhvgr.so` 编译含 Geometry Shader 或内部着色器的管线时调用单遍合流 Pass 15（`arg6=15`），不会继续进入 Pass 8（`arg6=8`），导致 Phase 0 的 `tls_opts_list[0]` 未清零、指向已释放栈帧；紧随其后的 Pass 8 覆写 `OPTIMIZATION_LEVEL=1` 时误踩调用栈指针，引发 `test_vk_gs_large` 的 `gs_tri_to_strip` / `gs_pts_to_quad` 段错误。
   - **修复**：在 [phase0/cmpbe_shim.c](../phase0/cmpbe_shim.c) 中改为“仅 Pass 7 延续 `opts` 给随后的 Pass 8，其余任意 Pass（含 Pass 8 / Pass 15）结束后立即清零 `tls_opts_cnt`”，并按末尾 `shader_count` 切片 + 校验 `oldv <= 4` 防御。修复后 `test_vk_gs_large` 立即恢复 **14/14 PASS**。
3. **Zink 触发 BiSheng GS 崩溃的精准拆解**：
   - **根因 A**：广告 `geometryShader=TRUE` 但缺少 `VK_EXT_provoking_vertex` 时，Mesa Zink 对每个 `GL_TRIANGLES` 绘制注入自动生成的 provoking-vertex Geometry Shader。通过通告 `VK_EXT_provoking_vertex`（`provokingVertexLast=TRUE`）并剥离 `pRasterizationState->pNext` 中的相关结构体，普通三角形绘制不再生成 GS。
   - **根因 B**：通过转储 `test_gs_probe`（`GL_QUADS`）中 Zink 自动生成的 `compile_0001_s1_stage4.spv` 定位到：Zink 对 GS 输入位置发出裸数组 `OpDecorate %in_VARYING_SLOT_POS BuiltIn Position`（未包裹在 `Block gl_PerVertex` 结构体中），导致 BiSheng GS 前端空指针崩溃。
   - **Phase 1 策略**：在 [maleoon_physical_device.c](../src/vulkan/maleoon/maleoon_physical_device.c) 中仅对 `pEngineName == "mesa zink"` 暂时隐藏 `geometryShader`（支持 `MALEOON_ENABLE_ZINK_GS=1` 覆盖，留待 Phase 2 用 `SPIRV-Tools` 统一包裹 `gl_PerVertex` 结构体后放开），同时对所有原生 Vulkan 应用保持 `geometryShader=TRUE`。
4. **Wayland WSI `DMA_BUF_IOCTL_IMPORT_SYNC_FILE` 探测说明**：
   - 首次创建 Wayland Swapchain 时，上游 `wsi_drm_check_dma_buf_sync_file_import_export` 对 `hvgr` 导出的 dma-buf 探测 `DMA_BUF_IOCTL_IMPORT_SYNC_FILE` 返回 `EINVAL`（打印一次提示后自动缓存并回退至正常显示同步路径），后续帧零报错、稳定呈现。

---

## 3. 全量回归与 WSI / Kopper 实测结果

全部测试均通过 `./scripts/run_zink.sh` 直接加载单文件 `work/libvulkan_maleoon910.so` 执行（**零 `VK_LAYER_MALEOON_zink`、零 `LIBGL_KOPPER_DISABLE=1`、零手工 `CMPBE_SHIM_*` 环境变量**）：

| 测试项 | 类别 | 结果 | 关键实测数据 |
|---|---|---|---|
| `vulkaninfo --summary` | Vulkan Loader / ICD 合规性 | **PASS** | 18 项实例扩展（含 Wayland/XCB/Xlib/Headless），0 警告，识别 `Maleoon 910 (vkonvk)` |
| `eglinfo -p wayland -B` | Mesa EGL + Zink + Wayland | **PASS** | EGL 1.5、`zink Vulkan 1.2(Maleoon 910 (vkonvk))`、OpenGL 2.1 + GLES 2.0 |
| `vkcube --wsi wayland --c 30` | 原生 Vulkan Wayland WSI | **PASS** | 完整渲染并提交 30 帧后正常退出（exit 0） |
| `es2gears_wayland`（**Kopper ON**） | Zink + Wayland Kopper 真机渲染 | **PASS** | 无 `LIBGL_KOPPER_DISABLE`，实测 **246 frames / 6.4s = 38.47 FPS**，零崩溃 |
| `test_varying_repro` | Varying 归零回归 | **5 / 5 PASS** | 自动生效 FS Pass 8 `-O1` 修复 |
| `test_shader_suite` | 10 组桌面/3D/KWin 着色器 | **10 / 10 PASS** | 对比 `llvmpipe` 金标准 `max_err <= 1/255` |
| `test_gs_probe` | 桌面 GL 2.1 图元（`GL_QUADS` 等） | **4 / 4 PASS** | 像素精确匹配 |
| `test_vk_gs_large` | 直连 Vulkan 1.2 GS + 80k ALU + 500 块 CFG | **14 / 14 PASS** | `gs_tri_to_strip`、`gs_pts_to_quad`、`large_alu_80k`、`large_cfg_500blk` 全绿 |
| `test_vk_tess_vsstore` | Phase 0.5 曲面细分 + VS-BDA 读写 | **4 / 4 PASS** | 与 Lavapipe 逐位一致 |
| `test_batch_stress 100` | 100 组程序化着色器压测 | **100 / 100 PASS** | 10 大族 `f0..f9` 全部 0 失败，耗时 `42.24s` |
| `vkcube --wsi xcb` / `glxgears` | Xwayland（当前宿主 `XWAYLAND_NO_GLAMOR=1`） | 预期无 DRI3 | 宿主 Xwayland 未开启 DRI3，ICD 正确上报不支持 X11 呈现（Phase 3 启用 Glamor 后复测） |

---

## 4. 下一步（Phase 2 入口状态）

Phase 1 已将 Mesa 26.3.2 开源 Vulkan ICD 骨架、`vk_wsi`（Wayland Kopper）、自动编译器驯服和基础扩展全部固化；同时 `ldd work/libvulkan_maleoon910.so` 显示 `libSPIRV-Tools.so` 已随 Mesa `idep_vulkan_runtime` 就绪。

进入 **Phase 2** 后，将聚焦以下 4 块补齐 **OpenGL ES 3.2 + 桌面 OpenGL 3.3 Core** 所需能力：
1. **`SPIRV-Tools` 按需变换器**（仅对含对应特性的管线触发）：
   - `VK_EXT_vertex_attribute_divisor`（PushConstant 传 BDA 指针 + VS 顶点拉取）
   - `VK_EXT_transform_feedback`（VS-BDA 直写输出，复用 Phase 0.5 实锤硬件路径）
   - Zink GS 裸 `BuiltIn Position` → `Block gl_PerVertex` 包装（解锁 Zink 桌面 GL 3.2+ Geometry Shader）
2. **TBDR 轻量混合/逻辑模拟**：`dualSrcBlend`、`logicOp`（`VK_EXT_color_write_enable` / Input Attachment 路线）。
3. **Zink GLES 3.2 / GL 3.3 剩余轻扩展**：`VK_EXT_custom_border_color`、`VK_EXT_line_rasterization`、`VK_EXT_depth_clip_enable`、`VK_EXT_primitive_topology_list_restart`、`VK_EXT_index_type_uint8` 核验。
4. **验证目标**：`eglinfo` / `glxinfo` 显示 **OpenGL ES 3.2 + OpenGL 3.3 Core**，并消除 Zink 启动告警中的缺失基础需求项。

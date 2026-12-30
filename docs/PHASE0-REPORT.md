# Phase 0 门控实验报告：驯服 BiSheng 编译器与 Maleoon 910 Vulkan 后端边界实测

- **测试平台**：HUAWEI QingYun W515x-B016（海思麒麟 9000C / Maleoon 910 `hvgr_v200`，8 GiB RAM）
- **软件栈**：Linux `6.18.68-kirin9000c-lts` (aarch64)、Fedora 45、Mesa `26.3.2`、原厂 `libhvgr.so` + `libbishenggpucompiler_v200.so.15`（零改动系统 `/usr/lib64/maleoon910/`，全部实验在 `work/` 隔离副本中完成）
- **最终门控结论**：**STRONG GO（全面通过，满足进入 Phase 1 的全部前置条件）**

---

## 1. 核心发现与根因定位

### 1.1 `libhvgr.so` 与 `libbishenggpucompiler_v200.so.15` 接口完全摸清
通过对 `libhvgr.so` 与 `libbishenggpucompiler_v200.so.15` 的符号、跳表（`0x939c90` / `0x29209d8`）与 `compiler_dump`（`0x7c0420`）的静态分析与运行时拦截（见 `phase0/cmpbe_options.h`、`phase0/cmpbe_shim.c`）：

- `libhvgr.so` 仅依赖 `libbishenggpucompiler_v200.so.15` 的 **16 个 C 符号**。
- `cmpbe_v2_init_options(void *opts)` 初始化 440 字节（`0x1b8`）选项结构体，`libhvgr.so` 为一次管线编译分配 `opts[0..N-1]` 数组（`opts[0]` 为 Fragment Shader `stage=5`，`opts[1]` 为 Vertex Shader `stage=1`）。
- `cmpbe_v2_set_option_value(opts, opt_id, val)` 完整映射 **87 个编译器选项**（`opt_id` `1..92`，其中 `opt_id=1`, `offset=32` 为 `OPTIMIZATION_LEVEL`，默认值为 `2`）。
- `libhvgr.so` 对每条 Graphics Pipeline 连续调用两次 `cmpbe_v2_compile_multiple_shaders`：
  1. **Pass 7（`arg6=7`）**：SPIR-V → `BIR\x01`（BiSheng 中间表示）
  2. **Pass 8（`arg6=8`）**：`BIR\x01` → `MBS2`（Maleoon GPU 机器码与符号表）

### 1.2 Zink `es2gears` 黑屏 / Varying 归零的精确根因
在先前 `zink-probe` 实验中，Mesa Zink 经 `libhvgr.so` 渲染 `es2gears` 时出现 `varying vec3` 归零黑屏。通过 `phase0/cmpbe_shim.c` 逐项关闭 35+ 个优化开关并结合 `phase0/dumps/zink_base/` 中转储的 SPIR-V / `BIR\x01` 二进制对比，定位结果如下：

1. **Zink SPIR-V 特征与原生 GLES 的差异**：
   - 原生 GLES（`libGFX_hisi.so`）直接将 GLSL ES 源码送入 BiSheng ESSL 前端，不经过 SPIR-V 路径。
   - Mesa Zink（`nir_to_spirv`）生成 SPIR-V 1.5：对 GLES2 `gl_FragColor` 广播输出到 8 个 `gl_FragData[0..7]` 变量，并将 uniform 封装为 `uint32[]` UBO + `OpBitcast` 加载。
   - 当 `VARYING_SLOT_VAR0` 为 `vec3`/`float`（或 `vec4` 但并非全部通道直连输出）且与 UBO 标量组合输出时，**BiSheng Pass 8（`BIR -> MBS2`）在 `OPTIMIZATION_LEVEL == 2` 下会错误优化/丢弃 Fragment Shader 的 varying 插值加载**，导致颜色输出归零（如 `(0, 0, 0, 255)`）。
2. **最小精准修复方案**：
   - 单独关闭 `OPTIMIZE_UNIFORMS`、`ENABLE_REGISTER_UNIFORM`、`ENABLE_UNSAFEALGEBRA`、`ENABLE_CODE_MOTION`、`ENABLE_PACK_INSTRS`、`ENABLE_SUPERBIN` 等 35+ 标志但保持 `OPTIMIZATION_LEVEL=2` 时，**故障依然复现**（`test_varying_repro` 仅 `1/5`）。
   - **仅对 Fragment Shader（`opts[0]`）的 Pass 8（`arg6=8`）覆写 `OPTIMIZATION_LEVEL=1`**（同时保留 Vertex Shader 全程 `-O2` 以及 Pass 7 前端完整优化），即可 **100% 彻底根治**该编译器错误，且不损失顶点着色器优化等级。

---

## 2. 实测数据汇总

### 2.1 `test_varying_repro`（5 组 Varying 归零最小复现）
对比 `llvmpipe` 金标准，误差阈值 `<= 4/255`：

| 配置 | 通过数 | 说明 |
|---|---:|---|
| Baseline (`OPT=2`) | **1 / 5** | 仅 `1_vec4_all_used` 通过；其余 4 组 `vec3`/`float`/部分使用 `vec4` 全部归零 |
| 仅关 35+ 细项标志 (`OPT=2`) | **1 / 5** | 仍复现，证实缺陷在 `-O2` 主流程内部 |
| `OPT=1`（全 Pass） | **5 / 5** | 像素值与 `llvmpipe` 逐位一致 |
| **`OPT=1`（仅 FS Pass 8）** | **5 / 5** | **像素值与 `llvmpipe` 逐位一致，VS 保持 `-O2`** |

### 2.2 `test_shader_suite`（10 组典型桌面 / 3D / 合成器着色器）
覆盖 `es2gears` 光照 `vec3`、混合 varying、`sampler2D` 双线性滤波、Kawase 模糊循环、分支+`discard`+三角函数、Alpha 混合、`mat3` Phong 镜面反射、动态索引 uniform 数组、结构体 varying、KWin 圆角矩形 SDF，每例采样 3 个像素点对比 `llvmpipe`：

| 配置 | 通过数 | 最大误差 |
|---|---:|---|
| Baseline (`OPT=2`) | **5 / 10** | 失败例普遍 RGB 归零（误差 `127..230`） |
| **`OPT=1`（仅 FS Pass 8）** | **10 / 10** | **`max_err <= 1/255`** |

### 2.3 `test_batch_stress`（100 组程序化生成着色器批量回归）
10 大着色器族（`f0` 光照 `vec3`、`f1` 多类型 varying、`f2` 多抽头纹理模糊、`f3` 嵌套分支+`discard`、`f4` 矩阵+Phong、`f5` 动态 uniform 数组+YUV 矩阵、`f6` SDF 平滑抗锯齿、`f7` 最高 120 步展开重 ALU 链、`f8` 向量 swizzle 局部读写、`f9` 多级依赖纹理+过程噪声）× 10 档规模，逐像素对比 `llvmpipe` 金标准：

| 配置 | 通过数 | 失败分布 | 链接失败 | 崩溃 / 内核 Fault |
|---|---:|---|---:|---:|
| Baseline (`OPT=2`) | **80 / 100** | `f7=10`（全黑 `(0,0,0,255)`）, `f9=10` | 0 | 0 |
| **`OPT=1`（仅 FS Pass 8）** | **100 / 100** | **全 0（`f0..f9` 全部 10/10）** | **0** | **0** |

### 2.4 `test_gs_probe`（桌面 OpenGL 2.1 经典图元验证）
在桌面 OpenGL 2.1 环境下经 Zink 渲染 `GL_QUADS`、`GL_POLYGON`、`GL_POINTS (size=32)`、`GL_LINE_LOOP`：
- **4 / 4 全部通过**，像素颜色准确，零崩溃。

### 2.5 `test_vk_gs_large`（直连 Vulkan 1.2 几何着色器 + 超大 SPIR-V 压力测试）
脱离 Zink 直接调用 `work/libhvgr.so` Vulkan 1.2，所有手写 SPIR-V 1.0 用例先经 Mesa Lavapipe (`lvp`) 14/14 验证规范合法性与精确像素值，再在 Maleoon 910 硬件上逐例以 `fork()` 进程隔离运行（监控 `SIGSEGV`/`SIGABRT`/超时）：

| 测试用例 | 类型 | FS SPIR-V 字数 | `OPT=2` 编译耗时 | `OPT=1 (FS P8)` 编译耗时 | `OPT=0` 编译耗时 | 硬件像素 vs Lavapipe | 结果 |
|---|---|---:|---:|---:|---:|---|---|
| `baseline_vs_fs` | VS+FS 基线 | 248 | 20.8 ms | 18.5 ms | 15.2 ms | `(129,130,2,255)` 完全一致 | **PASS** |
| `gs_tri_to_strip` | GS `Triangles -> Strip(3)` | 173 | 44.8 ms | 42.3 ms | 35.2 ms | `(191,64,128,255)` 完全一致 | **PASS** |
| `gs_pts_to_quad` | GS `Points -> Strip(4)` | 173 | 42.7 ms | 41.6 ms | 38.5 ms | `(64,191,128,255)` 完全一致 | **PASS** |
| `large_alu_2k` | 长直线 ALU 链 | 2,120 | 52.1 ms | 54.4 ms | 40.8 ms | `(129,130,42,255)` 完全一致 | **PASS** |
| `large_alu_5k` | 长直线 ALU 链 | 5,240 | 92.1 ms | 97.4 ms | 78.7 ms | `(129,129,84,255)` 完全一致 | **PASS** |
| `large_alu_15k` | 长直线 ALU 链 | 15,080 | 266.2 ms | 280.7 ms | 245.9 ms | `(129,129,123,255)` 完全一致 | **PASS** |
| `large_alu_30k` | 长直线 ALU 链 | 30,200 | 716.5 ms | 730.3 ms | 648.2 ms | `(129,129,128,255)` 完全一致 | **PASS** |
| `large_alu_50k` | 长直线 ALU 链 | 50,120 | 1,650.5 ms | 1,692.5 ms | 1,536.1 ms | `(129,129,129,255)` 完全一致 | **PASS** |
| `large_alu_80k` | 超大 ALU（~320 KB SPIR-V） | **80,120** | 4,534.1 ms | 4,466.9 ms | 4,169.0 ms | `(129,129,129,255)` 完全一致 | **PASS** |
| `large_cfg_20blk` | 20 个菱形 `if/else` + `OpPhi` | 985 | 25.6 ms | 25.5 ms | 21.9 ms | `(65,192,129,255)` 完全一致 | **PASS** |
| `large_cfg_50blk` | 50 个菱形 `if/else` + `OpPhi` | 2,155 | 31.4 ms | 31.6 ms | 24.3 ms | `(66,193,129,255)` 完全一致 | **PASS** |
| `large_cfg_100blk` | 100 个菱形 `if/else` + `OpPhi` | 4,105 | 41.1 ms | 41.9 ms | 31.3 ms | `(67,195,131,255)` 完全一致 | **PASS** |
| `large_cfg_250blk` | 250 个菱形 `if/else` + `OpPhi` | 9,955 | 72.6 ms | 66.6 ms | 60.7 ms | `(72,199,136,255)` 完全一致 | **PASS** |
| `large_cfg_500blk` | 500 个菱形 `if/else` + `OpPhi` | **19,705** | 116.5 ms | 117.8 ms | 102.6 ms | `(80,208,144,255)` 完全一致 | **PASS** |

- **汇总**：全部 4 种优化档位均达到 **14 / 14 PASS，0 FAIL，0 CRASH**。
- **内核日志检查（`dmesg`）**：全程 **0 条 `hvgr` GPU Fault / Page Fault / Hang 告警**。

### 2.6 `probe_hidden_exts`（`libhvgr.so` 隐藏扩展边界探测）
实测向 `libhvgr.so` 查询并尝试开启 8 项未公开宣布的扩展：

| 扩展 | `GetPhysicalDeviceFeatures2` 识别情况 | `vkCreateDevice` 结果 |
|---|---|---|
| `VK_EXT_transform_feedback` | 识别并返回 `xfb=1, maxBuffers=4, maxStride=512, draw=0` | `VkResult = -7`（拒绝） |
| `VK_KHR_dynamic_rendering` | 未识别 | `VkResult = -7`（拒绝） |
| `VK_EXT_extended_dynamic_state` / `2` | 未识别 | `VkResult = -7`（拒绝） |
| `VK_EXT_line_rasterization` | 未识别 | `VkResult = -7`（拒绝） |
| `VK_KHR_maintenance4` | 未识别 | `VkResult = -7`（拒绝） |
| `VK_KHR_copy_commands2` / `VK_EXT_private_data` | 未识别 | `VkResult = -7`（拒绝） |

**架构启示**：原厂 `libhvgr.so` B250 在 `vkCreateDevice` 处严格拦截未通告扩展，因此 Phase 1–3 不依赖任何未文档化的“隐藏扩展白嫖”，而是走最稳健、完全可控的 **KosmicKrisp 路线**：基于 Mesa `vk_runtime` + `NIR` + `libpoly` + `vk_meta` + `vk_wsi` 在开源上层完整实现 Vulkan 1.3+ 扩展，后端仅消耗 `libhvgr.so` 稳定暴露的 Vulkan 1.2 核心子集 + `cmpbe` FS Pass 8 `OPTIMIZATION_LEVEL=1` 驯服垫片。

---

## 3. Phase 0.5 补充硬件探测（Tessellation + VS-BDA 读写实测）

为落实路线 A 精简架构（彻底砍掉 `libpoly` 与 `NIR -> SPIR-V`），通过 [test_vk_tess_vsstore.c](../phase0/test_vk_tess_vsstore.c) 在 Lavapipe（规范金标准）与 Maleoon 910 硬件上完成了 4 项关键验证（同样先经 Lavapipe 4/4 通过再上真机，全程零崩溃）：

| 测试用例 | 探测目的 | Lavapipe 参考结果 | Maleoon 910 (`OPT=2`) | Maleoon 910 (`OPT=1 FS P8`) | 结论 |
|---|---|---|---|---|---|
| `tess_tri_subdiv` | 原生 `VS -> TCS -> TES -> FS` 曲面细分（`TessLevel=4.0`，输出重心坐标颜色） | `px=(126,65,65,255)` | `47.6 ms`, `px=(126,65,65,255)` | `42.3 ms`, `px=(126,65,65,255)` | **PASS（逐位一致）** |
| `vs_bda_load` | VS 内经 PushConstant 传 `PhysicalStorageBuffer`（BDA）零 VBO 拉取顶点（**无需 `Int64`**） | `px=(126,65,65,255)` | `26.9 ms`, `px=(126,65,65,255)` | `20.7 ms`, `px=(126,65,65,255)` | **PASS（逐位一致）** |
| `vs_bda_store` | 在 `vertexPipelineStoresAndAtomics = FALSE` 下，VS 经 BDA 直写内存 | `[0x12340000, 0x12340001, 0x12340002]` | `23.1 ms`, `[0x12340000, 0x12340001, 0x12340002]` | `17.3 ms`, `[0x12340000, 0x12340001, 0x12340002]` | **PASS（精确写出）** |
| `vs_ssbo_store` | 在 `vertexPipelineStoresAndAtomics = FALSE` 下，VS 经经典 SSBO 直写内存 | `[0x56780000, 0x56780001, 0x56780002]` | `26.4 ms`, `[0x56780000, 0x56780001, 0x56780002]` | `21.3 ms`, `[0x56780000, 0x56780001, 0x56780002]` | **PASS（精确写出）** |

**对 Phase 1–2 架构的决定性拍板**：
1. **彻底砍掉 `libpoly` 与 `mesa_clc`**：原厂硬件 `geometryShader`（Phase 0 2/2 PASS）与 `tessellationShader`（Phase 0.5 1/1 PASS）均实机位级精确工作、零崩溃。
2. **`VK_EXT_vertex_attribute_divisor` 路径实锤**：通过 PushConstant 传递 BDA 指针在 VS 中直接拉取顶点，**不需要 `shaderInt64`，不额外占用 Descriptor Set**（规避 `maxBoundDescriptorSets = 6` 限制）。
3. **`VK_EXT_transform_feedback` 最简路径实锤**：尽管 `libhvgr.so` 声明 `vertexPipelineStoresAndAtomics = FALSE`，Maleoon 910 硬件与 BiSheng 编译器均原生支持 VS 经 BDA（`PhysicalStorageBuffer`）直写主机可见内存！Phase 2 只需约 ~300 行 `SPIRV-Tools` VS-BDA 输出改写即可落地 XFB，**完全无需额外 Compute 旁路**。

---

## 4. Phase 0 / 0.5 门控裁决与 Phase 1 准备事项

| 门控项 | 目标标准 | 实测结果 | 结论 |
|---|---|---|---|
| Varying 归零修复 | 确定性定位并根治 `es2gears` 黑屏 | 定位到 BiSheng FS Pass 8 `-O2`，覆写 `OPT=1` 后 `5/5` + `10/10` + `100/100` 全过 | **PASS** |
| 着色器批量正确性 | >= 95% 通过且零崩溃 | **100 / 100 PASS**，0 链接失败，0 崩溃，0 内核错误 | **PASS** |
| Vulkan Geometry Shader | 硬件正确编译与绘制 | `Triangles->Strip` 与 `Points->Quad` 像素与 Lavapipe 逐位一致 | **PASS** |
| 超大着色器稳定性 | 无低阈值 `SIGSEGV` 崩溃 | 直线 ALU 压测至 **80,120 words (~320 KB)**、CFG 压测至 **500 块**均零崩溃通过 | **PASS** |
| 扩展边界摸底 | 明确原厂暴露与上层补齐边界 | 明确 8 项隐藏扩展被 `vkCreateDevice` 拒绝，确定 Phase 1–3 由 Mesa runtime 补齐 | **PASS** |

**裁决**：**Phase 0 全面通过（GO）**，可进入 Phase 1（拉取 Mesa `26.3.x` 源码树，搭建 `src/vulkan/maleoon` Vulkan-on-Vulkan ICD 骨架并接入 `vk_wsi` / `vk_sync` / `cmpbe` 垫片）。

### 进入 Phase 1 前的编译环境依赖提醒
当前主机尚未安装 `g++`、`meson`、`ninja`、`glslangValidator`、`spirv-tools`（仅安装了 `gcc`、`python3`）。由于本机为 8 GiB RAM，若在 Phase 1–3 编译 Mesa（尤其是启用 `libpoly` / `mesa_clc` 时），推荐：
- 在一台 x86_64 Linux 主机上交叉编译（或使用 `dnf` 安装本机 `gcc-c++ meson ninja-build ...` 并配置足够 swap，仅构建 `-Dvulkan-drivers=maleoon -Dgallium-drivers=zink` 精简目标）。

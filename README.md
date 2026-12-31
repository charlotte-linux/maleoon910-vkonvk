# maleoon910-vkonvk

面向海思麒麟 9000C（Maleoon 910 / `hvgr_v200`）的开源 **Vulkan 1.4-on-Vulkan 1.2** 单文件 Mesa ICD 驱动，让原生 **Mesa Zink**（OpenGL 4.0 Core/Compat + OpenGL ES 3.2）与 **Vulkan 1.4** 桌面生态直接运行在标准主线 Linux（如 Fedora 45 + KDE Plasma 6 Wayland）上，彻底摆脱专有兼容层。

Open-source single-file **Vulkan 1.4-on-Vulkan 1.2** Mesa ICD wrapper for Huawei HiSilicon **Maleoon 910** (`hvgr_v200`, Kirin 9000C), enabling pure upstream **Mesa Zink** (OpenGL 4.0 + OpenGL ES 3.2) and native **Vulkan 1.4** on mainline Linux Wayland desktops without modifying or redistributing proprietary vendor binaries.

---

## 核心特性

- **完整 Vulkan 1.4.304 核心支持**：在闭源 Vulkan 1.2 `libhvgr.so` 之上实现全部 Vulkan 1.4 必需特性与入口（`push_descriptor` 持久化按 DSL 池复用、`map_memory2`、`maintenance5/6`、`load_store_op_none`、`index_type_uint8`、`global_priority`、`line_rasterization`、`dynamic_rendering` / `local_read`、`vertex_attribute_divisor`、`shader_expect_assume`、`shader_float_controls2`、`shader_subgroup_rotate`）。
- **纯上游 Mesa Zink 全系统桌面**：
  - 支持 **OpenGL 4.0 (Core / Compatibility)** 与 **OpenGL ES 3.2**，`ZINK_DEBUG=optimal_keys` 零告警。
  - 原生 Wayland WSI / Kopper 与无侵入 `/usr/share/drirc.d/90-maleoon910-zink.conf`（基于 `kernel_driver="hisi-dpu"`），保持 `/usr/bin/kwin_wayland` 100% 原版 RPM（保留 `cap_sys_nice=ep`）。
  - 零拷贝 CMA scanout 分配（适配无 SMMU 的 `charlotte-dpu`）+ **双向硬件 `hvgr_timeline` `sync_file` DMA-BUF 隐式同步桥接**（支持低延迟原生 `MAILBOX` 且无闪屏）。
  - 针对非交换式 UMA 显存实施 1/3 RAM 堆上限约束，防止多进程 Wayland 桌面内存膨胀。
- **纯 C 内置 SPIR-V 二进制变换器（`maleoon_spirv.c`）**：
  - 全局剥离 `OpName`/`OpMemberName`（解锁原厂 BiSheng **OPT=2** 全速编译与低显存占用）。
  - 自动修复 BiSheng 编译器缺陷：单非零纹理通道 DCE 锚定、`OpImageSampleProj*` 显式投影除法降级（根治 Qt6 次像素文字发紫）、GS/TCS/TES `gl_PerVertex` 包装与标量 `Position` 合并。
  - VS-BDA 模拟 `vertex_attribute_divisor` / `transform_feedback`、TBDR `subpassInput` 模拟 `dualSrcBlend` / `logicOp`。
  - SPIR-V 1.6→1.4 与 Vulkan 1.4 指令降级（`OpTerminateInvocation`、`OpAssumeTrueKHR`、`OpExpectKHR`、`FPFastMath*`、`OpGroupNonUniformRotateKHR` → 原生 `OpGroupNonUniformShuffle`）。
- **GPU Compute BC1–BC7 硬解（`maleoon_bc.c`）**：7 条内置计算着色器管线覆盖全部 16 种 BC 格式（含 sRGB 与 HDR BC6H），`test_vk_bc` **17/17 PASS**。
- **零 LLVM / 零闭源分发**：基于 Mesa 26.3.2 源码树构建单文件 `libvulkan_maleoon910.so`（~3 MiB），通过 `RTLD_LOCAL | RTLD_DEEPBIND` 隔离加载原厂 `libhvgr.so`，绝不修改 `/usr/lib64/maleoon910/`。

---

## 阶段进展与文档

| 阶段 | 状态 | 关键成果 | 报告 |
| --- | --- | --- | --- |
| Phase 0 / 0.5 | 完成 | BiSheng 编译器探查、100 组着色器 + 80k-word 大 SPIR-V、Tessellation 与 VS-BDA 硬件门控 | [PHASE0-REPORT.md](docs/PHASE0-REPORT.md) |
| Phase 1 | 完成 | 单文件 Mesa 26.3 ICD、原生 Wayland WSI & Kopper 打通 | [PHASE1-REPORT.md](docs/PHASE1-REPORT.md) |
| Phase 2 | 完成 | 10 段 SPIR-V 变换器、GLES 3.2 + Desktop OpenGL 4.0 Core/Compat 解锁（8/8 PASS） | [PHASE2-REPORT.md](docs/PHASE2-REPORT.md) |
| Phase 3 | 完成 | Vulkan 1.3、原生硬件 EDS1/EDS2、GPU Compute BC1–BC7（17/17 PASS）、RPM 打包与无侵入安装器 | [PHASE3-REPORT.md](docs/PHASE3-REPORT.md) |
| Phase 4（桌面与 1.4） | 完成 | **完整 Vulkan 1.4.304**（`test_vk14_features` 10/10 PASS）、纯 Mesa Zink Plasma 6 Wayland 实机稳定桌面、BiSheng OPT=2 + 硬件 CRC + `optimal_keys`、双向硬件 DMA-BUF `sync_file` 隐式同步与原生 `MAILBOX` | [ROADMAP.md](docs/ROADMAP.md) |

---

## 目录结构

- `src/vulkan/maleoon/`：单文件 Mesa 26.3 Vulkan 1.4 ICD 源码（含 `maleoon_spirv.c` 变换器、`maleoon_bc.c` + `shaders/bc*.comp` GPU Compute BC1–BC7 解码器，MIT 许可）
- `scripts/`：Mesa 树自动接线（`setup_mesa_tree.py`）、原厂隔离副本准备（`setup_phase0_work.py`）、开发期启动脚本（`run_zink.sh`）、原子系统安装器（`install_system.sh`）、全系统纯 Zink 切换器（`switch_system_zink.sh`）
- `packaging/`：Fedora/RPM 打包配置（`maleoon910-vkonvk.spec`，零闭源二进制分发）
- `phase0/`：硬件探针、BiSheng 选项垫片、BC1–BC7 16 格式套件、Vulkan 1.4 10 项一致性套件（`test_vk14_features.c`）与 100 组着色器回归集
- `docs/`：路线图与各阶段实测报告

---

## 快速构建与测试

```bash
# 1. 自动浅克隆 Mesa 26.3.2 到 git 忽略的 work/mesa，构建单文件 libvulkan_maleoon910.so（零 LLVM）
make icd

# 2. 运行全部 9 组无缓存 ICD 回归（含 GLES 3.2/GL 4.0、BC1–BC7 16 格式、Vulkan 1.4 10 项套件）
MESA_SHADER_CACHE_DISABLE=1 make test-icd

# 3. 含 100 组着色器 llvmpipe 金标准对照的完整回归
make test-icd-full

# 4. 开发期独立运行原生 Vulkan 1.4 与 Zink OpenGL 4.0 / GLES 3.2 Wayland 应用
./scripts/run_zink.sh vulkaninfo --summary
./scripts/run_zink.sh eglinfo -p wayland -B
./scripts/run_zink.sh vkmark --winsys wayland
./scripts/run_zink.sh glmark2-wayland

# 5. 无侵入原子安装到系统 /usr/lib64/maleoon910-vkonvk/（绝不修改 /usr/lib64/maleoon910/）
sudo ./scripts/install_system.sh
maleoon-zink eglinfo -p wayland -B
```

---

## 声明

- 本仓库**不包含任何华为/海思专有闭源库二进制或固件**；所有实验与构建均在本地 git 忽略目录 `work/` 中对原厂库的只读副本操作，**绝不修改系统 `/usr/lib64/maleoon910/`**。
- 本项目源码以 [MIT License](LICENSE) 开源发布。

# maleoon910-vkonvk

面向海思麒麟 9000C（Maleoon 910 / `hvgr_v200`）的 Mesa Vulkan-on-Vulkan 分层驱动研发仓库。

目标是在零硬件逆向的前提下，采用 **路线 A（基于 Mesa 26.3 `src/vulkan/wrapper` 思路构建单文件 Vulkan ICD，零 LLVM / 零 `mesa_clc` / 零 `libpoly`）**，以上游 Mesa `vk_wsi` 替换残缺原厂 WSI 解锁原生 Wayland 与 Kopper，后端通过 `RTLD_LOCAL | RTLD_DEEPBIND` 隔离调用原厂 `libhvgr.so` Vulkan 1.2 核心子集并自动应用 BiSheng FS Pass 8 `OPTIMIZATION_LEVEL=1` 驯服，内置纯 C 定点二进制 SPIR-V 变换器补齐缺失扩展，从而让原版 **Mesa Zink**（OpenGL ES 3.2 + 桌面 OpenGL 4.0 Core/Compat）及原生 Vulkan 生态稳定运行在标准 Linux 桌面上。

## 当前进度

- **Phase 0（已完成）**：完成 BiSheng 编译器驯服与 100 组着色器 + 80k-word 超大 SPIR-V + 硬件 GS 门控验证（[PHASE0-REPORT.md](docs/PHASE0-REPORT.md)）。
- **Phase 0.5（已完成）**：实机位级验证原生 Tessellation 与 VS-BDA 读写，拍板砍掉 `libpoly` 与 Compute XFB 旁路（见 [PHASE0-REPORT.md](docs/PHASE0-REPORT.md) 第 3 节）。
- **Phase 1（已完成）**：落地单文件 Mesa 26.3.2 ICD `libvulkan_maleoon910.so`（代码+数据 2.77 MiB，零 LLVM），打通原生 Wayland WSI（`vkcube --wsi wayland`）与 **Kopper**（`es2gears_wayland` 无需 `LIBGL_KOPPER_DISABLE=1`、无需自定义 Vulkan Layer），全量 7 组回归 100% 通过（[PHASE1-REPORT.md](docs/PHASE1-REPORT.md)）。
- **Phase 2（已完成）**：内置纯 C 10 段 SPIR-V 二进制变换器（`maleoon_spirv.c`），落地 `OpName` 全局剥离、GS/TCS/TES `gl_PerVertex` 包装与标量 `Position` 合并、VS-BDA `vertex_attribute_divisor` / `transform_feedback`、TBDR `subpassInput` `dualSrcBlend` / `logicOp`、原生 1024 线程 Compute 与轻扩展，正式解锁 **OpenGL ES 3.2 (`GLSL ES 3.20`) + Desktop OpenGL 4.0 Core/Compat (`GLSL 4.00`)**（0 条 Zink 基础告警），8 项 Phase 2 一致性套件 **8/8 PASS**、全量 8 组回归全绿（[PHASE2-REPORT.md](docs/PHASE2-REPORT.md)）。
- **Phase 3（下一步）**：移植 BC1–BC7 Compute 纹理解码（`textureCompressionBC`）、按需补齐 `extended_dynamic_state`、验收 KWin 6 / Firefox / OBS / Xwayland Glamor / Flatpak 并完成打包。

## 目录结构

- `src/vulkan/maleoon/`：Phase 1+ 单文件 Mesa 26.3 Vulkan-on-Vulkan ICD 源码（含 `maleoon_spirv.c` 变换器，MIT 许可）
- `scripts/`：Mesa 树自动接线（`setup_mesa_tree.py`）、原厂隔离副本准备（`setup_phase0_work.py`）、一键启动脚本（`run_zink.sh`、`run_zink_phase0.sh`）
- `phase0/`：Phase 0 / 0.5 硬件门控、BiSheng 选项垫片、Phase 2 GLES 3.2/GL 4.0 一致性测试与全量回归集
- `docs/`：路线图与各阶段实测报告（[ROADMAP.md](docs/ROADMAP.md)、[PHASE0-REPORT.md](docs/PHASE0-REPORT.md)、[PHASE1-REPORT.md](docs/PHASE1-REPORT.md)、[PHASE2-REPORT.md](docs/PHASE2-REPORT.md)）

## 快速上手（Phase 2 单文件 ICD + OpenGL 4.0 / GLES 3.2 + Wayland Kopper）

```bash
# 1. 自动浅克隆 Mesa 26.3.2 到 git 忽略的 work/mesa，构建单文件 libvulkan_maleoon910.so（零 LLVM）
make icd

# 2. 运行全部 8 组 ICD 回归（vulkaninfo + varying + 10 组着色器 + GL4.0 Compat + Vulkan GS/80k + Tess/BDA + Phase 2 GLES 3.2/GL 4.0 + 100 组批量压测）
make test-icd-full

# 3. 零环境变量 hack 直接运行原生 Vulkan 与 Zink OpenGL 4.0 / GLES 3.2 Wayland Kopper 应用
./scripts/run_zink.sh eglinfo -p wayland -B
./scripts/run_zink.sh vkcube --wsi wayland --c 60
./scripts/run_zink.sh es2gears_wayland
```

### Phase 0 基线对照（可选）

```bash
make test-quick   # 快速门控测试
make test         # 含 100 组着色器金标准对照的完整 Phase 0 测试
```

## 声明

- 本仓库**不包含任何华为/海思专有闭源库二进制或固件**；所有实验与构建均在本地 git 忽略目录 `work/` 中对原厂库的只读副本操作，**绝不修改系统 `/usr/lib64/maleoon910/`**。

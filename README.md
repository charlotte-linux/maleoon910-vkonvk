# maleoon910-vkonvk

面向海思麒麟 9000C（Maleoon 910 / `hvgr_v200`）的 Mesa Vulkan-on-Vulkan 分层驱动研发仓库。

目标是在零硬件逆向的前提下，采用 **路线 A（基于 Mesa 26.3 `src/vulkan/wrapper` 思路构建单文件 Vulkan ICD，零 LLVM / 零 `mesa_clc` / 零 `libpoly`）**，以上游 Mesa `vk_wsi` 替换残缺原厂 WSI 解锁原生 Wayland 与 Kopper，后端通过 `RTLD_LOCAL | RTLD_DEEPBIND` 隔离调用原厂 `libhvgr.so` Vulkan 1.2 核心子集并自动应用 BiSheng FS Pass 8 `OPTIMIZATION_LEVEL=1` 驯服，按需用 `SPIRV-Tools` 补齐缺失扩展，从而让原版 **Mesa Zink**（OpenGL ES 3.2 + 桌面 OpenGL 3.3 Core）及原生 Vulkan 生态稳定运行在标准 Linux 桌面上。

## 当前进度

- **Phase 0（已完成）**：完成 BiSheng 编译器驯服与 100 组着色器 + 80k-word 超大 SPIR-V + 硬件 GS 门控验证（[PHASE0-REPORT.md](docs/PHASE0-REPORT.md)）。
- **Phase 0.5（已完成）**：实机位级验证原生 Tessellation 与 VS-BDA 读写，拍板砍掉 `libpoly` 与 Compute XFB 旁路（见 [PHASE0-REPORT.md](docs/PHASE0-REPORT.md) 第 3 节）。
- **Phase 1（已完成）**：落地单文件 Mesa 26.3.2 ICD `libvulkan_maleoon910.so`（代码+数据 2.77 MiB，零 LLVM），打通原生 Wayland WSI（`vkcube --wsi wayland`）与 **Kopper**（`es2gears_wayland` 无需 `LIBGL_KOPPER_DISABLE=1`、无需自定义 Vulkan Layer），全量 7 组回归 100% 通过（[PHASE1-REPORT.md](docs/PHASE1-REPORT.md)）。
- **Phase 2（下一步）**：接入 `SPIRV-Tools` 补齐 `vertex_attribute_divisor`、`transform_feedback`（VS-BDA）、Zink GS `gl_PerVertex` 包装、`dualSrcBlend`/`logicOp` 及轻扩展，解锁 OpenGL ES 3.2 与桌面 OpenGL 3.3 Core。

## 目录结构

- `src/vulkan/maleoon/`：Phase 1+ 单文件 Mesa 26.3 Vulkan-on-Vulkan ICD 源码（MIT 许可）
- `scripts/`：Mesa 树自动接线（`setup_mesa_tree.py`）、原厂隔离副本准备（`setup_phase0_work.py`）、一键启动脚本（`run_zink.sh`、`run_zink_phase0.sh`）
- `phase0/`：Phase 0 / 0.5 硬件门控、BiSheng 选项垫片与全量回归测试集
- `docs/`：路线图与各阶段实测报告（[ROADMAP.md](docs/ROADMAP.md)、[PHASE0-REPORT.md](docs/PHASE0-REPORT.md)、[PHASE1-REPORT.md](docs/PHASE1-REPORT.md)）

## 快速上手（Phase 1 单文件 ICD + Wayland Kopper）

```bash
# 1. 自动浅克隆 Mesa 26.3.2 到 git 忽略的 work/mesa，构建单文件 libvulkan_maleoon910.so（零 LLVM）
make icd

# 2. 运行全部 7 组 Phase 1 ICD 回归（vulkaninfo + varying + 10 组着色器 + GL2.1 + Vulkan GS/80k + Tess/BDA + 100 组批量压测）
make test-icd-full

# 3. 零环境变量 hack 直接运行原生 Vulkan 与 Zink Wayland Kopper 应用
./scripts/run_zink.sh vulkaninfo --summary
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

# maleoon910-vkonvk

面向海思麒麟 9000C（Maleoon 910 / `hvgr_v200`）的 Mesa Vulkan-on-Vulkan 分层驱动研发仓库。

目标是在零硬件逆向的前提下，采用 **路线 A（基于 Mesa 26.3 `src/vulkan/wrapper` 改制单文件 Vulkan 1.3 ICD，零 LLVM / 零 `mesa_clc`）**，通过上游 `vk_wsi` 解锁 Kopper，后端隔离调用原厂 `libhvgr.so` Vulkan 1.2 核心子集并精准驯服 `libbishenggpucompiler_v200.so.15`，按需使用 `SPIRV-Tools` 定向补齐缺失扩展，从而让上游原版 **Mesa Zink**（OpenGL ES 3.2 + 桌面 OpenGL 3.3 Core）及原生 Vulkan 生态稳定运行在标准 Linux 桌面上。

## 目录结构

- `phase0/`：Phase 0 / 0.5 硬件门控与能力探测（`cmpbe` 编译器选项拦截垫片、Vulkan ICD 隔离垫片、Phase 0 Zink 桥接层、隐藏扩展探测、varying 归零复现、100 组批量回归、直连 Vulkan GS / Tess / VS-BDA 读写与 80k-word 超大着色器压测）
- `docs/`：路线图与各阶段实测报告（见 [ROADMAP.md](docs/ROADMAP.md)、[PHASE0-REPORT.md](docs/PHASE0-REPORT.md)）
- `scripts/`：隔离副本准备脚本（`setup_phase0_work.py`）与一键运行脚本（`run_zink_phase0.sh`）

## Phase 0 快速复现

```bash
# 1. 在 git 忽略的 work/ 目录生成隔离副本并编译全部垫片与测试程序（不触碰系统 /usr/lib64/maleoon910/）
make phase0

# 2. 运行快速门控测试（varying 复现 + 10 组着色器 + GL2.1 图元 + Vulkan GS & 80k 超大 FS 压测）
make test-quick

# 3. 运行含 100 组着色器对比 llvmpipe 金标准的完整 Phase 0 回归
make test

# 4. 直接使用修复后的 Phase 0 Zink 栈运行图形程序（如 es2gears_wayland 彩色旋转齿轮）
./scripts/run_zink_phase0.sh es2gears_wayland
```

## 声明

- 本仓库**不包含任何华为/海思专有闭源库二进制或固件**；所有实验均在本地忽略目录 `work/` 中对原厂库的只读副本操作，不修改系统 `/usr/lib64/maleoon910/`。

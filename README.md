# maleoon910-vkonvk

面向海思麒麟 9000C（华为 **Maleoon 910 / `hvgr_v200`**）的开源 **Vulkan 1.4-on-Vulkan 1.2** 单文件 Mesa ICD 驱动，让原生 **Mesa Zink**（OpenGL 4.0 Core/Compat + OpenGL ES 3.2）与 **Vulkan 1.4** 桌面生态直接运行在标准主线 Linux（Fedora、Debian/Ubuntu、Arch Linux ARM）上，彻底摆脱专有 GLES 兼容层。

Open-source single-file **Vulkan 1.4-on-Vulkan 1.2** Mesa ICD wrapper for Huawei HiSilicon **Maleoon 910** (`hvgr_v200`, Kirin 9000C), enabling pure upstream **Mesa Zink** (OpenGL 4.0 + OpenGL ES 3.2) and native **Vulkan 1.4** on mainline Linux Wayland desktops without modifying or redistributing proprietary vendor binaries.

---

## 核心特性

- **完整 Vulkan 1.4.304 核心支持**：在闭源 Vulkan 1.2 `libhvgr.so` 之上实现全部 Vulkan 1.4 必需特性与入口（`push_descriptor` 持久化按 DSL 池复用、`map_memory2`、`maintenance5/6`、`load_store_op_none`、`index_type_uint8`、`global_priority`、`line_rasterization`、`dynamic_rendering` / `local_read`、`vertex_attribute_divisor`、`shader_expect_assume`、`shader_float_controls2`、`shader_subgroup_rotate`）。
- **纯上游 Mesa Zink 全系统桌面**：
  - 支持 **OpenGL 4.0 (Core / Compatibility)** 与 **OpenGL ES 3.2**，`ZINK_DEBUG=optimal_keys` 零告警。
  - 原生 Wayland WSI / Kopper 与无侵入 `/usr/share/drirc.d/90-maleoon910-zink.conf`（基于 `kernel_driver="hisi-dpu"`），保持 `/usr/bin/kwin_wayland` 100% 原版包（保留 `cap_sys_nice=ep`）。
  - 零拷贝 CMA scanout 分配（适配无 SMMU 的 `charlotte-dpu`）+ **双向硬件 `hvgr_timeline` `sync_file` DMA-BUF 隐式同步桥接**（支持低延迟原生 `MAILBOX` 且无闪屏）。
  - 针对非交换式 UMA 显存实施 1/3 RAM 堆上限约束，防止多进程 Wayland 桌面内存膨胀。
- **纯 C 零依赖 SPIR-V 二进制变换器（`maleoon_spirv.c`）**：
  - 全局剥离 `OpName`/`OpMemberName`（解锁原厂 BiSheng **OPT=2** 全速编译与低显存占用）。
  - 自动修复 BiSheng 编译器缺陷：单非零纹理通道 DCE 锚定、`OpImageSampleProj*` 显式投影除法降级（根治 Qt6 次像素文字发紫）、GS/TCS/TES `gl_PerVertex` 包装与标量 `Position` 合并。
  - VS-BDA 模拟 `vertex_attribute_divisor` / `transform_feedback`、TBDR `subpassInput` 模拟 `dualSrcBlend` / `logicOp`。
  - SPIR-V 1.6→1.4 与 Vulkan 1.4 指令降级（`OpTerminateInvocation`、`OpAssumeTrueKHR`、`OpExpectKHR`、`FPFastMath*`、`OpGroupNonUniformRotateKHR` → 原生 `OpGroupNonUniformShuffle`）。
- **GPU Compute BC1–BC7 硬解（`maleoon_bc.c`）**：7 条内置计算着色器管线覆盖全部 16 种 BC 格式（含 sRGB 与 HDR BC6H），`test_vk_bc` **17/17 PASS**。
- **零 LLVM / 零闭源分发 / 零 `ld.so.conf.d` 遮蔽**：构建产物为纯开源单文件 `libvulkan_maleoon910_vkonvk.so`（~3 MiB），预加载同目录 `libmaleoon_cmpbe_shim_v200.so.15` 并通过 `RTLD_LOCAL | RTLD_DEEPBIND` 隔离加载原厂 `libhvgr.so` 副本，绝不修改 `/usr/lib*/maleoon910/`。

---

## 快速上手（完整安装与使用指南）

### 第 1 步：准备底层内核与原厂固件（一次性）

使用前需要系统已具备以下两个底层组件（**不需要**安装 `maleoon910-wayland-compat`）：

1. **主线内核与 GPU 内核模块**：安装 [charlotte-linux/linux-kirin9000c-lts](https://github.com/charlotte-linux/linux-kirin9000c-lts)（已内置最新版 [kirin9000c-hvgr-dkms](https://github.com/charlotte-linux/kirin9000c-hvgr-dkms)，请确保版本包含 `sameva` 死锁与显存回收修复）。
2. **提取原厂固件与用户态库**：使用 [charlotte-linux/maleoon910-firmware-extractor](https://github.com/charlotte-linux/maleoon910-firmware-extractor) 从你本人合法拥有的麒麟 9000C 原厂系统提取并安装 `jmcp_riscv_cf.bin`、`libhvgr.so`、`libbishenggpucompiler_v200.so.15` 及 `/dev/hvgr0` udev 规则。
   > 若系统此前已装过 `maleoon910-wayland-compat`，`/usr/lib*/maleoon910/` 中已有所需原厂库，可直接跳过本步。

### 第 2 步：安装 `maleoon910-vkonvk`

#### 方式 A：直接下载预编译安装包（推荐，零编译）

从本仓库 [Releases 页面](https://github.com/charlotte-linux/maleoon910-vkonvk/releases) 下载对应发行版的安装包（由 GitHub Actions 原生 ARM64 自动构建，零闭源二进制）：

- **Fedora / RHEL（RPM）**：
  ```bash
  sudo dnf install ./maleoon910-vkonvk-*.aarch64.rpm
  ```
- **Debian 13 / Ubuntu 24.04+（DEB）**：
  ```bash
  sudo apt install ./maleoon910-vkonvk_*_arm64.deb
  ```
- **Arch Linux ARM**：
  ```bash
  sudo pacman -U ./maleoon910-vkonvk-*-aarch64.pkg.tar.zst
  ```

#### 方式 B：从源码本地编译安装

需先安装：`meson`（≥ 1.5）、`ninja`、`gcc`、`g++`、`python3`、`python3-mako`、`python3-yaml`、`glslang`（`glslangValidator`）、`libdrm-devel`、`wayland-devel`、`libxcb-devel`、`mesa-dri-drivers`。

```bash
git clone https://github.com/charlotte-linux/maleoon910-vkonvk.git
cd maleoon910-vkonvk
make dist-libs
sudo ./scripts/install_system.sh
```

> 若你是**先装本包、后跑 `maleoon910-firmware-extractor`**，补跑一次同步命令即可：
> ```bash
> sudo maleoon-vkonvk-sync-vendor
> ```

---

### 第 3 步：选择使用方式（两种模式二选一）

安装完本包后，**默认不会改动现有桌面配置**（如果装了兼容层，桌面仍默认走兼容层）。你可以先用模式 A 验证，确认满意后再用模式 B 切全系统。

#### 模式 A：单应用按需启动（零改动系统默认桌面）

任意需要走纯 Mesa Zink + Vulkan 1.4 的程序，直接在命令前加 `maleoon-zink`：

```bash
# 1. 验证 Vulkan 1.4.304 与 OpenGL 4.0 / GLES 3.2 正常点亮
maleoon-zink vulkaninfo --summary
maleoon-zink eglinfo -p wayland -B

# 2. 运行任意 Wayland / OpenGL / Vulkan 应用或跑分
maleoon-zink glmark2-wayland
maleoon-zink vkmark --winsys wayland
maleoon-zink firefox
maleoon-zink obs
```

预期输出中应能看到：
- `vulkaninfo`：`deviceName = Maleoon 910 (vkonvk)`，`apiVersion = 1.4.304`
- `eglinfo`：`OpenGL core profile version: 4.0 (Core Profile) Mesa ...`、`OpenGL ES profile version: OpenGL ES 3.2 Mesa ...`，渲染器为 `zink Vulkan 1.4(Maleoon 910 (vkonvk) ...)`

#### 模式 B：全系统桌面切换为纯 Mesa Zink（推荐日常使用）

如果你希望 **KDE Plasma 6 / GNOME / KWin / Firefox / Chromium / Qt6 / GTK4 / Xwayland Glamor / Flatpak** 整个桌面原生跑在纯上游 Mesa Zink + Vulkan 1.4 下（彻底告别兼容层，无需每次加 `maleoon-zink` 前缀）：

```bash
# 1. 切换全系统默认为纯 Mesa Zink（会自动备份兼容层入口文件，绝不删除原厂库）
sudo maleoon-zink-switch enable

# 2. 重启或重新登录 Wayland 会话后验证（无需再加 maleoon-zink 前缀）
vulkaninfo --summary
eglinfo -p wayland -B
```

查看状态或随时一键回滚回兼容层：

```bash
# 查看当前生效的图形模式
maleoon-zink-switch status

# 一键还原回 maleoon910-wayland-compat（即使桌面黑屏也可切 Ctrl+Alt+F3 TTY 执行）
sudo maleoon-zink-switch restore
```

> **安全试用模式**：第一次切换如果担心黑屏，可用 `sudo maleoon-zink-switch test 300`（开启 300 秒自动回滚看门狗），重启进桌面确认正常后运行 `sudo maleoon-zink-switch confirm` 关闭自动回滚。

---

### 常见问题与提示

1. **同时装着 `maleoon910-wayland-compat` 会冲突吗？**
   - 仅安装本包、未执行 `maleoon-zink-switch enable` 时：**无文件冲突、无 `ldconfig` 遮蔽**，桌面保持兼容层不变；但未指定 `VK_DRIVER_FILES` 的原生 Vulkan 程序会枚举出两张卡（兼容层 1.2 排在前面），使用 `maleoon-zink <程序>` 或切换至模式 B 即可解决。
   - 若未来执行 `dnf/apt upgrade maleoon910-wayland-compat`，兼容层包可能会把被屏蔽的入口文件恢复回来，重新跑一遍 `sudo maleoon-zink-switch enable` 即可。
2. **Chromium / Electron 在 Wayland 下无法启动或闪退？**
   - 部分发行版（如 Fedora 45）的 Chromium 默认用 GTK3 插件会触发 Wayland 崩溃，添加 `--gtk-version=4`（或在 `~/.config/chromium-flags.conf` 写入 `--gtk-version=4`）即可。
3. **KWin 桌面手感优化（可选）**：
   - 在 `~/.config/kwinrc` 的 `[Compositing]` 下设置 `LatencyPolicy=Low` 可进一步降低桌面合成延迟。
4. **卸载**：
   - 若曾切到全系统 Zink 且系统还保留兼容层，建议先 `sudo maleoon-zink-switch restore`。
   - 包管理器安装：`sudo dnf remove maleoon910-vkonvk` / `sudo apt remove maleoon910-vkonvk` / `sudo pacman -R maleoon910-vkonvk`。
   - 源码脚本安装：`sudo ./scripts/install_system.sh --uninstall`。

---

## 阶段进展与文档

| 阶段 | 状态 | 关键成果 | 报告 |
| --- | --- | --- | --- |
| Phase 0 / 0.5 | 完成 | BiSheng 编译器探查、100 组着色器 + 80k-word 大 SPIR-V、Tessellation 与 VS-BDA 硬件门控 | [PHASE0-REPORT.md](docs/PHASE0-REPORT.md) |
| Phase 1 | 完成 | 单文件 Mesa 26.3 ICD、原生 Wayland WSI & Kopper 打通 | [PHASE1-REPORT.md](docs/PHASE1-REPORT.md) |
| Phase 2 | 完成 | 10 段 SPIR-V 变换器、GLES 3.2 + Desktop OpenGL 4.0 Core/Compat 解锁（8/8 PASS） | [PHASE2-REPORT.md](docs/PHASE2-REPORT.md) |
| Phase 3 | 完成 | Vulkan 1.3、原生硬件 EDS1/EDS2、GPU Compute BC1–BC7（17/17 PASS）、RPM 打包与无侵入安装器 | [PHASE3-REPORT.md](docs/PHASE3-REPORT.md) |
| Phase 4（桌面与 1.4） | 完成 | **完整 Vulkan 1.4.304**（`test_vk14_features` 10/10 PASS）、纯 Mesa Zink Plasma 6 Wayland 实机稳定桌面、BiSheng OPT=2 + 硬件 CRC + `optimal_keys`、双向硬件 DMA-BUF `sync_file` 隐式同步、原生 `MAILBOX` 与全平台 CI 发包 | [ROADMAP.md](docs/ROADMAP.md) |

---

## 开发者构建、打包与回归测试

```bash
# 1. 本地开发构建（同时在 work/ 中准备隔离版 libhvgr.so 供测试脚本使用）
make icd

# 2. 运行全部 9 组无缓存 ICD 回归（含 GLES 3.2/GL 4.0、BC1–BC7 16 格式、Vulkan 1.4 10 项套件）
MESA_SHADER_CACHE_DISABLE=1 make test-icd

# 3. 含 100 组着色器 llvmpipe 金标准对照的完整回归
make test-icd-full

# 4. 不安装到系统，直接在本地 work/ 沙箱试跑应用
./scripts/run_zink.sh vulkaninfo --summary
./scripts/run_zink.sh eglinfo -p wayland -B

# 5. 纯净编译并本地打包 RPM / DEB / Arch（不依赖本机原厂库）
make dist-libs MESA_BUILDTYPE=release
FORMATS="rpm deb arch" ./packaging/build-packages.sh
```

### 目录结构

- `src/vulkan/maleoon/`：单文件 Mesa 26.3 Vulkan 1.4 ICD 源码（含 `maleoon_spirv.c`、`maleoon_bc.c` + `shaders/bc*.comp`）
- `scripts/`：Mesa 树自动接线（`setup_mesa_tree.py`）、原厂库同步（`sync_vendor_libhvgr.sh`）、原子安装器（`install_system.sh`）、全系统纯 Zink 切换器（`switch_system_zink.sh`）、开发期沙箱运行脚本（`run_zink.sh`）
- `packaging/`：RPM spec（`maleoon910-vkonvk.spec`）与统一多格式打包脚本（`build-packages.sh`）
- `.github/workflows/build-packages.yml`：GitHub Actions 原生 ARM64 自动打包（RPM / DEB / Arch）与 Release 发布工作流
- `phase0/`：硬件探针、BiSheng 选项垫片、BC1–BC7 16 格式套件、Vulkan 1.4 10 项一致性套件（`test_vk14_features.c`）与 100 组着色器回归集
- `docs/`：路线图与各阶段实测报告

---

## 致谢与借鉴项目

本项目在架构选型、基础设施复用与关键特性实现上直接复用或借鉴了以下开源项目与规范（特此区分**直接复用**、**架构借鉴**与**本项目独立实现**）：

### 1. 直接复用组件与代码模板
- **[Mesa 3D](https://gitlab.freedesktop.org/mesa/mesa)（26.3.2，MIT）**：
  - 直接作为构建宿主与公共运行时，复用 `src/vulkan/runtime/`（`vk_runtime`、分发调度、通用 Vulkan 1.3/1.4 入口、`vk_sync`）、`src/vulkan/wsi/`（原生 Wayland/X11 Swapchain 与 Kopper 支持，彻底绕过原厂损坏的 WSI）以及 `src/gallium/drivers/zink/`（发行版原版 Mesa Zink）。
  - [maleoon_trampolines_gen.py](src/vulkan/maleoon/maleoon_trampolines_gen.py) 基于 Mesa 上游 Intel 编写的 `vk_dispatch_trampolines_gen.py`（`Copyright © 2020 Intel Corporation`, MIT）改制，用于根据 `vk.xml` 自动生成 `physical_device` 与 `device` 的透传跳板表。
- **`charlotte-linux` 组织内配套项目**：
  - [linux-kirin9000c-lts](https://github.com/charlotte-linux/linux-kirin9000c-lts) / [kirin9000c-hvgr-dkms](https://github.com/charlotte-linux/kirin9000c-hvgr-dkms)：提供 Linux 6.18 主线内核态 `/dev/hvgr0` 驱动、DMA-BUF / `sync_file` 基础设施、本轮联动修复的 `sameva` AB-BA 死锁与 `0x6f00000000` 显存泄漏补丁，以及同款原生 ARM64 RPM/DEB/Arch CI 打包体系。
  - [maleoon910-firmware-extractor](https://github.com/charlotte-linux/maleoon910-firmware-extractor) / [maleoon910-wayland-compat](https://github.com/charlotte-linux/maleoon910-wayland-compat)：提供中立的原厂固件/用户态库本地提取工具，并沿用了早期对 `libhvgr.so` `OPAQUE_FD == dma-buf`、`DRM_FORMAT_MOD_LINEAR` 约束及 `charlotte-dpu` 无 SMMU CMA scanout 需求的实测结论。

### 2. 架构与算法思路借鉴
- **[leegao/bionic-vulkan-wrapper](https://github.com/leegao/bionic-vulkan-wrapper) 与 [xMeM/mesa](https://github.com/xMeM/mesa)（`src/vulkan/wrapper`，MIT）**：
  - 借鉴了「单文件 Mesa Vulkan-on-Vulkan 包装 ICD + `vk.xml` 自动跳板 + 底层 `dlopen` 隔离闭源驱动 + GPU Compute 实时解压 BC 纹理」的整体架构范式（未直接复制其源码或着色器，所有 `maleoon_*.c` 与 BC 着色器均按 Maleoon 910 硬件边界独立重写）。
- **[Google ANGLE](https://chromium.googlesource.com/angle/angle)（`spv_utils`）**：
  - 借鉴了在 SPIR-V 字节码层直接做定点重写（而不引入完整 NIR 往返与 LLVM 依赖）来模拟 `VK_EXT_transform_feedback` 与 `VK_EXT_vertex_attribute_divisor` 的工程思路。
- **[Blender](https://projects.blender.org/blender/blender)（`VKRenderPassFallback`）**：
  - 参考了 `VK_KHR_dynamic_rendering` 到传统 `VkRenderPass` / `VkFramebuffer` 的键值哈希缓存映射与 Depth/Stencil/Resolve 附件处理设计。
- **Mesa [KosmicKrisp](https://gitlab.freedesktop.org/mesa/mesa) / [Honeykrisp](https://gitlab.freedesktop.org/mesa/mesa) / [PanVK](https://gitlab.freedesktop.org/mesa/mesa)**：
  - 在路线调研阶段借鉴了现代 Mesa Vulkan 驱动如何利用 `vk_runtime`、`vk_meta` 与 TBDR `subpassInput` 补齐缺失扩展的经验；并基于实机压测主动舍弃了重型的 `libpoly` + `mesa_clc` + LLVM 路径，换取 8 GiB RAM 本机可秒级迭代的零 LLVM 轻量化方案。

### 3. 规范与数据表参考
- **Khronos Vulkan 1.4.304 规范、SPIR-V 1.6 规范与 Data Format Specification 1.3**（以及 **Mesa BPTC** 参考表）：用于实现 [maleoon_spirv.c](src/vulkan/maleoon/maleoon_spirv.c) 中的指令编解码/降级逻辑，以及 [shaders/bc6h.comp](src/vulkan/maleoon/shaders/bc6h.comp)、[shaders/bc7.comp](src/vulkan/maleoon/shaders/bc7.comp) 中的 BC6H/BC7 分区、锚点与权重查表。

### 4. 本项目独立自研部分
- 零外部依赖的纯 C SPIR-V 二进制变换器 [maleoon_spirv.c](src/vulkan/maleoon/maleoon_spirv.c)（含 BiSheng `OPT=2` 解锁、单通道纹理 DCE 锚定、`OpImageSampleProj*` 投影除法降级、VS-BDA `divisor`/XFB、TBDR `subpassInput` `dualSrcBlend`/`logicOp`、Vulkan 1.4 `OpGroupNonUniformRotateKHR` 降级等全部 10+ 段 Pass）。
- 适配 Maleoon 910（无 `shaderInt64`、使用 `GL_EXT_buffer_reference_uvec2`）的全 16 格式 GPU Compute BC1–BC7 解码管线 [maleoon_bc.c](src/vulkan/maleoon/maleoon_bc.c) 与 `shaders/bc*.comp`。
- `libbishenggpucompiler_v200.so.15` 编译选项探针与 `RTLD_LOCAL | RTLD_DEEPBIND` + 兄弟库预加载隔离机制。
- 面向无 `DRM_CAP_SYNCOBJ` 平台的双向硬件 `hvgr_timeline` `sync_file` DMA-BUF 隐式同步桥接、持久化 per-DSL `push_descriptor` 缓存池与零拷贝 CMA scanout 适配。

---

## 声明

- 本仓库与 GitHub Release 发布的安装包**均不包含任何华为/海思专有闭源库二进制或固件**；所有实验与构建均在本地 git 忽略目录 `work/` 中操作，**绝不修改系统 `/usr/lib*/maleoon910/`**。
- 本项目源码以 [MIT License](LICENSE) 开源发布。

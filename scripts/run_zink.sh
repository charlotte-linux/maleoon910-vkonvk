#!/usr/bin/env bash
# Launch any OpenGL / OpenGL ES / Vulkan application on the maleoon-vkonvk
# single-file Mesa ICD (no VK_LAYER_MALEOON_zink, no LIBGL_KOPPER_DISABLE).
#
# Usage:
#   ./scripts/run_zink.sh es2gears_wayland
#   ./scripts/run_zink.sh glxgears
#   ./scripts/run_zink.sh vkcube-wayland
#   ./scripts/run_zink.sh vulkaninfo --summary

set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK_DIR="$REPO_DIR/work"
VENDOR_DIR="${MALEOON_VENDOR_DIR:-/usr/lib64/maleoon910}"

if [[ $# -lt 1 ]]; then
    echo "Usage: $0 <command> [args...]" >&2
    exit 1
fi

if [[ ! -f "$WORK_DIR/libvulkan_maleoon910.so" || ! -f "$WORK_DIR/maleoon_vkonvk_icd.json" ]]; then
    echo "[run_zink] Building libvulkan_maleoon910.so first..." >&2
    make -C "$REPO_DIR" icd
fi

export LD_LIBRARY_PATH="$WORK_DIR:$VENDOR_DIR${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export VK_DRIVER_FILES="$WORK_DIR/maleoon_vkonvk_icd.json"
export MESA_LOADER_DRIVER_OVERRIDE="zink"
export __EGL_VENDOR_LIBRARY_FILENAMES="/usr/share/glvnd/egl_vendor.d/50_mesa.json"

exec "$@"

#!/usr/bin/env bash
# Launch an OpenGL / OpenGL ES application on Mesa Zink backed by the
# Phase 0 Maleoon 910 stack with the BiSheng FS Pass 8 OPTIMIZATION_LEVEL=1 fix.
#
# Usage:
#   ./scripts/run_zink_phase0.sh es2gears_wayland
#   ./scripts/run_zink_phase0.sh ./phase0/bin/test_varying_repro
#
# Optional env overrides:
#   MALEOON_OPT_LEVEL=1      (default: 1; set to 2 to reproduce baseline bug)
#   MALEOON_VENDOR_DIR=...   (default: /usr/lib64/maleoon910)

set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK_DIR="$REPO_DIR/work"
VENDOR_DIR="${MALEOON_VENDOR_DIR:-/usr/lib64/maleoon910}"
OPT_LEVEL="${MALEOON_OPT_LEVEL:-1}"

if [[ $# -lt 1 ]]; then
    echo "Usage: $0 <command> [args...]" >&2
    echo "Example: $0 es2gears_wayland" >&2
    exit 1
fi

if [[ ! -f "$WORK_DIR/libhvgr.so" || ! -f "$WORK_DIR/libmaleoon_cmpbe_shim_v200.so.15" || \
      ! -f "$WORK_DIR/libvulkan_phase0.so" || ! -f "$WORK_DIR/libVkLayer_maleoon_zink.so" ]]; then
    echo "[run_zink_phase0] Building work/ shims first..." >&2
    make -C "$REPO_DIR" work
fi

export LD_LIBRARY_PATH="$WORK_DIR:$VENDOR_DIR${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export VK_DRIVER_FILES="$WORK_DIR/maleoon_phase0_icd.json"
export VK_ADD_LAYER_PATH="$WORK_DIR"
export VK_INSTANCE_LAYERS="VK_LAYER_MALEOON_zink"
export MESA_LOADER_DRIVER_OVERRIDE="zink"
export __EGL_VENDOR_LIBRARY_FILENAMES="/usr/share/glvnd/egl_vendor.d/50_mesa.json"

# Fix BiSheng Pass 8 (BIR -> MBS2) FS -O2 varying miscompilation while keeping VS at -O2
export CMPBE_SHIM_PASS_FILTER="${CMPBE_SHIM_PASS_FILTER:-8}"
export CMPBE_SHIM_OPT_IDX="${CMPBE_SHIM_OPT_IDX:-0}"
export CMPBE_SHIM_OVERRIDES="${CMPBE_SHIM_OVERRIDES:-OPTIMIZATION_LEVEL=$OPT_LEVEL}"

exec "$@"

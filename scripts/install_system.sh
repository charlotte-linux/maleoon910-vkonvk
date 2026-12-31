#!/usr/bin/env bash
# Non-destructive system installer for maleoon910-vkonvk.
# Installs into /usr/lib64/maleoon910-vkonvk/ (NEVER modifies /usr/lib64/maleoon910/).
#
# Usage:
#   sudo ./scripts/install_system.sh            # install ICD + maleoon-zink launcher
#   sudo ./scripts/install_system.sh --uninstall

set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK_DIR="$REPO_DIR/work"
VENDOR_DIR="${MALEOON_VENDOR_DIR:-/usr/lib64/maleoon910}"
PREFIX_DIR="${DESTDIR:-}/usr"
LIB_DIR="$PREFIX_DIR/lib64/maleoon910-vkonvk"
ICD_DIR="$PREFIX_DIR/share/vulkan/icd.d"
BIN_DIR="$PREFIX_DIR/bin"

if [[ "${1:-}" == "--uninstall" ]]; then
    echo "[maleoon-vkonvk] Uninstalling from $LIB_DIR, $ICD_DIR, $BIN_DIR ..."
    rm -rf "$LIB_DIR"
    rm -f "$ICD_DIR/maleoon910_vkonvk_icd.json"
    rm -f "$BIN_DIR/maleoon-zink"
    echo "[maleoon-vkonvk] Uninstalled cleanly (/usr/lib64/maleoon910 untouched)."
    exit 0
fi

if [[ ! -f "$WORK_DIR/libvulkan_maleoon910.so" || ! -f "$WORK_DIR/libmaleoon_cmpbe_shim_v200.so.15" ]]; then
    echo "[maleoon-vkonvk] ERROR: Build first with 'make icd' before running install_system.sh." >&2
    exit 1
fi

if [[ ! -f "$VENDOR_DIR/libhvgr.so" ]]; then
    echo "[maleoon-vkonvk] ERROR: Vendor library $VENDOR_DIR/libhvgr.so not found." >&2
    exit 1
fi

if ! command -v patchelf >/dev/null 2>&1; then
    echo "[maleoon-vkonvk] ERROR: patchelf is required to wire host-local libhvgr.so copy." >&2
    exit 1
fi

install -d "$LIB_DIR" "$ICD_DIR" "$BIN_DIR"
install -m 755 "$WORK_DIR/libvulkan_maleoon910.so" "$LIB_DIR/libvulkan_maleoon910_vkonvk.so"
install -m 755 "$WORK_DIR/libmaleoon_cmpbe_shim_v200.so.15" "$LIB_DIR/libmaleoon_cmpbe_shim_v200.so.15"

# Create host-local patchelf copy of libhvgr.so so BiSheng FS Pass 8 -O1 shim loads
# automatically without modifying /usr/lib64/maleoon910/.
cp -f "$VENDOR_DIR/libhvgr.so" "$LIB_DIR/libhvgr.so"
chmod 755 "$LIB_DIR/libhvgr.so"
patchelf --replace-needed libcmpbe_v200.so.15 libmaleoon_cmpbe_shim_v200.so.15 "$LIB_DIR/libhvgr.so"
patchelf --set-rpath "\$ORIGIN:$VENDOR_DIR" "$LIB_DIR/libhvgr.so"
patchelf --set-rpath "\$ORIGIN:$VENDOR_DIR" "$LIB_DIR/libvulkan_maleoon910_vkonvk.so"
patchelf --set-rpath "$VENDOR_DIR" "$LIB_DIR/libmaleoon_cmpbe_shim_v200.so.15"

cat > "$ICD_DIR/maleoon910_vkonvk_icd.json" << 'EOF'
{
    "file_format_version": "1.0.0",
    "ICD": {
        "library_path": "/usr/lib64/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so",
        "api_version": "1.3.250"
    }
}
EOF
chmod 644 "$ICD_DIR/maleoon910_vkonvk_icd.json"

cat > "$BIN_DIR/maleoon-zink" << 'EOF'
#!/usr/bin/env bash
# Launch any OpenGL / OpenGL ES / Vulkan application on Maleoon 910 (Vulkan 1.3 + Mesa Zink).
set -euo pipefail
export VK_DRIVER_FILES="/usr/share/vulkan/icd.d/maleoon910_vkonvk_icd.json"
export MESA_LOADER_DRIVER_OVERRIDE="zink"
export __EGL_VENDOR_LIBRARY_FILENAMES="/usr/share/glvnd/egl_vendor.d/50_mesa.json"
exec "$@"
EOF
chmod 755 "$BIN_DIR/maleoon-zink"

echo "[maleoon-vkonvk] Installed cleanly:"
echo "  ICD lib : $LIB_DIR/libvulkan_maleoon910_vkonvk.so"
echo "  ICD JSON: $ICD_DIR/maleoon910_vkonvk_icd.json"
echo "  Launcher: $BIN_DIR/maleoon-zink"
echo "  Try: maleoon-zink eglinfo -p wayland -B"

#!/usr/bin/env bash
# Non-destructive system installer for maleoon910-vkonvk.
# Installs into /usr/lib64/maleoon910-vkonvk/ (NEVER modifies /usr/lib64/maleoon910/).
# Zero patchelf dependency: uses in-place equal-length ELF .dynstr DT_NEEDED redirect.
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
LDCONF_FILE="${DESTDIR:-}/etc/ld.so.conf.d/98-maleoon910-vkonvk.conf"

if [[ "${1:-}" == "--uninstall" ]]; then
    echo "[maleoon-vkonvk] Uninstalling from $LIB_DIR, $ICD_DIR, $BIN_DIR ..."
    rm -rf "$LIB_DIR"
    rm -f "$ICD_DIR/maleoon910_vkonvk_icd.json"
    rm -f "$BIN_DIR/maleoon-zink"
    rm -f "$LDCONF_FILE"
    [[ -z "${DESTDIR:-}" ]] && ldconfig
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

install -d "$LIB_DIR" "$ICD_DIR" "$BIN_DIR"
# Use atomic temp-file + rename for all shared libraries so live GUI processes
# (kwin_wayland, plasmashell, browsers) holding mmap() on the old inode never hit SIGBUS.
install -m 755 "$WORK_DIR/libvulkan_maleoon910.so" "$LIB_DIR/.libvulkan_maleoon910_vkonvk.so.tmp.$$"
mv -f "$LIB_DIR/.libvulkan_maleoon910_vkonvk.so.tmp.$$" "$LIB_DIR/libvulkan_maleoon910_vkonvk.so"
install -m 755 "$WORK_DIR/libmaleoon_cmpbe_shim_v200.so.15" "$LIB_DIR/.libmaleoon_cmpbe_shim_v200.so.15.tmp.$$"
mv -f "$LIB_DIR/.libmaleoon_cmpbe_shim_v200.so.15.tmp.$$" "$LIB_DIR/libmaleoon_cmpbe_shim_v200.so.15"

# Create host-local DT_NEEDED-redirected copy of libhvgr.so atomically (never overwrite in-place!)
python3 - "$VENDOR_DIR/libhvgr.so" "$LIB_DIR/libhvgr.so" << 'PYEOF'
import os, sys
src, dst = sys.argv[1], sys.argv[2]
old = b"libbishenggpucompiler_v200.so.15\x00"
new = b"libmaleoon_cmpbe_shim_v200.so.15\x00"
assert len(old) == len(new) == 33
with open(src, "rb") as f:
    raw = f.read()
if old not in raw:
    sys.exit(f"ERROR: {old!r} not found in {src}")
patched = raw.replace(old, new)
if os.path.exists(dst):
    try:
        with open(dst, "rb") as f:
            if f.read() == patched:
                sys.exit(0)
    except OSError:
        pass
tmp = f"{dst}.tmp.{os.getpid()}"
with open(tmp, "wb") as f:
    f.write(patched)
os.chmod(tmp, 0o755)
os.replace(tmp, dst)
PYEOF

# Remove legacy ld.so.conf.d entry and ldconfig-created SONAME symlink so
# /usr/lib64/maleoon910-vkonvk/libhvgr.so never shadows /usr/lib64/maleoon910/libhvgr.so.
# maleoon_vendor_init() preloads sibling libmaleoon_cmpbe_shim_v200.so.15 directly via dlopen().
if [[ -f "$LDCONF_FILE" || -L "$LIB_DIR/libvulkan_maleoon910.so" ]]; then
    rm -f "$LDCONF_FILE" "$LIB_DIR/libvulkan_maleoon910.so"
    [[ -z "${DESTDIR:-}" ]] && ldconfig
fi

cat > "$ICD_DIR/maleoon910_vkonvk_icd.json" << 'EOF'
{
    "file_format_version": "1.0.0",
    "ICD": {
        "library_path": "/usr/lib64/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so",
        "api_version": "1.4.304"
    }
}
EOF
chmod 644 "$ICD_DIR/maleoon910_vkonvk_icd.json"

cat > "$BIN_DIR/maleoon-zink" << 'EOF'
#!/usr/bin/env bash
# Launch any OpenGL / OpenGL ES / Vulkan / Wayland compositor on pure Mesa Zink + Maleoon 910 Vulkan 1.4.
set -euo pipefail
export VK_DRIVER_FILES="/usr/share/vulkan/icd.d/maleoon910_vkonvk_icd.json"
export MESA_LOADER_DRIVER_OVERRIDE="zink"
export GBM_BACKEND="dri"
export __EGL_VENDOR_LIBRARY_FILENAMES="/usr/share/glvnd/egl_vendor.d/50_mesa.json"
exec "$@"
EOF
chmod 755 "$BIN_DIR/maleoon-zink"

echo "[maleoon-vkonvk] Installed cleanly (zero ld.so.conf.d shadowing):"
echo "  ICD lib : $LIB_DIR/libvulkan_maleoon910_vkonvk.so"
echo "  ICD JSON: $ICD_DIR/maleoon910_vkonvk_icd.json"
echo "  Launcher: $BIN_DIR/maleoon-zink"
echo "  Try: maleoon-zink eglinfo -p gbm -B"

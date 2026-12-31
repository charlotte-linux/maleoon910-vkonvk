#!/usr/bin/env bash
# Prepare the host-local DT_NEEDED-redirected copy of libhvgr.so inside
# <libdir>/maleoon910-vkonvk/ without modifying /usr/lib64/maleoon910/ or
# redistributing any proprietary vendor files.
#
# Automatically run by RPM/DEB/Arch package install hooks, and safe to re-run
# manually after extracting vendor libraries via maleoon910-firmware-extractor.
set -euo pipefail

DEST_DIR="${1:-}"
if [[ -z "$DEST_DIR" ]]; then
    for d in \
        /usr/lib64/maleoon910-vkonvk \
        /usr/lib/aarch64-linux-gnu/maleoon910-vkonvk \
        /usr/lib/maleoon910-vkonvk; do
        if [[ -f "$d/libvulkan_maleoon910_vkonvk.so" ]]; then
            DEST_DIR="$d"
            break
        fi
    done
fi

if [[ -z "$DEST_DIR" || ! -d "$DEST_DIR" ]]; then
    echo "[maleoon-vkonvk] ERROR: Could not locate installed maleoon910-vkonvk library directory." >&2
    exit 1
fi

SRC_HVGR="${MALEOON_VENDOR_HVGR:-}"
if [[ -z "$SRC_HVGR" ]]; then
    for cand in \
        /usr/lib64/maleoon910/libhvgr.so \
        /usr/lib/aarch64-linux-gnu/maleoon910/libhvgr.so \
        /usr/lib/maleoon910/libhvgr.so; do
        if [[ -f "$cand" ]]; then
            SRC_HVGR="$cand"
            break
        fi
    done
fi

if [[ -z "$SRC_HVGR" || ! -f "$SRC_HVGR" ]]; then
    echo "[maleoon-vkonvk] NOTE: Vendor libhvgr.so not found yet under /usr/lib*/maleoon910/."
    echo "[maleoon-vkonvk] Extract firmware & vendor libs via https://github.com/charlotte-linux/maleoon910-firmware-extractor"
    echo "[maleoon-vkonvk] then run: sudo maleoon-vkonvk-sync-vendor"
    exit 0
fi

python3 - "$SRC_HVGR" "$DEST_DIR/libhvgr.so" << 'PYEOF'
import os, sys

src, dst = sys.argv[1], sys.argv[2]
with open(src, "rb") as f:
    raw = f.read()

# Redirect BiSheng compiler to our sibling cmpbe shim, and restore stock
# libwayland-client/libdrm DT_NEEDED if the source was patched by compat layer.
repls = [
    (b"libbishenggpucompiler_v200.so.15\x00", b"libmaleoon_cmpbe_shim_v200.so.15\x00"),
    (b"libmaleoon_wl_cli.so.0\x00",           b"libwayland-client.so.0\x00"),
    (b"libm_drm.so\x00",                     b"libdrm.so.2\x00"),
]
patched = raw
for old, new in repls:
    assert len(old) == len(new)
    if old in patched:
        patched = patched.replace(old, new)

if os.path.exists(dst):
    try:
        with open(dst, "rb") as f:
            if f.read() == patched:
                print(f"[maleoon-vkonvk] Vendor copy already up to date: {dst}")
                sys.exit(0)
    except OSError:
        pass

tmp = f"{dst}.tmp.{os.getpid()}"
with open(tmp, "wb") as f:
    f.write(patched)
os.chmod(tmp, 0o755)
os.replace(tmp, dst)
print(f"[maleoon-vkonvk] Synced isolated vendor backend: {dst} <- {src}")
PYEOF

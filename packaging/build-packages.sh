#!/usr/bin/env bash
# Build clean-room distributable RPM (Fedora), DEB (Debian/Ubuntu), and
# Arch Linux ARM (.pkg.tar.zst) packages for maleoon910-vkonvk.
# Zero proprietary Huawei/HiSilicon vendor binaries are included in any package.
#
# Usage:
#   PKG_VERSION=0.4.0 PKG_RELEASE=1 ./packaging/build-packages.sh
#   FORMATS="rpm deb arch" DIST_DIR=./dist ./packaging/build-packages.sh
set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK_DIR="${WORK_DIR:-$REPO_DIR/work}"
DIST_DIR="${DIST_DIR:-$REPO_DIR/dist}"
PKG_VERSION="${PKG_VERSION:-0.4.0}"
PKG_RELEASE="${PKG_RELEASE:-1}"
FORMATS="${FORMATS:-rpm deb arch}"

ICD_SO="$WORK_DIR/libvulkan_maleoon910.so"
SHIM_SO="$WORK_DIR/libmaleoon_cmpbe_shim_v200.so.15"

if [[ ! -f "$ICD_SO" || ! -f "$SHIM_SO" ]]; then
    echo "[pkg] ERROR: Missing $ICD_SO or $SHIM_SO. Run 'make dist-libs' first." >&2
    exit 1
fi

STAGE_BIN="$(mktemp -d /tmp/maleoon910-vkonvk-pkg.XXXXXX)"
trap 'rm -rf "$STAGE_BIN"' EXIT

cp -f "$ICD_SO" "$STAGE_BIN/libvulkan_maleoon910_vkonvk.so"
cp -f "$SHIM_SO" "$STAGE_BIN/libmaleoon_cmpbe_shim_v200.so.15"
if command -v strip >/dev/null 2>&1; then
    strip --strip-unneeded "$STAGE_BIN/libvulkan_maleoon910_vkonvk.so" "$STAGE_BIN/libmaleoon_cmpbe_shim_v200.so.15"
fi
chmod 755 "$STAGE_BIN/libvulkan_maleoon910_vkonvk.so" "$STAGE_BIN/libmaleoon_cmpbe_shim_v200.so.15"

mkdir -p "$DIST_DIR"

write_launcher() {
    local dst="$1"
    cat > "$dst" << 'EOF'
#!/usr/bin/env bash
# Launch any OpenGL / OpenGL ES / Vulkan / Wayland app on pure Mesa Zink + Maleoon 910 Vulkan 1.4.
set -euo pipefail
export VK_DRIVER_FILES="/usr/share/vulkan/icd.d/maleoon910_vkonvk_icd.json"
export MESA_LOADER_DRIVER_OVERRIDE="zink"
export GBM_BACKEND="dri"
export __EGL_VENDOR_LIBRARY_FILENAMES="/usr/share/glvnd/egl_vendor.d/50_mesa.json"
exec "$@"
EOF
    chmod 755 "$dst"
}

write_icd_json() {
    local dst="$1" libdir="$2"
    cat > "$dst" << EOF
{
    "file_format_version": "1.0.0",
    "ICD": {
        "library_path": "${libdir}/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so",
        "api_version": "1.4.304"
    }
}
EOF
    chmod 644 "$dst"
}

build_rpm() {
    if ! command -v rpmbuild >/dev/null 2>&1; then
        echo "[pkg] ERROR: rpmbuild not found." >&2
        exit 1
    fi
    local topdir="$STAGE_BIN/rpmbuild"
    mkdir -p "$topdir"/{BUILD,RPMS,SOURCES,SPECS,SRPMS}
    cp -f "$STAGE_BIN/libvulkan_maleoon910_vkonvk.so" "$topdir/SOURCES/"
    cp -f "$STAGE_BIN/libmaleoon_cmpbe_shim_v200.so.15" "$topdir/SOURCES/"
    cp -f "$REPO_DIR/scripts/sync_vendor_libhvgr.sh" "$topdir/SOURCES/maleoon-vkonvk-sync-vendor"
    cp -f "$REPO_DIR/scripts/switch_system_zink.sh" "$topdir/SOURCES/maleoon-zink-switch"
    cp -f "$REPO_DIR/README.md" "$topdir/SOURCES/README.md"
    cp -f "$REPO_DIR/LICENSE" "$topdir/SOURCES/LICENSE"
    cp -f "$REPO_DIR/packaging/maleoon910-vkonvk.spec" "$topdir/SPECS/"

    rpmbuild \
        --define "_topdir $topdir" \
        --define "_libdir /usr/lib64" \
        --define "_pkg_version $PKG_VERSION" \
        --define "_pkg_release $PKG_RELEASE" \
        --define "dist %{nil}" \
        -bb "$topdir/SPECS/maleoon910-vkonvk.spec"

    local out_rpm="$DIST_DIR/maleoon910-vkonvk-${PKG_VERSION}-${PKG_RELEASE}.aarch64.rpm"
    cp -f "$topdir"/RPMS/aarch64/maleoon910-vkonvk-*.rpm "$out_rpm"
    echo "[pkg] Created: $out_rpm"
}

build_deb() {
    if ! command -v dpkg-deb >/dev/null 2>&1; then
        echo "[pkg] ERROR: dpkg-deb not found." >&2
        exit 1
    fi
    local root="$STAGE_BIN/debroot"
    local libdir="/usr/lib/aarch64-linux-gnu"
    rm -rf "$root"
    mkdir -p \
        "$root/DEBIAN" \
        "${root}${libdir}/maleoon910-vkonvk" \
        "$root/usr/share/vulkan/icd.d" \
        "$root/usr/bin" \
        "$root/usr/share/doc/maleoon910-vkonvk"

    install -m 755 "$STAGE_BIN/libvulkan_maleoon910_vkonvk.so" \
        "${root}${libdir}/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so"
    install -m 755 "$STAGE_BIN/libmaleoon_cmpbe_shim_v200.so.15" \
        "${root}${libdir}/maleoon910-vkonvk/libmaleoon_cmpbe_shim_v200.so.15"
    write_icd_json "$root/usr/share/vulkan/icd.d/maleoon910_vkonvk_icd.json" "$libdir"
    write_launcher "$root/usr/bin/maleoon-zink"
    install -m 755 "$REPO_DIR/scripts/sync_vendor_libhvgr.sh" "$root/usr/bin/maleoon-vkonvk-sync-vendor"
    install -m 755 "$REPO_DIR/scripts/switch_system_zink.sh" "$root/usr/bin/maleoon-zink-switch"
    install -m 644 "$REPO_DIR/README.md" "$root/usr/share/doc/maleoon910-vkonvk/README.md"
    install -m 644 "$REPO_DIR/LICENSE" "$root/usr/share/doc/maleoon910-vkonvk/copyright"

    local installed_kb
    installed_kb="$(du -sk "$root" | awk '{print $1}')"

    cat > "$root/DEBIAN/control" << EOF
Package: maleoon910-vkonvk
Version: ${PKG_VERSION}-${PKG_RELEASE}
Section: libs
Priority: optional
Architecture: arm64
Depends: libc6 (>= 2.38), libdrm2, libwayland-client0, libvulkan1, libegl-mesa0, libgl1-mesa-dri, python3
Installed-Size: ${installed_kb}
Maintainer: charlotte-linux <https://github.com/charlotte-linux>
Homepage: https://github.com/charlotte-linux/maleoon910-vkonvk
Description: Open-source Vulkan 1.4 ICD wrapper for HiSilicon Maleoon 910 (Mesa Zink)
 Single-file Vulkan 1.4 on Vulkan 1.2 Mesa ICD wrapper for Huawei HiSilicon
 Maleoon 910 (Kirin 9000C / hvgr_v200). Unlocks pure upstream Mesa Zink
 (OpenGL 4.0 Core/Compat + OpenGL ES 3.2) and native Vulkan 1.4 on Wayland
 desktops without redistributing proprietary vendor libraries.
EOF

    cat > "$root/DEBIAN/postinst" << EOF
#!/bin/sh
set -e
rm -f /etc/ld.so.conf.d/98-maleoon910-vkonvk.conf "${libdir}/maleoon910-vkonvk/libvulkan_maleoon910.so"
/usr/bin/maleoon-vkonvk-sync-vendor "${libdir}/maleoon910-vkonvk" || true
/usr/bin/maleoon-zink-switch enable-if-not-disabled || true
ldconfig
EOF

    cat > "$root/DEBIAN/prerm" << EOF
#!/bin/sh
set -e
if [ "\$1" = "remove" ] || [ "\$1" = "purge" ]; then
    /usr/bin/maleoon-zink-switch disable --uninstall || true
    rm -f "${libdir}/maleoon910-vkonvk/libhvgr.so"
fi
EOF

    cat > "$root/DEBIAN/postrm" << 'EOF'
#!/bin/sh
set -e
ldconfig
EOF

    chmod 755 "$root/DEBIAN/postinst" "$root/DEBIAN/prerm" "$root/DEBIAN/postrm"

    local out_deb="$DIST_DIR/maleoon910-vkonvk_${PKG_VERSION}-${PKG_RELEASE}_arm64.deb"
    dpkg-deb --build --root-owner-group "$root" "$out_deb" >/dev/null
    echo "[pkg] Created: $out_deb"
}

build_arch() {
    local root="$STAGE_BIN/archroot"
    local libdir="/usr/lib"
    rm -rf "$root"
    mkdir -p \
        "${root}${libdir}/maleoon910-vkonvk" \
        "$root/usr/share/vulkan/icd.d" \
        "$root/usr/bin" \
        "$root/usr/share/doc/maleoon910-vkonvk" \
        "$root/usr/share/licenses/maleoon910-vkonvk"

    install -m 755 "$STAGE_BIN/libvulkan_maleoon910_vkonvk.so" \
        "${root}${libdir}/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so"
    install -m 755 "$STAGE_BIN/libmaleoon_cmpbe_shim_v200.so.15" \
        "${root}${libdir}/maleoon910-vkonvk/libmaleoon_cmpbe_shim_v200.so.15"
    write_icd_json "$root/usr/share/vulkan/icd.d/maleoon910_vkonvk_icd.json" "$libdir"
    write_launcher "$root/usr/bin/maleoon-zink"
    install -m 755 "$REPO_DIR/scripts/sync_vendor_libhvgr.sh" "$root/usr/bin/maleoon-vkonvk-sync-vendor"
    install -m 755 "$REPO_DIR/scripts/switch_system_zink.sh" "$root/usr/bin/maleoon-zink-switch"
    install -m 644 "$REPO_DIR/README.md" "$root/usr/share/doc/maleoon910-vkonvk/README.md"
    install -m 644 "$REPO_DIR/LICENSE" "$root/usr/share/licenses/maleoon910-vkonvk/LICENSE"

    local builddate size_bytes
    builddate="$(date +%s)"
    size_bytes="$(du -sb "$root/usr" | awk '{print $1}')"

    cat > "$root/.PKGINFO" << EOF
pkgname = maleoon910-vkonvk
pkgbase = maleoon910-vkonvk
pkgver = ${PKG_VERSION}-${PKG_RELEASE}
pkgdesc = Open-source Vulkan 1.4 ICD wrapper for HiSilicon Maleoon 910 (Mesa Zink)
url = https://github.com/charlotte-linux/maleoon910-vkonvk
builddate = ${builddate}
packager = charlotte-linux <https://github.com/charlotte-linux>
size = ${size_bytes}
arch = aarch64
license = MIT
depend = mesa
depend = vulkan-icd-loader
depend = libdrm
depend = wayland
depend = python
optdepend = maleoon910-firmware: extracted Huawei Maleoon 910 GPU firmware and vendor libraries
EOF

    cat > "$root/.INSTALL" << 'EOF'
post_install() {
    rm -f /etc/ld.so.conf.d/98-maleoon910-vkonvk.conf /usr/lib/maleoon910-vkonvk/libvulkan_maleoon910.so
    /usr/bin/maleoon-vkonvk-sync-vendor /usr/lib/maleoon910-vkonvk || true
    /usr/bin/maleoon-zink-switch enable-if-not-disabled || true
    ldconfig
}

post_upgrade() {
    post_install
}

pre_remove() {
    /usr/bin/maleoon-zink-switch disable --uninstall || true
    rm -f /usr/lib/maleoon910-vkonvk/libhvgr.so
}

post_remove() {
    ldconfig
}
EOF

    python3 - "$root" << 'PYEOF'
import gzip, hashlib, os, stat, sys

root = sys.argv[1]
lines = ["#mtree", "/set type=file uid=0 gid=0 mode=644"]

def esc(p):
    return p.replace("\\", "\\134").replace(" ", "\\040")

entries = [".PKGINFO", ".INSTALL"]
for dirpath, dirnames, filenames in os.walk(root):
    dirnames.sort()
    filenames.sort()
    rel_dir = os.path.relpath(dirpath, root)
    if rel_dir != ".":
        entries.append(rel_dir)
    for fn in filenames:
        if rel_dir == "." and fn in (".PKGINFO", ".INSTALL", ".MTREE"):
            continue
        entries.append(os.path.join(rel_dir, fn) if rel_dir != "." else fn)

for rel in entries:
    full = os.path.join(root, rel)
    st = os.lstat(full)
    mode = oct(stat.S_IMODE(st.st_mode))[2:]
    mt = int(st.st_mtime)
    p = "./" + esc(rel)
    if stat.S_ISDIR(st.st_mode):
        lines.append(f"{p} time={mt}.0 mode={mode} type=dir")
    elif stat.S_ISLNK(st.st_mode):
        target = esc(os.readlink(full))
        lines.append(f"{p} time={mt}.0 mode={mode} type=link link={target}")
    else:
        h = hashlib.sha256()
        with open(full, "rb") as f:
            for chunk in iter(lambda: f.read(65536), b""):
                h.update(chunk)
        lines.append(f"{p} time={mt}.0 mode={mode} size={st.st_size} sha256digest={h.hexdigest()}")

with gzip.GzipFile(os.path.join(root, ".MTREE"), mode="wb", mtime=0) as gz:
    gz.write(("\n".join(lines) + "\n").encode("utf-8"))
PYEOF

    local out_pkg="$DIST_DIR/maleoon910-vkonvk-${PKG_VERSION}-${PKG_RELEASE}-aarch64.pkg.tar.zst"
    (
        cd "$root"
        tar --owner=0 --group=0 --numeric-owner -cf - \
            .PKGINFO .MTREE .INSTALL usr \
            | zstd -T0 -15 -q -o "$out_pkg"
    )
    echo "[pkg] Created: $out_pkg"
}

for fmt in $FORMATS; do
    case "$fmt" in
        rpm)  build_rpm ;;
        deb)  build_deb ;;
        arch) build_arch ;;
        *)    echo "[pkg] ERROR: Unknown format '$fmt' (expected: rpm, deb, arch)" >&2; exit 1 ;;
    esac
done

(
    cd "$DIST_DIR"
    rm -f SHA256SUMS.txt
    sha256sum maleoon910-vkonvk* > SHA256SUMS.txt
)
echo ""
echo "[pkg] Packaging complete:"
ls -lh "$DIST_DIR"

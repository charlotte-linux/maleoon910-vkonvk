Name:           maleoon910-vkonvk
Version:        0.4.0
Release:        1%{?dist}
Summary:        Open-source Vulkan 1.4 ICD wrapper for HiSilicon Maleoon 910 (Mesa Zink)

License:        MIT
URL:            https://github.com/charlotte-linux/maleoon910-vkonvk
ExclusiveArch:  aarch64

Requires:       mesa-dri-drivers >= 25.0
Requires:       mesa-libEGL
Requires:       vulkan-loader
Requires:       python3

%description
Single-file Vulkan 1.4 on Vulkan 1.2 ICD (libvulkan_maleoon910_vkonvk.so) for
Huawei HiSilicon Maleoon 910 (Kirin 9000C / hvgr_v200). Enables upstream Mesa
WSI/Kopper, hardware DMA-BUF sync_file implicit sync, native hardware EDS1/EDS2,
GPU Compute BC1-BC7 texture decoding, full Vulkan 1.4 core conformance, and
pure Mesa Zink OpenGL ES 3.2 + OpenGL 4.0 Core/Compatibility support without
modifying or redistributing proprietary vendor libraries.

%install
install -d %{buildroot}%{_libdir}/maleoon910-vkonvk
install -d %{buildroot}%{_datadir}/vulkan/icd.d
install -d %{buildroot}%{_bindir}
install -d %{buildroot}/etc/ld.so.conf.d

install -m 755 %{_sourcedir}/libvulkan_maleoon910.so \
    %{buildroot}%{_libdir}/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so
install -m 755 %{_sourcedir}/libmaleoon_cmpbe_shim_v200.so.15 \
    %{buildroot}%{_libdir}/maleoon910-vkonvk/libmaleoon_cmpbe_shim_v200.so.15

echo "%{_libdir}/maleoon910-vkonvk" > %{buildroot}/etc/ld.so.conf.d/98-maleoon910-vkonvk.conf

cat > %{buildroot}%{_datadir}/vulkan/icd.d/maleoon910_vkonvk_icd.json << 'EOF'
{
    "file_format_version": "1.0.0",
    "ICD": {
        "library_path": "/usr/lib64/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so",
        "api_version": "1.4.304"
    }
}
EOF

cat > %{buildroot}%{_bindir}/maleoon-zink << 'EOF'
#!/usr/bin/env bash
set -euo pipefail
export VK_DRIVER_FILES="/usr/share/vulkan/icd.d/maleoon910_vkonvk_icd.json"
export MESA_LOADER_DRIVER_OVERRIDE="zink"
export GBM_BACKEND="dri"
export __EGL_VENDOR_LIBRARY_FILENAMES="/usr/share/glvnd/egl_vendor.d/50_mesa.json"
exec "$@"
EOF
chmod 755 %{buildroot}%{_bindir}/maleoon-zink

%post
if [ -f /usr/lib64/maleoon910/libhvgr.so ]; then
    python3 - /usr/lib64/maleoon910/libhvgr.so %{_libdir}/maleoon910-vkonvk/libhvgr.so << 'PYEOF'
import shutil, sys
src, dst = sys.argv[1], sys.argv[2]
old = b"libbishenggpucompiler_v200.so.15\x00"
new = b"libmaleoon_cmpbe_shim_v200.so.15\x00"
shutil.copy2(src, dst)
with open(dst, "r+b") as f:
    data = f.read()
    if old in data:
        f.seek(0)
        f.write(data.replace(old, new))
PYEOF
    chmod 755 %{_libdir}/maleoon910-vkonvk/libhvgr.so
fi
/sbin/ldconfig

%preun
if [ "$1" -eq 0 ]; then
    rm -f %{_libdir}/maleoon910-vkonvk/libhvgr.so
fi

%postun -p /sbin/ldconfig

%files
%dir %{_libdir}/maleoon910-vkonvk
%{_libdir}/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so
%{_libdir}/maleoon910-vkonvk/libmaleoon_cmpbe_shim_v200.so.15
%{_datadir}/vulkan/icd.d/maleoon910_vkonvk_icd.json
%{_bindir}/maleoon-zink
/etc/ld.so.conf.d/98-maleoon910-vkonvk.conf

%changelog
* Thu Dec 31 2026 charlotte-linux <dev@charlotte-linux.org> - 0.4.0-1
- Full Vulkan 1.4.304 core conformance (push_descriptor with persistent banks,
  map_memory2, maintenance6, load_store_op_none, index_type_uint8,
  expect_assume, float_controls2, subgroup_rotate).
- Native BiSheng OPT=2 with OpImageSampleProj* lowering, Zink optimal_keys,
  hardware CRC layouts, UMA heap cap, and bidirectional DMA-BUF sync_file bridge.

* Thu Dec 31 2026 charlotte-linux <dev@charlotte-linux.org> - 0.3.0-1
- Phase 3: Vulkan 1.3 promotion, native HW EDS1/EDS2, GPU Compute BC1-BC7,
  WSI SYNC_FD fix, SPIR-V 1.6->1.4 lowering, pure-Python DT_NEEDED wiring,
  and maleoon-zink launcher (GBM_BACKEND=dri + pure Mesa Zink).

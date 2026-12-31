Name:           maleoon910-vkonvk
Version:        0.3.0
Release:        1%{?dist}
Summary:        Open-source Vulkan 1.3 ICD wrapper for HiSilicon Maleoon 910 (Mesa Zink)

License:        MIT
URL:            https://github.com/charlotte-linux/maleoon910-vkonvk
ExclusiveArch:  aarch64

Requires:       mesa-dri-drivers >= 25.0
Requires:       mesa-libEGL
Requires:       vulkan-loader
Requires:       patchelf

%description
Single-file Vulkan 1.3 on Vulkan 1.2 ICD (libvulkan_maleoon910_vkonvk.so) for
Huawei HiSilicon Maleoon 910 (Kirin 9000C / hvgr_v200). Enables upstream Mesa
WSI/Kopper, native hardware EDS1/EDS2, GPU Compute BC1-BC7 texture decoding,
and full Mesa Zink OpenGL ES 3.2 + OpenGL 4.0 Core/Compatibility support
without modifying or redistributing proprietary vendor libraries.

%install
install -d %{buildroot}%{_libdir}/maleoon910-vkonvk
install -d %{buildroot}%{_datadir}/vulkan/icd.d
install -d %{buildroot}%{_bindir}

install -m 755 %{_sourcedir}/libvulkan_maleoon910.so \
    %{buildroot}%{_libdir}/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so
install -m 755 %{_sourcedir}/libmaleoon_cmpbe_shim_v200.so.15 \
    %{buildroot}%{_libdir}/maleoon910-vkonvk/libmaleoon_cmpbe_shim_v200.so.15

patchelf --set-rpath '$ORIGIN:/usr/lib64/maleoon910' \
    %{buildroot}%{_libdir}/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so
patchelf --set-rpath '/usr/lib64/maleoon910' \
    %{buildroot}%{_libdir}/maleoon910-vkonvk/libmaleoon_cmpbe_shim_v200.so.15

cat > %{buildroot}%{_datadir}/vulkan/icd.d/maleoon910_vkonvk_icd.json << 'EOF'
{
    "file_format_version": "1.0.0",
    "ICD": {
        "library_path": "/usr/lib64/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so",
        "api_version": "1.3.250"
    }
}
EOF

cat > %{buildroot}%{_bindir}/maleoon-zink << 'EOF'
#!/usr/bin/env bash
set -euo pipefail
export VK_DRIVER_FILES="/usr/share/vulkan/icd.d/maleoon910_vkonvk_icd.json"
export MESA_LOADER_DRIVER_OVERRIDE="zink"
export __EGL_VENDOR_LIBRARY_FILENAMES="/usr/share/glvnd/egl_vendor.d/50_mesa.json"
exec "$@"
EOF
chmod 755 %{buildroot}%{_bindir}/maleoon-zink

%post
# Create host-local patchelf copy of vendor libhvgr.so without redistributing
# proprietary binaries or modifying /usr/lib64/maleoon910/.
if [ -f /usr/lib64/maleoon910/libhvgr.so ]; then
    cp -f /usr/lib64/maleoon910/libhvgr.so %{_libdir}/maleoon910-vkonvk/libhvgr.so
    chmod 755 %{_libdir}/maleoon910-vkonvk/libhvgr.so
    patchelf --replace-needed libcmpbe_v200.so.15 libmaleoon_cmpbe_shim_v200.so.15 \
        %{_libdir}/maleoon910-vkonvk/libhvgr.so || :
    patchelf --set-rpath '$ORIGIN:/usr/lib64/maleoon910' \
        %{_libdir}/maleoon910-vkonvk/libhvgr.so || :
fi

%preun
if [ "$1" -eq 0 ]; then
    rm -f %{_libdir}/maleoon910-vkonvk/libhvgr.so
fi

%files
%dir %{_libdir}/maleoon910-vkonvk
%{_libdir}/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so
%{_libdir}/maleoon910-vkonvk/libmaleoon_cmpbe_shim_v200.so.15
%{_datadir}/vulkan/icd.d/maleoon910_vkonvk_icd.json
%{_bindir}/maleoon-zink

%changelog
* Thu Dec 31 2026 charlotte-linux <dev@charlotte-linux.org> - 0.3.0-1
- Phase 3: Vulkan 1.3 promotion, native HW EDS1/EDS2, GPU Compute BC1-BC7,
  WSI SYNC_FD fix, SPIR-V 1.6->1.4 lowering, and maleoon-zink launcher.

%global debug_package %{nil}
%global __strip /bin/true
%global __brp_strip /bin/true
%global __brp_strip_comment_note /bin/true
%global __brp_strip_static_archive /bin/true
%global __brp_check_rpaths %{nil}
%global __brp_mangle_shebangs %{nil}
%global _build_id_links none

Name:           maleoon910-vkonvk
Version:        %{?_pkg_version}%{!?_pkg_version:0.4.0}
Release:        %{?_pkg_release}%{!?_pkg_release:1}%{?dist}
Summary:        Open-source Vulkan 1.4 ICD wrapper for HiSilicon Maleoon 910 (Mesa Zink)

License:        MIT
URL:            https://github.com/charlotte-linux/maleoon910-vkonvk
ExclusiveArch:  aarch64

AutoReqProv:    no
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
rm -rf %{buildroot}
install -d %{buildroot}%{_libdir}/maleoon910-vkonvk
install -d %{buildroot}%{_datadir}/vulkan/icd.d
install -d %{buildroot}%{_bindir}
install -d %{buildroot}%{_docdir}/%{name}
install -d %{buildroot}%{_licensedir}/%{name}

install -m 755 %{_sourcedir}/libvulkan_maleoon910_vkonvk.so \
    %{buildroot}%{_libdir}/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so
install -m 755 %{_sourcedir}/libmaleoon_cmpbe_shim_v200.so.15 \
    %{buildroot}%{_libdir}/maleoon910-vkonvk/libmaleoon_cmpbe_shim_v200.so.15
install -m 755 %{_sourcedir}/maleoon-vkonvk-sync-vendor \
    %{buildroot}%{_bindir}/maleoon-vkonvk-sync-vendor
install -m 755 %{_sourcedir}/maleoon-zink-switch \
    %{buildroot}%{_bindir}/maleoon-zink-switch
install -m 644 %{_sourcedir}/README.md %{buildroot}%{_docdir}/%{name}/README.md
install -m 644 %{_sourcedir}/LICENSE %{buildroot}%{_licensedir}/%{name}/LICENSE

cat > %{buildroot}%{_datadir}/vulkan/icd.d/maleoon910_vkonvk_icd.json << EOF
{
    "file_format_version": "1.0.0",
    "ICD": {
        "library_path": "%{_libdir}/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so",
        "api_version": "1.4.304"
    }
}
EOF
chmod 644 %{buildroot}%{_datadir}/vulkan/icd.d/maleoon910_vkonvk_icd.json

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
rm -f /etc/ld.so.conf.d/98-maleoon910-vkonvk.conf %{_libdir}/maleoon910-vkonvk/libvulkan_maleoon910.so
/usr/bin/maleoon-vkonvk-sync-vendor "%{_libdir}/maleoon910-vkonvk" || true
/usr/bin/maleoon-zink-switch enable-if-not-disabled || true
/sbin/ldconfig

%preun
if [ "$1" -eq 0 ]; then
    /usr/bin/maleoon-zink-switch disable --uninstall || true
    rm -f %{_libdir}/maleoon910-vkonvk/libhvgr.so
fi

%postun -p /sbin/ldconfig

%files
%dir %{_libdir}/maleoon910-vkonvk
%{_libdir}/maleoon910-vkonvk/libvulkan_maleoon910_vkonvk.so
%{_libdir}/maleoon910-vkonvk/libmaleoon_cmpbe_shim_v200.so.15
%{_datadir}/vulkan/icd.d/maleoon910_vkonvk_icd.json
%{_bindir}/maleoon-zink
%{_bindir}/maleoon-vkonvk-sync-vendor
%{_bindir}/maleoon-zink-switch
%{_docdir}/%{name}/README.md
%{_licensedir}/%{name}/LICENSE

%changelog
* Thu Dec 31 2026 charlotte-linux <dev@charlotte-linux.org> - 0.4.0-1
- Full Vulkan 1.4.304 core conformance (push_descriptor with persistent banks,
  map_memory2, maintenance6, load_store_op_none, index_type_uint8,
  expect_assume, float_controls2, subgroup_rotate).
- Native BiSheng OPT=2 with OpImageSampleProj* lowering, Zink optimal_keys,
  hardware CRC layouts, UMA heap cap, and bidirectional DMA-BUF sync_file bridge.
- Preload sibling cmpbe shim via dlopen (zero ld.so.conf.d shadowing), add
  maleoon-vkonvk-sync-vendor and maleoon-zink-switch, and support RPM/DEB/Arch
  automated builds via GitHub Actions.

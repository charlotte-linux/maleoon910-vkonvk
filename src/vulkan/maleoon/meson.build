# Copyright © 2026 charlotte-linux / maleoon910-vkonvk contributors
# SPDX-License-Identifier: MIT

maleoon_icd = custom_target(
  'maleoon_icd',
  input : [vk_icd_gen, vk_api_xml],
  output : 'maleoon_icd.@0@.json'.format(host_machine.cpu()),
  command : [
    prog_python, '@INPUT0@',
    '--api-version', '1.4',
    '--xml', '@INPUT1@',
    '--lib-path', join_paths(get_option('prefix'), get_option('libdir'), 'libvulkan_maleoon910.so'),
    '--out', '@OUTPUT@',
  ],
  build_by_default : true,
  install_dir : with_vulkan_icd_dir,
  install : true,
)

maleoon_entrypoints = custom_target(
  'maleoon_entrypoints',
  input : [vk_entrypoints_gen, vk_api_xml],
  output : ['maleoon_entrypoints.h', 'maleoon_entrypoints.c'],
  command : [
    prog_python, '@INPUT0@',
    '--xml', '@INPUT1@',
    '--proto', '--weak',
    '--out-h', '@OUTPUT0@',
    '--out-c', '@OUTPUT1@',
    '--prefix', 'maleoon',
    '--beta', with_vulkan_beta.to_string(),
  ],
  depend_files : vk_entrypoints_gen_depend_files,
)

maleoon_trampolines = custom_target(
  'maleoon_trampolines',
  input : [files('maleoon_trampolines_gen.py'), vk_api_xml],
  output : ['maleoon_trampolines.h', 'maleoon_trampolines.c'],
  command : [
    prog_python, '@INPUT0@',
    '--xml', '@INPUT1@',
    '--out-h', '@OUTPUT0@',
    '--out-c', '@OUTPUT1@',
    '--beta', with_vulkan_beta.to_string(),
  ],
  depend_files : vk_dispatch_trampolines_gen_depend_files,
)

maleoon_bc_shaders = custom_target(
  'maleoon_bc_shaders',
  input : [
    files('gen_bc_shaders.py'),
    files('shaders/bc123.comp'),
    files('shaders/bc45.comp'),
    files('shaders/bc6h.comp'),
    files('shaders/bc7.comp'),
  ],
  output : 'maleoon_bc_shaders.h',
  command : [
    prog_python, '@INPUT0@',
    '--shader-dir', join_paths(meson.current_source_dir(), 'shaders'),
    '--out', '@OUTPUT@',
  ],
)

maleoon_files = files(
  'maleoon_instance.c',
  'maleoon_physical_device.c',
  'maleoon_device.c',
  'maleoon_render_pass.c',
  'maleoon_spirv.c',
  'maleoon_bc.c',
)

libvulkan_maleoon910 = shared_library(
  'vulkan_maleoon910',
  [maleoon_entrypoints, maleoon_trampolines, maleoon_bc_shaders, maleoon_files],
  include_directories : [
    inc_include,
    inc_src,
  ],
  dependencies : [
    idep_vulkan_runtime,
    idep_vulkan_util,
    idep_vulkan_wsi,
    vulkan_wsi_deps,
    dep_dl,
    dep_thread,
  ],
  c_args : [no_override_init_args],
  link_args : [ld_args_bsymbolic, ld_args_gc_sections, vulkan_icd_link_args],
  link_depends : vulkan_icd_link_depends,
  gnu_symbol_visibility : 'hidden',
  install : true,
)

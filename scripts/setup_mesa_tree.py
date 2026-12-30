#!/usr/bin/env python3
"""Wire src/vulkan/maleoon into work/mesa (Mesa 26.3.x) idempotently without
polluting the git-tracked repo with upstream Mesa sources."""

import os
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MESA = os.path.join(REPO, "work", "mesa")
SRC_MALEOON = os.path.join(REPO, "src", "vulkan", "maleoon")
DST_MALEOON = os.path.join(MESA, "src", "vulkan", "maleoon")

if not os.path.isdir(MESA):
    mesa_tag = os.environ.get("MALEOON_MESA_TAG", "mesa-26.3.2")
    mesa_url = os.environ.get(
        "MALEOON_MESA_GIT", "https://gitlab.freedesktop.org/mesa/mesa.git"
    )
    os.makedirs(os.path.dirname(MESA), exist_ok=True)
    print(f"Cloning {mesa_url} ({mesa_tag}) into {MESA}...")
    subprocess.check_call(
        ["git", "clone", "--depth=1", "--branch", mesa_tag, mesa_url, MESA]
    )

# 1. Symlink src/vulkan/maleoon into work/mesa/src/vulkan/maleoon
if os.path.islink(DST_MALEOON) or os.path.exists(DST_MALEOON):
    if os.path.islink(DST_MALEOON) and os.readlink(DST_MALEOON) == SRC_MALEOON:
        pass
    else:
        os.unlink(DST_MALEOON)
        os.symlink(SRC_MALEOON, DST_MALEOON)
else:
    os.symlink(SRC_MALEOON, DST_MALEOON)
print(f"Linked {DST_MALEOON} -> {SRC_MALEOON}")


def patch_once(path, anchor, insertion, marker):
    with open(path, "r", encoding="utf-8") as f:
        text = f.read()
    if marker in text:
        print(f"Already patched: {os.path.relpath(path, MESA)}")
        return
    if anchor not in text:
        sys.exit(f"ERROR: anchor not found in {path}: {anchor!r}")
    text = text.replace(anchor, anchor + insertion, 1)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    print(f"Patched: {os.path.relpath(path, MESA)}")


# 2. meson.options: allow 'maleoon' in vulkan-drivers choices
opt_path = os.path.join(MESA, "meson.options")
opt_txt = open(opt_path, encoding="utf-8").read()
if "'maleoon'" in opt_txt:
    print("Already patched: meson.options")
else:
    if "'kosmickrisp', 'all']" not in opt_txt:
        sys.exit("ERROR: could not find vulkan-drivers choices in meson.options")
    opt_txt = opt_txt.replace("'kosmickrisp', 'all']", "'kosmickrisp', 'maleoon', 'all']", 1)
    open(opt_path, "w", encoding="utf-8").write(opt_txt)
    print("Patched: meson.options")

# 3. meson.build: define with_maleoon_vk
patch_once(
    os.path.join(MESA, "meson.build"),
    "with_kosmickrisp_vk = _vulkan_drivers.contains('kosmickrisp')\n",
    "with_maleoon_vk = _vulkan_drivers.contains('maleoon')\n",
    "with_maleoon_vk",
)

# 4. src/vulkan/meson.build: add subdir('maleoon')
patch_once(
    os.path.join(MESA, "src", "vulkan", "meson.build"),
    "subdir('wsi')\n",
    "if with_maleoon_vk\n  subdir('maleoon')\nendif\n",
    "subdir('maleoon')",
)

print("Mesa tree wiring complete.")

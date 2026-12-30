#!/usr/bin/env python3
"""Prepare isolated work/ copy of libhvgr.so with equal-length DT_NEEDED redirect
to libmaleoon_cmpbe_shim_v200.so.15 without touching system /usr/lib64/maleoon910/."""

import json
import os
import shutil
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = os.path.join(REPO, "work")
SRC_HVGR = os.environ.get("MALEOON_VENDOR_HVGR_SO", "/usr/lib64/maleoon910/libhvgr.so")
DST_HVGR = os.path.join(WORK, "libhvgr.so")

OLD_NEEDED = b"libbishenggpucompiler_v200.so.15\x00"
NEW_NEEDED = b"libmaleoon_cmpbe_shim_v200.so.15\x00"
assert len(OLD_NEEDED) == len(NEW_NEEDED) == 33

if not os.path.exists(SRC_HVGR):
    sys.exit(f"ERROR: vendor library not found: {SRC_HVGR}")

os.makedirs(WORK, exist_ok=True)

# 1. Copy vendor libhvgr.so into git-ignored work/
shutil.copy2(SRC_HVGR, DST_HVGR)

# 2. Patch DT_NEEDED string in-place inside .dynstr
with open(DST_HVGR, "r+b") as f:
    data = f.read()
    idx = data.find(OLD_NEEDED)
    if idx < 0:
        sys.exit(f"ERROR: {OLD_NEEDED!r} not found in {DST_HVGR}")
    count = data.count(OLD_NEEDED)
    if count != 1:
        print(f"NOTE: replacing {count} occurrences of {OLD_NEEDED[:-1].decode()}")
    patched = data.replace(OLD_NEEDED, NEW_NEEDED)
    f.seek(0)
    f.write(patched)

# 3. Verify DT_NEEDED with readelf
out = subprocess.check_output(["readelf", "-d", DST_HVGR], text=True)
if "libmaleoon_cmpbe_shim_v200.so.15" not in out:
    sys.exit("ERROR: DT_NEEDED verification failed")
print(f"Patched {DST_HVGR}: libbishenggpucompiler_v200.so.15 -> libmaleoon_cmpbe_shim_v200.so.15")

# 4. Write isolated Vulkan ICD JSON
icd_json = os.path.join(WORK, "maleoon_phase0_icd.json")
with open(icd_json, "w") as f:
    json.dump({
        "file_format_version": "1.0.0",
        "ICD": {
            "library_path": os.path.join(WORK, "libvulkan_phase0.so"),
            "api_version": "1.2.131"
        }
    }, f, indent=4)
print(f"Wrote {icd_json}")

# 5. Write Phase 0 Zink bridge Vulkan layer JSON
layer_json = os.path.join(WORK, "VkLayer_maleoon_zink.json")
with open(layer_json, "w") as f:
    json.dump({
        "file_format_version": "1.2.0",
        "layer": {
            "name": "VK_LAYER_MALEOON_zink",
            "type": "GLOBAL",
            "library_path": os.path.join(WORK, "libVkLayer_maleoon_zink.so"),
            "api_version": "1.2.250",
            "implementation_version": "1",
            "description": "Maleoon 910 DRM/DMA-BUF/Modifier bridge layer for Phase 0 Zink validation",
            "functions": {
                "vkNegotiateLoaderLayerInterfaceVersion": "vkNegotiateLoaderLayerInterfaceVersion",
                "vkGetInstanceProcAddr": "vkGetInstanceProcAddr",
                "vkGetDeviceProcAddr": "vkGetDeviceProcAddr"
            },
            "device_extensions": [
                {"name": "VK_EXT_physical_device_drm", "spec_version": "1"},
                {"name": "VK_EXT_external_memory_dma_buf", "spec_version": "1"},
                {
                    "name": "VK_EXT_image_drm_format_modifier",
                    "spec_version": "2",
                    "entrypoints": ["vkGetImageDrmFormatModifierPropertiesEXT"]
                }
            ]
        }
    }, f, indent=4)
print(f"Wrote {layer_json}")

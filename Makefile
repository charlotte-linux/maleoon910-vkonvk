CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra
SHLIB   := -shared -fPIC

WORK    := work
BIN     := phase0/bin
MESA    := $(WORK)/mesa
MBUILD  := $(WORK)/build-mesa

SHIMS   := $(WORK)/libmaleoon_cmpbe_shim_v200.so.15 \
           $(WORK)/libvulkan_phase0.so \
           $(WORK)/libVkLayer_maleoon_zink.so

TESTS   := $(BIN)/probe_hidden_exts \
           $(BIN)/test_varying_repro \
           $(BIN)/test_shader_suite \
           $(BIN)/test_gs_probe \
           $(BIN)/test_vk_gs_large \
           $(BIN)/test_vk_tess_vsstore \
           $(BIN)/test_batch_stress \
           $(BIN)/test_phase2_features \
           $(BIN)/test_vk_bc \
           $(BIN)/test_vk14_features

.PHONY: all work phase0 icd dist-libs packages test test-quick test-icd test-icd-full clean distclean

all: icd

$(WORK)/libhvgr.so $(WORK)/maleoon_phase0_icd.json $(WORK)/VkLayer_maleoon_zink.json: scripts/setup_phase0_work.py
	python3 scripts/setup_phase0_work.py

$(WORK)/libmaleoon_cmpbe_shim_v200.so.15: phase0/cmpbe_shim.c phase0/cmpbe_options.h phase0/cmpbe_shim.map
	mkdir -p $(WORK)
	$(CC) $(CFLAGS) $(SHLIB) -Wl,-soname,libmaleoon_cmpbe_shim_v200.so.15 \
		-Wl,--version-script=phase0/cmpbe_shim.map \
		phase0/cmpbe_shim.c -o $@ -ldl

$(WORK)/libvulkan_phase0.so: phase0/vulkan_icd_shim.c | $(WORK)/libhvgr.so
	$(CC) $(CFLAGS) $(SHLIB) phase0/vulkan_icd_shim.c -o $@ -ldl

$(WORK)/libVkLayer_maleoon_zink.so: phase0/vk_layer_maleoon_zink.c | $(WORK)/libhvgr.so
	$(CC) -O2 $(SHLIB) phase0/vk_layer_maleoon_zink.c -o $@ -ldl -lpthread

$(BIN):
	mkdir -p $(BIN)

$(BIN)/probe_hidden_exts: phase0/probe_hidden_exts.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@ -ldl

$(BIN)/test_varying_repro: phase0/test_varying_repro.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@ -ldl

$(BIN)/test_shader_suite: phase0/test_shader_suite.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@ -ldl -lm

$(BIN)/test_gs_probe: phase0/test_gs_probe.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@ -ldl

$(BIN)/test_vk_gs_large: phase0/test_vk_gs_large.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@ -ldl -lm

$(BIN)/test_vk_tess_vsstore: phase0/test_vk_tess_vsstore.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@ -ldl -lm

$(BIN)/test_batch_stress: phase0/test_batch_stress.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@ -ldl -lm

$(BIN)/test_phase2_features: phase0/test_phase2_features.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@ -ldl -lm

$(BIN)/test_vk_bc: phase0/test_vk_bc.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@ -l:libvulkan.so.1 -lm

$(BIN)/test_vk14_features: phase0/test_vk14_features.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@ -l:libvulkan.so.1 -lm

work: $(WORK)/libhvgr.so $(WORK)/maleoon_phase0_icd.json $(WORK)/VkLayer_maleoon_zink.json $(SHIMS)

phase0: work $(TESTS)

# Clean-room ICD + cmpbe shim build (requires ZERO proprietary vendor files; used by CI/packaging)
MESA_BUILDTYPE ?= debugoptimized
MESA_JOBS ?= $(shell nproc 2>/dev/null || echo 4)

dist-libs: $(WORK)/libmaleoon_cmpbe_shim_v200.so.15
	python3 scripts/setup_mesa_tree.py
	@if [ ! -f "$(MBUILD)/build.ninja" ]; then \
		LD_ARGS=""; \
		if command -v mold >/dev/null 2>&1; then \
			LD_ARGS="-Dc_link_args=-fuse-ld=mold -Dcpp_link_args=-fuse-ld=mold"; \
		fi; \
		meson setup "$(MBUILD)" "$(MESA)" \
			-Dplatforms=wayland,x11 \
			-Dgallium-drivers= \
			-Dvulkan-drivers=maleoon \
			-Dglx=disabled -Degl=disabled -Dgles1=disabled -Dgles2=disabled \
			-Dllvm=disabled -Dspirv-tools=disabled -Dvideo-codecs= \
			-Dbuildtype=$(MESA_BUILDTYPE) \
			$$LD_ARGS; \
	fi
	ninja -C "$(MBUILD)" -j$(MESA_JOBS) src/vulkan/maleoon/libvulkan_maleoon910.so
	cp -f "$(MBUILD)/src/vulkan/maleoon/libvulkan_maleoon910.so" "$(WORK)/libvulkan_maleoon910.so"
	python3 -c 'import json, os; p=os.path.abspath("$(WORK)"); json.dump({"file_format_version":"1.0.0","ICD":{"library_path":p+"/libvulkan_maleoon910.so","api_version":"1.4.304"}}, open(p+"/maleoon_vkonvk_icd.json","w"), indent=4)'
	@echo "Built $(WORK)/libvulkan_maleoon910.so and $(WORK)/libmaleoon_cmpbe_shim_v200.so.15"

# Local development ICD build (also prepares work/libhvgr.so for ./scripts/run_zink.sh & test-icd)
icd: work dist-libs

packages: dist-libs
	./packaging/build-packages.sh

test-quick: phase0
	@echo "=== [1/5] Varying repro (OPT=1 FS Pass 8) ==="
	./scripts/run_zink_phase0.sh ./$(BIN)/test_varying_repro
	@echo "=== [2/5] 10-case Desktop/3D Shader Suite ==="
	LIBGL_ALWAYS_SOFTWARE=1 ./$(BIN)/test_shader_suite --dump $(WORK)/suite_golden.bin
	./scripts/run_zink_phase0.sh ./$(BIN)/test_shader_suite --check $(WORK)/suite_golden.bin
	@echo "=== [3/5] Desktop GL 2.1 Primitive Probe ==="
	./scripts/run_zink_phase0.sh ./$(BIN)/test_gs_probe
	@echo "=== [4/5] Direct Vulkan 1.2 GS + 80k-word Large FS Stress ==="
	LD_LIBRARY_PATH="$(CURDIR)/$(WORK):/usr/lib64/maleoon910" \
	VK_DRIVER_FILES="$(CURDIR)/$(WORK)/maleoon_phase0_icd.json" \
	CMPBE_SHIM_PASS_FILTER=8 CMPBE_SHIM_OPT_IDX=0 CMPBE_SHIM_OVERRIDES="OPTIMIZATION_LEVEL=1" \
	./$(BIN)/test_vk_gs_large
	@echo "=== [5/5] Phase 0.5 Tessellation + VS-BDA Load/Store Probe ==="
	LD_LIBRARY_PATH="$(CURDIR)/$(WORK):/usr/lib64/maleoon910" \
	VK_DRIVER_FILES="$(CURDIR)/$(WORK)/maleoon_phase0_icd.json" \
	CMPBE_SHIM_PASS_FILTER=8 CMPBE_SHIM_OPT_IDX=0 CMPBE_SHIM_OVERRIDES="OPTIMIZATION_LEVEL=1" \
	./$(BIN)/test_vk_tess_vsstore

test: test-quick
	@echo "=== [6/6] 100-Shader Batch Stress Suite vs llvmpipe Golden ==="
	LIBGL_ALWAYS_SOFTWARE=1 ./$(BIN)/test_batch_stress --dump $(WORK)/batch_golden.bin
	./scripts/run_zink_phase0.sh ./$(BIN)/test_batch_stress --check $(WORK)/batch_golden.bin

test-icd: icd $(TESTS)
	@echo "=== [ICD 1/7] vulkaninfo summary ==="
	./scripts/run_zink.sh vulkaninfo --summary
	@echo "=== [ICD 2/7] Varying repro (standalone ICD, no layer!) ==="
	./scripts/run_zink.sh ./$(BIN)/test_varying_repro
	@echo "=== [ICD 3/7] 10-case Desktop/3D Shader Suite ==="
	LIBGL_ALWAYS_SOFTWARE=1 ./$(BIN)/test_shader_suite --dump $(WORK)/suite_golden.bin
	./scripts/run_zink.sh ./$(BIN)/test_shader_suite --check $(WORK)/suite_golden.bin
	@echo "=== [ICD 4/7] Desktop GL 2.1 Primitive Probe ==="
	./scripts/run_zink.sh ./$(BIN)/test_gs_probe
	@echo "=== [ICD 5/7] Direct Vulkan 1.2 GS + 80k-word Large FS Stress ==="
	./scripts/run_zink.sh ./$(BIN)/test_vk_gs_large
	@echo "=== [ICD 6/7] Phase 0.5 Tessellation + VS-BDA Load/Store Probe ==="
	./scripts/run_zink.sh ./$(BIN)/test_vk_tess_vsstore
	@echo "=== [ICD 7/9] Phase 2 GLES 3.2 + GL 4.0 Core Conformance Suite ==="
	./scripts/run_zink.sh ./$(BIN)/test_phase2_features
	@echo "=== [ICD 8/9] Phase 3 GPU Compute BC1-BC7 16-Format Suite ==="
	./scripts/run_zink.sh ./$(BIN)/test_vk_bc
	@echo "=== [ICD 9/9] Vulkan 1.4 Core Conformance Suite ==="
	./scripts/run_zink.sh ./$(BIN)/test_vk14_features

test-icd-full: test-icd
	@echo "=== [ICD 10/10] 100-Shader Batch Stress Suite vs llvmpipe Golden ==="
	LIBGL_ALWAYS_SOFTWARE=1 ./$(BIN)/test_batch_stress --dump $(WORK)/batch_golden.bin
	./scripts/run_zink.sh ./$(BIN)/test_batch_stress --check $(WORK)/batch_golden.bin

clean:
	rm -rf $(BIN) phase0/dumps $(MBUILD) \
		$(WORK)/libhvgr.so $(WORK)/libmaleoon_cmpbe_shim_v200.so.15 \
		$(WORK)/libvulkan_phase0.so $(WORK)/libVkLayer_maleoon_zink.so \
		$(WORK)/libvulkan_maleoon910.so $(WORK)/*.json $(WORK)/*.bin

distclean:
	rm -rf $(WORK) $(BIN) phase0/dumps

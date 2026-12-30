CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra
SHLIB   := -shared -fPIC

WORK    := work
BIN     := phase0/bin

SHIMS   := $(WORK)/libmaleoon_cmpbe_shim_v200.so.15 \
           $(WORK)/libvulkan_phase0.so \
           $(WORK)/libVkLayer_maleoon_zink.so

TESTS   := $(BIN)/probe_hidden_exts \
           $(BIN)/test_varying_repro \
           $(BIN)/test_shader_suite \
           $(BIN)/test_gs_probe \
           $(BIN)/test_vk_gs_large \
           $(BIN)/test_vk_tess_vsstore \
           $(BIN)/test_batch_stress

.PHONY: all work phase0 test test-quick clean

all: phase0

$(WORK)/libhvgr.so $(WORK)/maleoon_phase0_icd.json $(WORK)/VkLayer_maleoon_zink.json: scripts/setup_phase0_work.py
	python3 scripts/setup_phase0_work.py

$(WORK)/libmaleoon_cmpbe_shim_v200.so.15: phase0/cmpbe_shim.c phase0/cmpbe_options.h | $(WORK)/libhvgr.so
	$(CC) $(CFLAGS) $(SHLIB) -Wl,-soname,libmaleoon_cmpbe_shim_v200.so.15 \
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

work: $(WORK)/libhvgr.so $(WORK)/maleoon_phase0_icd.json $(WORK)/VkLayer_maleoon_zink.json $(SHIMS)

phase0: work $(TESTS)

test-quick: phase0
	@echo "=== [1/4] Varying repro (OPT=1 FS Pass 8) ==="
	./scripts/run_zink_phase0.sh ./$(BIN)/test_varying_repro
	@echo "=== [2/4] 10-case Desktop/3D Shader Suite ==="
	LIBGL_ALWAYS_SOFTWARE=1 ./$(BIN)/test_shader_suite --dump $(WORK)/suite_golden.bin
	./scripts/run_zink_phase0.sh ./$(BIN)/test_shader_suite --check $(WORK)/suite_golden.bin
	@echo "=== [3/4] Desktop GL 2.1 Primitive Probe ==="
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
	@echo "=== [5/5] 100-Shader Batch Stress Suite vs llvmpipe Golden ==="
	LIBGL_ALWAYS_SOFTWARE=1 ./$(BIN)/test_batch_stress --dump $(WORK)/batch_golden.bin
	./scripts/run_zink_phase0.sh ./$(BIN)/test_batch_stress --check $(WORK)/batch_golden.bin

clean:
	rm -rf $(WORK) $(BIN) phase0/dumps

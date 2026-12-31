CC ?= cc
CFLAGS ?= -O2 -g
STRICT := -std=c99 -Wall -Wextra -Werror -pedantic -Wno-unknown-pragmas -Ddm= -ffp-contract=off -fno-fast-math
BUILD ?= build
COMMON_DIR = $(SRC)/modules/common
REF := reference
SRC := ../../source
NAMES := eq master_eq chorus flanger phaser tremolo resonance_filter compressor preamp power_amp
MODULES := $(addprefix $(BUILD)/test_,$(NAMES))
HEADERS := $(wildcard $(REF)/*.h $(REF)/kernels/*.h $(COMMON_DIR)/*.h $(SRC)/modules/*.h $(SRC)/modules/*/*.h $(SRC)/dsp/*.h $(SRC)/memory/*.h)
COMMON := $(COMMON_DIR)/legacy_dsp_utils.c
.PHONY: test word-test sanitize clean
test: $(MODULES) $(BUILD)/test_chain $(BUILD)/test_pool $(BUILD)/test_pool_baked $(BUILD)/test_bench $(BUILD)/test_bench_compact $(BUILD)/test_eq_asm $(BUILD)/test_master_eq_asm $(BUILD)/test_eq_direct $(BUILD)/test_master_eq_direct $(BUILD)/test_flanger_shared $(BUILD)/test_phaser_shared $(BUILD)/test_tremolo_control $(BUILD)/test_chorus_block $(BUILD)/test_tremolo_sine $(BUILD)/test_tremolo_fast $(BUILD)/test_tremolo_saw $(BUILD)/test_early_reflections
	@set -e; for t in $(MODULES) $(BUILD)/test_chain $(BUILD)/test_pool $(BUILD)/test_pool_baked $(BUILD)/test_bench $(BUILD)/test_bench_compact $(BUILD)/test_eq_asm $(BUILD)/test_master_eq_asm $(BUILD)/test_eq_direct $(BUILD)/test_master_eq_direct $(BUILD)/test_flanger_shared $(BUILD)/test_phaser_shared $(BUILD)/test_tremolo_control $(BUILD)/test_chorus_block $(BUILD)/test_tremolo_sine $(BUILD)/test_tremolo_fast $(BUILD)/test_tremolo_saw $(BUILD)/test_early_reflections; do $$t; done
word-test:
	$(MAKE) BUILD=build-word CFLAGS="$(CFLAGS) -DFX_WORD_ADDRESS=1" test
sanitize:
	$(MAKE) BUILD=build-sanitize CFLAGS="-O1 -g -fsanitize=undefined -fno-sanitize-recover=all" test

# Each native module is linked independently with its frozen pre-migration
# wrapper reference and the production low-level kernel.
define fx_rule
$(BUILD)/test_$(1): test_fx.c $(SRC)/modules/$(1)/$(1).c $(REF)/fx_$(1).c $(SRC)/modules/$(1)/legacy_$(2).c $(COMMON) $(if $(filter power_amp,$(1)),$(SRC)/modules/power_amp/legacy_amp_banks.c) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(STRICT) $(CFLAGS) -DFX_TEST_NAME=$(1) $(if $(filter power_amp,$(1)),-DFX_TEST_POWER_AMP=1) -DFX_TEST_HEADER='"fx_$(1).h"' -DFX_TEST_MODULE_HEADER='"$(1)/$(1).h"' -I$(REF) -I$(SRC)/modules $$(filter %.c,$$^) -lm -o $$@
endef
$(foreach name,$(NAMES),$(eval $(call fx_rule,$(name),$(name))))

FX_SOURCES := $(foreach name,$(filter-out preamp power_amp,$(NAMES)),$(SRC)/modules/$(name)/$(name).c $(SRC)/modules/$(name)/legacy_$(name).c)
$(BUILD)/test_chain: test_chain.c $(SRC)/dsp/dsp_chain.c $(SRC)/audio/audio.c $(SRC)/memory/fx_pool.c $(FX_SOURCES) $(COMMON) $(HEADERS) $(SRC)/dsp/accel_resource.c ../mock/fira_backend.c
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) $(filter %.c,$^) -lm -o $@
ER_SOURCES := $(SRC)/modules/early_reflections/early_reflections.c $(SRC)/modules/early_reflections/er_kernel.c $(SRC)/modules/early_reflections/legacy_time_common.c
$(BUILD)/test_early_reflections: test_early_reflections.c $(ER_SOURCES) $(REF)/fx_early_reflections.c $(REF)/kernels/legacy_early_reflections.c $(COMMON) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) $(filter %.c,$^) -lm -o $@
SPATIAL_SOURCES := $(wildcard $(SRC)/modules/spatial/*.c $(SRC)/modules/spatial/kernels/*.c $(SRC)/modules/spring/*.c)
$(BUILD)/test_bench: test_bench.c $(SRC)/bench/fira_bench.c $(SRC)/bench/fira_bench.h $(SRC)/dsp/accel_resource.c ../mock/fira_backend.c $(SRC)/bench/spatial_bench.c $(SPATIAL_SOURCES) $(SRC)/bench/dsp_bench.c $(SRC)/bench/dsp_bench.h $(SRC)/bench/spatial_bench.h $(SRC)/modules/gate/gate.c $(SRC)/memory/fx_pool.c $(FX_SOURCES) $(ER_SOURCES) $(COMMON) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_DSP_BENCH=1 -DCP100FX_DSP_BENCH_HOST=1 $(filter %.c,$^) -lm -o $@
DELAY_SOURCES := $(SRC)/modules/spatial/fx_delay.c $(SRC)/modules/spatial/fx_delay_xfade.c $(SRC)/modules/spatial/kernels/legacy_delay.c
$(BUILD)/test_bench_compact: test_bench.c $(SRC)/bench/fira_bench.c $(SRC)/bench/fira_bench.h $(SRC)/dsp/accel_resource.c ../mock/fira_backend.c $(SRC)/bench/spatial_bench.c $(DELAY_SOURCES) $(SRC)/bench/dsp_bench.c $(SRC)/bench/dsp_bench.h $(SRC)/bench/spatial_bench.h $(SRC)/modules/gate/gate.c $(SRC)/memory/fx_pool.c $(FX_SOURCES) $(ER_SOURCES) $(COMMON) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_DSP_BENCH=1 -DCP100FX_DSP_BENCH_HOST=1 -DCP100FX_DSP_BENCH_REVERB=0 -DCP100FX_DSP_BENCH_EQ=0 -DCP100FX_MOD_SHARED_PROBE=1 -DCP100FX_TREMOLO_CONTROL_PROBE=1 -DCP100FX_TREMOLO_FAST_SAW=1 -DCP100FX_CHORUS_TRIPLE_PROBE=1 -DCP100FX_TREMOLO_SINE_PROBE=1 $(filter %.c,$^) -lm -o $@
$(BUILD)/test_eq_asm: test_fx.c $(SRC)/modules/eq/eq.c $(SRC)/modules/eq/legacy_eq.c $(REF)/fx_eq.c $(COMMON) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_EQ_ASM_PROBE=1 -DCP100FX_DSP_BENCH_HOST=1 -DFX_TEST_EQ_ASM=1 -DFX_TEST_NAME=eq -DFX_TEST_HEADER='"fx_eq.h"' -DFX_TEST_MODULE_HEADER='"eq/eq.h"' -I$(REF) -I$(SRC)/modules $(filter %.c,$^) -lm -o $@
$(BUILD)/test_eq_direct: test_fx.c $(SRC)/modules/eq/eq.c $(SRC)/modules/eq/legacy_eq.c $(REF)/fx_eq.c $(COMMON) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_EQ_ASM_PROBE=1 -DCP100FX_DSP_BENCH_HOST=1 -DFX_TEST_EQ_ASM=1 -DFX_TEST_EQ_DIRECT=1 -DFX_TEST_NAME=eq -DFX_TEST_HEADER='"fx_eq.h"' -DFX_TEST_MODULE_HEADER='"eq/eq.h"' -I$(REF) -I$(SRC)/modules $(filter %.c,$^) -lm -o $@
$(BUILD)/test_master_eq_asm: test_fx.c $(SRC)/modules/master_eq/master_eq.c $(SRC)/modules/master_eq/legacy_master_eq.c $(REF)/fx_master_eq.c $(COMMON) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_EQ_ASM_PROBE=1 -DCP100FX_DSP_BENCH_HOST=1 -DFX_TEST_EQ_ASM=1 -DFX_TEST_NAME=master_eq -DFX_TEST_HEADER='"fx_master_eq.h"' -DFX_TEST_MODULE_HEADER='"master_eq/master_eq.h"' -I$(REF) -I$(SRC)/modules $(filter %.c,$^) -lm -o $@
$(BUILD)/test_master_eq_direct: test_fx.c $(SRC)/modules/master_eq/master_eq.c $(SRC)/modules/master_eq/legacy_master_eq.c $(REF)/fx_master_eq.c $(COMMON) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_EQ_ASM_PROBE=1 -DCP100FX_DSP_BENCH_HOST=1 -DFX_TEST_EQ_ASM=1 -DFX_TEST_EQ_DIRECT=1 -DFX_TEST_NAME=master_eq -DFX_TEST_HEADER='"fx_master_eq.h"' -DFX_TEST_MODULE_HEADER='"master_eq/master_eq.h"' -I$(REF) -I$(SRC)/modules $(filter %.c,$^) -lm -o $@
$(BUILD)/test_chorus_block: test_fx.c $(SRC)/modules/chorus/chorus.c $(SRC)/modules/chorus/legacy_chorus.c $(REF)/fx_chorus.c $(COMMON) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_CHORUS_TRIPLE_PROBE=1 -DFX_TEST_CHORUS_BLOCK=1 -DFX_TEST_NAME=chorus -DFX_TEST_HEADER='"fx_chorus.h"' -DFX_TEST_MODULE_HEADER='"chorus/chorus.h"' -I$(REF) -I$(SRC)/modules $(filter %.c,$^) -lm -o $@
$(BUILD)/test_flanger_shared: test_fx.c $(SRC)/modules/flanger/flanger.c $(SRC)/modules/flanger/legacy_flanger.c $(REF)/fx_flanger.c $(COMMON) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_MOD_SHARED_PROBE=1 -DFX_TEST_MOD_SHARED=1 -DFX_TEST_NAME=flanger -DFX_TEST_HEADER='"fx_flanger.h"' -DFX_TEST_MODULE_HEADER='"flanger/flanger.h"' -I$(REF) -I$(SRC)/modules $(filter %.c,$^) -lm -o $@
$(BUILD)/test_phaser_shared: test_fx.c $(SRC)/modules/phaser/phaser.c $(SRC)/modules/phaser/legacy_phaser.c $(REF)/fx_phaser.c $(COMMON) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_MOD_SHARED_PROBE=1 -DFX_TEST_MOD_SHARED=1 -DFX_TEST_NAME=phaser -DFX_TEST_HEADER='"fx_phaser.h"' -DFX_TEST_MODULE_HEADER='"phaser/phaser.h"' -I$(REF) -I$(SRC)/modules $(filter %.c,$^) -lm -o $@
$(BUILD)/test_tremolo_control: test_fx.c $(SRC)/modules/tremolo/tremolo.c $(SRC)/modules/tremolo/legacy_tremolo.c $(REF)/fx_tremolo.c $(COMMON) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_DSP_BENCH_HOST=1 -DCP100FX_TREMOLO_FAST_SAW=1 -DCP100FX_TREMOLO_SINE_PROBE=1 -DCP100FX_TREMOLO_CONTROL_PROBE=1 -DFX_TEST_TREMOLO_CONTROL=1 -DFX_TEST_NAME=tremolo -DFX_TEST_HEADER='"fx_tremolo.h"' -DFX_TEST_MODULE_HEADER='"tremolo/tremolo.h"' -I$(REF) -I$(SRC)/modules $(filter %.c,$^) -lm -o $@
$(BUILD)/test_tremolo_sine: test_fx.c $(SRC)/modules/tremolo/tremolo.c $(SRC)/modules/tremolo/legacy_tremolo.c $(REF)/fx_tremolo.c $(COMMON) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_DSP_BENCH_HOST=1 -DCP100FX_TREMOLO_FAST_SAW=1 -DCP100FX_TREMOLO_SINE_PROBE=1 -DFX_TEST_TREMOLO_SINE=1 -DFX_TEST_NAME=tremolo -DFX_TEST_HEADER='"fx_tremolo.h"' -DFX_TEST_MODULE_HEADER='"tremolo/tremolo.h"' -I$(REF) -I$(SRC)/modules $(filter %.c,$^) -lm -o $@
$(BUILD)/test_tremolo_fast: test_fx.c $(SRC)/modules/tremolo/tremolo.c $(SRC)/modules/tremolo/legacy_tremolo.c $(REF)/fx_tremolo.c $(COMMON) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_TREMOLO_FAST_SAW=1 -DFX_TEST_NAME=tremolo -DFX_TEST_HEADER='"fx_tremolo.h"' -DFX_TEST_MODULE_HEADER='"tremolo/tremolo.h"' -I$(REF) -I$(SRC)/modules $(filter %.c,$^) -lm -o $@
$(BUILD)/test_tremolo_saw: test_tremolo_saw.c $(SRC)/modules/tremolo/legacy_tremolo.c $(COMMON) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) $(filter %.c,$^) -lm -o $@
$(BUILD)/test_pool: test_pool.c $(SRC)/memory/fx_pool.c $(SRC)/memory/fx_pool.h
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) $(filter %.c,$^) -o $@
$(BUILD)/test_pool_baked: test_pool.c $(SRC)/memory/fx_pool.c $(SRC)/memory/fx_pool.h
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_NAM_AUDIO_TEST=1 $(filter %.c,$^) -o $@
clean:
	rm -rf build build-word build-sanitize

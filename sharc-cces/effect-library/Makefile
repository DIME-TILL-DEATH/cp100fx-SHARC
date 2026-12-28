CC ?= cc
AR ?= ar
CFLAGS ?= -O2 -g
STRICT := -std=c99 -Wall -Wextra -Werror -pedantic -ffp-contract=off -fno-fast-math
BUILD ?= build
MODULES := noise_gate compressor resonance_filter chorus flanger phaser eq preamp presence master_eq power_amp tremolo output cabinet delay early_reflections reverb
SRC := $(sort $(wildcard fx_*.c) $(wildcard kernels/*.c))
OBJ := $(patsubst %.c,$(BUILD)/%.o,$(SRC))
HEADERS := $(wildcard *.h kernels/*.h)
TESTS := $(addprefix $(BUILD)/test_,$(MODULES))
.PHONY: all test sanitize clean
all: $(BUILD)/libeffects.a
$(BUILD)/%.o: %.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -c $< -o $@
$(BUILD)/libeffects.a: $(OBJ)
	$(AR) rcs $@ $^
test: all $(TESTS)
	$(if $(findstring sanitize,$(BUILD)),@echo Instrumented object metadata: skip static-state audit,python3 tests/check_readonly.py $(OBJ))
	@set -e; for t in $(TESTS); do $$t; done
sanitize:
	$(MAKE) BUILD=build-sanitize CFLAGS="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie" LDFLAGS="-fsanitize=address,undefined -no-pie" test
clean:
	rm -rf build build-sanitize
$(BUILD)/test_noise_gate: tests/test_module.c $(BUILD)/fx_noise_gate.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=noise_gate -DFX_TEST_HEADER='"fx_noise_gate.h"' -DFX_TEST_NOISE_GATE=1 $< $(BUILD)/fx_noise_gate.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_compressor: tests/test_module.c $(BUILD)/fx_compressor.o $(BUILD)/kernels/legacy_compressor.o $(BUILD)/kernels/legacy_dsp_utils.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=compressor -DFX_TEST_HEADER='"fx_compressor.h"' -DFX_TEST_COMPRESSOR=1 $< $(BUILD)/fx_compressor.o $(BUILD)/kernels/legacy_compressor.o $(BUILD)/kernels/legacy_dsp_utils.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_resonance_filter: tests/test_module.c $(BUILD)/fx_resonance_filter.o $(BUILD)/kernels/legacy_resonance_filter.o $(BUILD)/kernels/legacy_dsp_utils.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=resonance_filter -DFX_TEST_HEADER='"fx_resonance_filter.h"' -DFX_TEST_RESONANCE_FILTER=1 $< $(BUILD)/fx_resonance_filter.o $(BUILD)/kernels/legacy_resonance_filter.o $(BUILD)/kernels/legacy_dsp_utils.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_chorus: tests/test_module.c $(BUILD)/fx_chorus.o $(BUILD)/kernels/legacy_chorus.o $(BUILD)/kernels/legacy_dsp_utils.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=chorus -DFX_TEST_HEADER='"fx_chorus.h"' -DFX_TEST_CHORUS=1 $< $(BUILD)/fx_chorus.o $(BUILD)/kernels/legacy_chorus.o $(BUILD)/kernels/legacy_dsp_utils.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_flanger: tests/test_module.c $(BUILD)/fx_flanger.o $(BUILD)/kernels/legacy_flanger.o $(BUILD)/kernels/legacy_dsp_utils.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=flanger -DFX_TEST_HEADER='"fx_flanger.h"' -DFX_TEST_FLANGER=1 $< $(BUILD)/fx_flanger.o $(BUILD)/kernels/legacy_flanger.o $(BUILD)/kernels/legacy_dsp_utils.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_phaser: tests/test_module.c $(BUILD)/fx_phaser.o $(BUILD)/kernels/legacy_phaser.o $(BUILD)/kernels/legacy_dsp_utils.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=phaser -DFX_TEST_HEADER='"fx_phaser.h"' -DFX_TEST_PHASER=1 $< $(BUILD)/fx_phaser.o $(BUILD)/kernels/legacy_phaser.o $(BUILD)/kernels/legacy_dsp_utils.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_eq: tests/test_module.c $(BUILD)/fx_eq.o $(BUILD)/kernels/legacy_eq.o $(BUILD)/kernels/legacy_dsp_utils.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=eq -DFX_TEST_HEADER='"fx_eq.h"' -DFX_TEST_EQ=1 $< $(BUILD)/fx_eq.o $(BUILD)/kernels/legacy_eq.o $(BUILD)/kernels/legacy_dsp_utils.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_preamp: tests/test_module.c $(BUILD)/fx_preamp.o $(BUILD)/kernels/legacy_preamp.o $(BUILD)/kernels/legacy_dsp_utils.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=preamp -DFX_TEST_HEADER='"fx_preamp.h"' -DFX_TEST_PREAMP=1 $< $(BUILD)/fx_preamp.o $(BUILD)/kernels/legacy_preamp.o $(BUILD)/kernels/legacy_dsp_utils.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_presence: tests/test_module.c $(BUILD)/fx_presence.o $(BUILD)/kernels/legacy_presence.o $(BUILD)/kernels/legacy_dsp_utils.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=presence -DFX_TEST_HEADER='"fx_presence.h"' -DFX_TEST_PRESENCE=1 $< $(BUILD)/fx_presence.o $(BUILD)/kernels/legacy_presence.o $(BUILD)/kernels/legacy_dsp_utils.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_master_eq: tests/test_module.c $(BUILD)/fx_master_eq.o $(BUILD)/kernels/legacy_master_eq.o $(BUILD)/kernels/legacy_dsp_utils.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=master_eq -DFX_TEST_HEADER='"fx_master_eq.h"' -DFX_TEST_MASTER_EQ=1 $< $(BUILD)/fx_master_eq.o $(BUILD)/kernels/legacy_master_eq.o $(BUILD)/kernels/legacy_dsp_utils.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_power_amp: tests/test_module.c $(BUILD)/fx_power_amp.o $(BUILD)/kernels/legacy_power_amp.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_amp_banks.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=power_amp -DFX_TEST_HEADER='"fx_power_amp.h"' -DFX_TEST_POWER_AMP=1 $< $(BUILD)/fx_power_amp.o $(BUILD)/kernels/legacy_power_amp.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_amp_banks.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_tremolo: tests/test_module.c $(BUILD)/fx_tremolo.o $(BUILD)/kernels/legacy_tremolo.o $(BUILD)/kernels/legacy_dsp_utils.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=tremolo -DFX_TEST_HEADER='"fx_tremolo.h"' -DFX_TEST_TREMOLO=1 $< $(BUILD)/fx_tremolo.o $(BUILD)/kernels/legacy_tremolo.o $(BUILD)/kernels/legacy_dsp_utils.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_output: tests/test_module.c $(BUILD)/fx_output.o $(BUILD)/kernels/legacy_output.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=output -DFX_TEST_HEADER='"fx_output.h"' -DFX_TEST_OUTPUT=1 $< $(BUILD)/fx_output.o $(BUILD)/kernels/legacy_output.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_cabinet: tests/test_module.c $(BUILD)/fx_cabinet.o $(BUILD)/kernels/legacy_cabinet.o $(BUILD)/kernels/legacy_dsp_utils.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=cabinet -DFX_TEST_HEADER='"fx_cabinet.h"' -DFX_TEST_CABINET=1 $< $(BUILD)/fx_cabinet.o $(BUILD)/kernels/legacy_cabinet.o $(BUILD)/kernels/legacy_dsp_utils.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_delay: tests/test_module.c $(BUILD)/fx_delay.o $(BUILD)/kernels/legacy_delay.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/fx_delay_xfade.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=delay -DFX_TEST_HEADER='"fx_delay.h"' -DFX_TEST_DELAY=1 $< $(BUILD)/fx_delay.o $(BUILD)/kernels/legacy_delay.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/fx_delay_xfade.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_early_reflections: tests/test_module.c $(BUILD)/fx_early_reflections.o $(BUILD)/kernels/legacy_early_reflections.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=early_reflections -DFX_TEST_HEADER='"fx_early_reflections.h"' -DFX_TEST_EARLY_REFLECTIONS=1 $< $(BUILD)/fx_early_reflections.o $(BUILD)/kernels/legacy_early_reflections.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_reverb: tests/test_module.c $(BUILD)/fx_reverb.o $(BUILD)/kernels/legacy_reverb.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=reverb -DFX_TEST_HEADER='"fx_reverb.h"' -DFX_TEST_REVERB=1 $< $(BUILD)/fx_reverb.o $(BUILD)/kernels/legacy_reverb.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@

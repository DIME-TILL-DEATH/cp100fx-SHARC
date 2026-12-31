CC ?= cc
AR ?= ar
CFLAGS ?= -O2 -g
STRICT := -std=c99 -Wall -Wextra -Werror -pedantic -ffp-contract=off -fno-fast-math
BUILD ?= build
MODULES := noise_gate compressor resonance_filter chorus flanger phaser eq preamp presence master_eq power_amp tremolo output cabinet delay early_reflections reverb_classic reverb_spatial reverb_nonlinear reverb_legacy_spring reverb_spring_parametric reverb_spring_hybrid
SRC := $(sort $(wildcard fx_*.c) $(wildcard kernels/*.c))
OBJ := $(patsubst %.c,$(BUILD)/%.o,$(SRC))
HEADERS := $(wildcard *.h kernels/*.h)
TESTS := $(addprefix $(BUILD)/test_,$(MODULES)) $(addsuffix _oracle,$(addprefix $(BUILD)/test_,reverb_classic reverb_spatial reverb_nonlinear reverb_legacy_spring)) $(BUILD)/test_reverb_geometry $(addsuffix _resize,$(addprefix $(BUILD)/test_,reverb_classic reverb_spatial reverb_nonlinear reverb_legacy_spring)) $(BUILD)/test_reverb_fir $(BUILD)/test_spring_parametric_oracle $(BUILD)/test_spring_hybrid_oracle $(BUILD)/test_spring_core_equivalence $(BUILD)/test_spring_measured $(BUILD)/test_fx_float $(BUILD)/test_spring_parametric_lifecycle $(BUILD)/test_spring_hybrid_lifecycle $(BUILD)/test_spring_src
.PHONY: all test sanitize clean
all: $(BUILD)/libeffects.a
$(BUILD)/%.o: %.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -c $< -o $@
$(BUILD)/libeffects.a: $(OBJ) Makefile
	rm -f $@
	$(AR) rcs $@ $(OBJ)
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
$(BUILD)/test_reverb_classic: tests/test_module.c $(BUILD)/fx_reverb_classic.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_classic.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=reverb_classic -DFX_TEST_HEADER='"fx_reverb_classic.h"' -DFX_TEST_REVERB_FAMILY=1 -DFX_TEST_FIRST_MODE=0 -DFX_TEST_LAST_MODE=0 $< $(BUILD)/fx_reverb_classic.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_classic.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_reverb_classic_oracle: tests/test_reverb_equivalence.c tests/reference/oracle_reverb.c tests/reference/oracle_kernel.c tests/reference/oracle_reverb.h tests/reference/oracle_kernel.h $(BUILD)/fx_reverb_classic.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_classic.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -Ikernels -DFX_TEST_MODULE=reverb_classic -DFX_TEST_HEADER='"fx_reverb_classic.h"' -DFX_TEST_REVERB_FAMILY=1 -DFX_TEST_FIRST_MODE=0 -DFX_TEST_LAST_MODE=0 $< tests/reference/oracle_reverb.c tests/reference/oracle_kernel.c $(BUILD)/fx_reverb_classic.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_classic.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_reverb_spatial: tests/test_module.c $(BUILD)/fx_reverb_spatial.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_network.o $(BUILD)/kernels/reverb_spatial.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=reverb_spatial -DFX_TEST_HEADER='"fx_reverb_spatial.h"' -DFX_TEST_REVERB_FAMILY=1 -DFX_TEST_FIRST_MODE=1 -DFX_TEST_LAST_MODE=3 $< $(BUILD)/fx_reverb_spatial.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_network.o $(BUILD)/kernels/reverb_spatial.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_reverb_spatial_oracle: tests/test_reverb_equivalence.c tests/reference/oracle_reverb.c tests/reference/oracle_kernel.c tests/reference/oracle_reverb.h tests/reference/oracle_kernel.h $(BUILD)/fx_reverb_spatial.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_network.o $(BUILD)/kernels/reverb_spatial.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -Ikernels -DFX_TEST_MODULE=reverb_spatial -DFX_TEST_HEADER='"fx_reverb_spatial.h"' -DFX_TEST_REVERB_FAMILY=1 -DFX_TEST_FIRST_MODE=1 -DFX_TEST_LAST_MODE=3 $< tests/reference/oracle_reverb.c tests/reference/oracle_kernel.c $(BUILD)/fx_reverb_spatial.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_network.o $(BUILD)/kernels/reverb_spatial.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_reverb_nonlinear: tests/test_module.c $(BUILD)/fx_reverb_nonlinear.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_network.o $(BUILD)/kernels/reverb_nonlinear.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=reverb_nonlinear -DFX_TEST_HEADER='"fx_reverb_nonlinear.h"' -DFX_TEST_REVERB_FAMILY=1 -DFX_TEST_FIRST_MODE=5 -DFX_TEST_LAST_MODE=6 $< $(BUILD)/fx_reverb_nonlinear.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_network.o $(BUILD)/kernels/reverb_nonlinear.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_reverb_nonlinear_oracle: tests/test_reverb_equivalence.c tests/reference/oracle_reverb.c tests/reference/oracle_kernel.c tests/reference/oracle_reverb.h tests/reference/oracle_kernel.h $(BUILD)/fx_reverb_nonlinear.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_network.o $(BUILD)/kernels/reverb_nonlinear.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -Ikernels -DFX_TEST_MODULE=reverb_nonlinear -DFX_TEST_HEADER='"fx_reverb_nonlinear.h"' -DFX_TEST_REVERB_FAMILY=1 -DFX_TEST_FIRST_MODE=5 -DFX_TEST_LAST_MODE=6 $< tests/reference/oracle_reverb.c tests/reference/oracle_kernel.c $(BUILD)/fx_reverb_nonlinear.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_network.o $(BUILD)/kernels/reverb_nonlinear.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_reverb_legacy_spring: tests/test_module.c $(BUILD)/fx_reverb_legacy_spring.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_legacy_spring.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=reverb_legacy_spring -DFX_TEST_HEADER='"fx_reverb_legacy_spring.h"' -DFX_TEST_REVERB_FAMILY=1 -DFX_TEST_FIRST_MODE=4 -DFX_TEST_LAST_MODE=4 $< $(BUILD)/fx_reverb_legacy_spring.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_legacy_spring.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_reverb_legacy_spring_oracle: tests/test_reverb_equivalence.c tests/reference/oracle_reverb.c tests/reference/oracle_kernel.c tests/reference/oracle_reverb.h tests/reference/oracle_kernel.h $(BUILD)/fx_reverb_legacy_spring.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_legacy_spring.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -Ikernels -DFX_TEST_MODULE=reverb_legacy_spring -DFX_TEST_HEADER='"fx_reverb_legacy_spring.h"' -DFX_TEST_REVERB_FAMILY=1 -DFX_TEST_FIRST_MODE=4 -DFX_TEST_LAST_MODE=4 $< tests/reference/oracle_reverb.c tests/reference/oracle_kernel.c $(BUILD)/fx_reverb_legacy_spring.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_legacy_spring.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_reverb_geometry: tests/test_reverb_geometry.c $(BUILD)/kernels/reverb_classic.o $(BUILD)/kernels/reverb_network.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. $< $(BUILD)/kernels/reverb_classic.o $(BUILD)/kernels/reverb_network.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@

# Optional comparative host throughput benchmark; not a regression gate.
REVERB_BENCH_SRC := $(filter-out fx_reverb_spring_parametric.c fx_reverb_spring_hybrid.c,$(wildcard fx_reverb_*.c)) $(wildcard kernels/reverb_*.c) kernels/legacy_time_common.c kernels/legacy_dsp_utils.c tests/reference/oracle_reverb.c tests/reference/oracle_kernel.c
.PHONY: bench-reverb
bench-reverb: $(BUILD)/bench_reverb
	$(BUILD)/bench_reverb
$(BUILD)/bench_reverb: tests/bench_reverb.c $(REVERB_BENCH_SRC) $(HEADERS) tests/reference/oracle_reverb.h tests/reference/oracle_kernel.h Makefile
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -I. -Ikernels $< $(REVERB_BENCH_SRC) $(LDFLAGS) -lm -o $@

$(BUILD)/test_reverb_classic_resize: tests/test_reverb_resize.c $(BUILD)/fx_reverb_classic.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_classic.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=reverb_classic -DFX_TEST_HEADER='"fx_reverb_classic.h"' -DFX_TEST_FIRST_MODE=0 -DFX_TEST_LAST_MODE=0 $< $(BUILD)/fx_reverb_classic.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_classic.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@

$(BUILD)/test_reverb_spatial_resize: tests/test_reverb_resize.c $(BUILD)/fx_reverb_spatial.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_network.o $(BUILD)/kernels/reverb_spatial.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=reverb_spatial -DFX_TEST_HEADER='"fx_reverb_spatial.h"' -DFX_TEST_FIRST_MODE=1 -DFX_TEST_LAST_MODE=3 $< $(BUILD)/fx_reverb_spatial.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_network.o $(BUILD)/kernels/reverb_spatial.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@

$(BUILD)/test_reverb_nonlinear_resize: tests/test_reverb_resize.c $(BUILD)/fx_reverb_nonlinear.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_network.o $(BUILD)/kernels/reverb_nonlinear.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=reverb_nonlinear -DFX_TEST_HEADER='"fx_reverb_nonlinear.h"' -DFX_TEST_FIRST_MODE=5 -DFX_TEST_LAST_MODE=6 $< $(BUILD)/fx_reverb_nonlinear.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_network.o $(BUILD)/kernels/reverb_nonlinear.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@

$(BUILD)/test_reverb_legacy_spring_resize: tests/test_reverb_resize.c $(BUILD)/fx_reverb_legacy_spring.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_legacy_spring.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DFX_TEST_MODULE=reverb_legacy_spring -DFX_TEST_HEADER='"fx_reverb_legacy_spring.h"' -DFX_TEST_FIRST_MODE=4 -DFX_TEST_LAST_MODE=4 -DFX_TEST_LEGACY_SPRING_SIZE=1 $< $(BUILD)/fx_reverb_legacy_spring.o $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/reverb_legacy_spring.o $(BUILD)/kernels/legacy_dsp_utils.o $(BUILD)/kernels/legacy_time_common.o $(LDFLAGS) -lm -o $@

$(BUILD)/test_reverb_fir: tests/test_reverb_fir.c $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/legacy_time_common.o $(BUILD)/kernels/legacy_dsp_utils.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. $< $(BUILD)/kernels/reverb_common.o $(BUILD)/kernels/legacy_time_common.o $(BUILD)/kernels/legacy_dsp_utils.o $(LDFLAGS) -lm -o $@

REVERB_TESTS := $(filter $(BUILD)/test_reverb_%,$(TESTS))
.PHONY: test-reverb
test-reverb: $(REVERB_TESTS)
	@set -e; for t in $(REVERB_TESTS); do $$t; done

# Frozen combined module and original 24k lab are test-only.
SPRING_OLD := tests/reference/spring_combined
SPRING_OLD_SRC := $(SPRING_OLD)/fx_reverb_spring.c $(SPRING_OLD)/kernels/spring_core.c
SPRING_OLD_HEADERS := $(wildcard $(SPRING_OLD)/*.h $(SPRING_OLD)/kernels/*.h)
$(BUILD)/test_spring_core_equivalence: tests/test_spring_core_equivalence.c $(SPRING_OLD_SRC) $(SPRING_OLD_HEADERS) experiments/spring/spring_lab.c experiments/spring/spring_lab.h $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -I$(SPRING_OLD) -I. $< $(SPRING_OLD)/kernels/spring_core.c experiments/spring/spring_lab.c $(LDFLAGS) -lm -o $@
$(BUILD)/test_reverb_spring_parametric: tests/test_spring_split.c $(BUILD)/fx_reverb_spring_parametric.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DSPRING_TEST_HYBRID=0 $< $(BUILD)/fx_reverb_spring_parametric.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_spring_parametric_oracle: tests/test_spring_split.c $(SPRING_OLD_SRC) $(SPRING_OLD_HEADERS) $(SPRING_OLD)/bridge.c $(BUILD)/fx_reverb_spring_parametric.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -I$(SPRING_OLD) -DSPRING_TEST_HYBRID=0 -DSPRING_TEST_ORACLE=1 $< $(SPRING_OLD_SRC) $(SPRING_OLD)/bridge.c $(BUILD)/fx_reverb_spring_parametric.o $(LDFLAGS) -lm -o $@
$(BUILD)/bench_spring_parametric: tests/bench_spring_split.c $(BUILD)/fx_reverb_spring_parametric.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DSPRING_TEST_HYBRID=0 $< $(BUILD)/fx_reverb_spring_parametric.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_reverb_spring_hybrid: tests/test_spring_split.c $(BUILD)/fx_reverb_spring_hybrid.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DSPRING_TEST_HYBRID=1 $< $(BUILD)/fx_reverb_spring_hybrid.o $(LDFLAGS) -lm -o $@
$(BUILD)/test_spring_hybrid_oracle: tests/test_spring_split.c $(SPRING_OLD_SRC) $(SPRING_OLD_HEADERS) $(SPRING_OLD)/bridge.c $(BUILD)/fx_reverb_spring_hybrid.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -I$(SPRING_OLD) -DSPRING_TEST_HYBRID=1 -DSPRING_TEST_ORACLE=1 $< $(SPRING_OLD_SRC) $(SPRING_OLD)/bridge.c $(BUILD)/fx_reverb_spring_hybrid.o $(LDFLAGS) -lm -o $@
$(BUILD)/bench_spring_hybrid: tests/bench_spring_split.c $(BUILD)/fx_reverb_spring_hybrid.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -DSPRING_TEST_HYBRID=1 $< $(BUILD)/fx_reverb_spring_hybrid.o $(LDFLAGS) -lm -o $@
.PHONY: test-spring bench-spring
test-spring: $(BUILD)/test_reverb_spring_parametric $(BUILD)/test_reverb_spring_hybrid $(BUILD)/test_spring_parametric_oracle $(BUILD)/test_spring_hybrid_oracle $(BUILD)/test_spring_core_equivalence $(BUILD)/test_spring_measured $(BUILD)/test_fx_float $(BUILD)/test_spring_parametric_lifecycle $(BUILD)/test_spring_hybrid_lifecycle $(BUILD)/test_spring_src
	@set -e; for t in $^; do $$t; done
bench-spring: $(BUILD)/bench_spring_parametric $(BUILD)/bench_spring_hybrid
	$(BUILD)/bench_spring_parametric
	$(BUILD)/bench_spring_hybrid 1024
	$(BUILD)/bench_spring_hybrid 1536
	$(BUILD)/bench_spring_hybrid 2048

# Real measured, provisional IR test assets; never part of libeffects.a.
SPRING_TEST_IR := $(wildcard experiments/spring/ir/prepared/*.h)
$(BUILD)/test_spring_measured: tests/test_spring_measured.c $(BUILD)/fx_reverb_spring_hybrid.o $(HEADERS) $(SPRING_TEST_IR)
	$(CC) $(STRICT) $(CFLAGS) -I. $< $(BUILD)/fx_reverb_spring_hybrid.o $(LDFLAGS) -lm -o $@
.PHONY: test-spring-ir
test-spring-ir: $(BUILD)/test_spring_measured
	$(BUILD)/test_spring_measured

# Host regression for the portable binary32 classification helper.
$(BUILD)/test_fx_float: tests/test_fx_float.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -I. $< $(LDFLAGS) -lm -o $@

$(BUILD)/test_spring_parametric_lifecycle: tests/test_spring_lifecycle.c $(SPRING_OLD_SRC) $(SPRING_OLD_HEADERS) $(SPRING_OLD)/bridge.c $(BUILD)/fx_reverb_spring_parametric.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -I$(SPRING_OLD) -DSPRING_TEST_HYBRID=0 $< $(SPRING_OLD_SRC) $(SPRING_OLD)/bridge.c $(BUILD)/fx_reverb_spring_parametric.o $(LDFLAGS) -lm -o $@

$(BUILD)/test_spring_hybrid_lifecycle: tests/test_spring_lifecycle.c $(SPRING_OLD_SRC) $(SPRING_OLD_HEADERS) $(SPRING_OLD)/bridge.c $(BUILD)/fx_reverb_spring_hybrid.o $(HEADERS)
	$(CC) $(STRICT) $(CFLAGS) -I. -I$(SPRING_OLD) -DSPRING_TEST_HYBRID=1 $< $(SPRING_OLD_SRC) $(SPRING_OLD)/bridge.c $(BUILD)/fx_reverb_spring_hybrid.o $(LDFLAGS) -lm -o $@

# Test private SRC helpers in the real Parametric translation unit.
$(BUILD)/test_spring_src: tests/test_spring_src.c fx_reverb_spring_parametric.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) -I. $< $(LDFLAGS) -lm -o $@

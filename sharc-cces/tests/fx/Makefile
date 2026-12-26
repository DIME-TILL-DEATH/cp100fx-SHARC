CC ?= cc
CFLAGS ?= -O2 -g
STRICT := -std=c99 -Wall -Wextra -Werror -pedantic -Wno-unknown-pragmas -ffp-contract=off -fno-fast-math
SRC := ../../source
FX := $(SRC)/dsp/effects
CORE := $(SRC)/dsp/dsp_chain.c $(SRC)/audio/audio.c $(FX)/fx_common.c $(FX)/fx_noise_gate.c
SLOTS := $(FX)/fx_slots.c $(FX)/kernels/legacy_dsp_utils.c $(FX)/kernels/legacy_flanger.c $(FX)/kernels/legacy_chorus.c $(FX)/kernels/legacy_compressor.c $(FX)/kernels/legacy_eq.c $(FX)/kernels/legacy_phaser.c $(FX)/kernels/legacy_resonance_filter.c
EXT := $(FX)/fx_slots.c $(FX)/fx_extended.c $(FX)/fx_spatial.c $(FX)/fx_delay_xfade.c $(wildcard $(FX)/kernels/*.c)
HEADERS := $(wildcard $(FX)/*.h $(FX)/kernels/*.h) $(SRC)/dsp/dsp_chain.h $(SRC)/config.h
BUILD ?= build
.PHONY: test sanitize clean
test: $(BUILD)/default $(BUILD)/gate $(BUILD)/slots $(BUILD)/extended
	$(BUILD)/default
	$(BUILD)/gate
	$(BUILD)/slots
	$(BUILD)/extended
$(BUILD):
	mkdir -p $@
$(BUILD)/default: test_fx_chain.c $(CORE) $(HEADERS) | $(BUILD)
	$(CC) $(STRICT) $(CFLAGS) $< $(CORE) $(LDFLAGS) -lm -o $@
$(BUILD)/gate: test_fx_chain.c $(CORE) $(HEADERS) | $(BUILD)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_FX_GATE=1 $< $(CORE) $(LDFLAGS) -lm -o $@
$(BUILD)/slots: test_fx_chain.c $(CORE) $(SLOTS) $(HEADERS) | $(BUILD)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_FX_GATE=1 -DCP100FX_FX_SLOTS=1 $< $(CORE) $(SLOTS) $(LDFLAGS) -lm -o $@
$(BUILD)/extended: test_fx_chain.c $(CORE) $(EXT) $(HEADERS) | $(BUILD)
	$(CC) $(STRICT) $(CFLAGS) -DCP100FX_FX_HOST_EXTENDED=1 $< $(CORE) $(EXT) $(LDFLAGS) -lm -o $@
sanitize:
	$(MAKE) BUILD=build-sanitize CFLAGS="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie" LDFLAGS="-fsanitize=address,undefined -no-pie" test
clean:
	rm -rf build build-sanitize

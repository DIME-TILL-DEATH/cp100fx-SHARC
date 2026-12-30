CC ?= cc
CFLAGS ?= -O2 -g
STRICT := -std=c99 -Wall -Wextra -Werror -pedantic -Wno-unknown-pragmas -Ddm= -ffp-contract=off -fno-fast-math
BUILD ?= build
LIB := ../../../effect-library
SRC := ../../source
NAMES := eq master_eq chorus flanger phaser tremolo resonance_filter
MODULES := $(addprefix $(BUILD)/test_,$(NAMES))
HEADERS := $(wildcard $(LIB)/*.h $(LIB)/kernels/*.h $(SRC)/modules/*.h $(SRC)/modules/*/*.h $(SRC)/dsp/*.h $(SRC)/memory/*.h)
COMMON := $(LIB)/kernels/legacy_dsp_utils.c
.PHONY: test word-test sanitize clean
test: $(MODULES) $(BUILD)/test_chain $(BUILD)/test_pool $(BUILD)/test_pool_baked
	@set -e; for t in $(MODULES) $(BUILD)/test_chain $(BUILD)/test_pool $(BUILD)/test_pool_baked; do $$t; done
word-test:
	$(MAKE) BUILD=build-word CFLAGS="$(CFLAGS) -DFX_WORD_ADDRESS=1" test
sanitize:
	$(MAKE) BUILD=build-sanitize CFLAGS="-O1 -g -fsanitize=undefined -fno-sanitize-recover=all" test

# Each adapter is linked independently, using exactly the library algorithm
# and kernel used by the target project. The explicit rules keep one effect per binary.
define fx_rule
$(BUILD)/test_$(1): test_fx.c $(SRC)/modules/$(1)/$(1).c $(LIB)/fx_$(1).c $(LIB)/kernels/legacy_$(2).c $(COMMON) $(HEADERS)
	@mkdir -p $$(@D)
	$(CC) $(STRICT) $(CFLAGS) -DFX_TEST_NAME=$(1) -DFX_TEST_HEADER='"fx_$(1).h"' -DFX_TEST_ADAPTER_HEADER='"$(1)/$(1).h"' -I$(LIB) -I$(SRC)/modules $$(filter %.c,$$^) -lm -o $$@
endef
$(foreach name,$(NAMES),$(eval $(call fx_rule,$(name),$(name))))

FX_SOURCES := $(foreach name,$(NAMES),$(SRC)/modules/$(name)/$(name).c $(LIB)/fx_$(name).c $(LIB)/kernels/legacy_$(name).c)
$(BUILD)/test_chain: test_chain.c $(SRC)/dsp/dsp_chain.c $(SRC)/audio/audio.c $(SRC)/memory/fx_pool.c $(FX_SOURCES) $(COMMON) $(HEADERS)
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

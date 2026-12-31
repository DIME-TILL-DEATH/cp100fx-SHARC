CC = gcc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra -Werror -pedantic

ifeq ($(OS),Windows_NT)
EXEEXT = .exe
PYTHON = python
# MinGW ships no libubsan; trap on undefined behaviour instead of linking the runtime.
UBSAN_FLAGS = -fsanitize=undefined -fsanitize-undefined-trap-on-error
else
EXEEXT =
PYTHON = python3
UBSAN_FLAGS = -fsanitize=undefined -fno-sanitize-recover=all
endif

NAM_MODULE = ../../source/modules/nam
NAM_INCLUDE = $(NAM_MODULE)/reference
REF_SRC = $(NAM_INCLUDE)/nam_a2_ref.c
BLOB_SRC = $(NAM_INCLUDE)/nam_a2_blob.c
TEST_REF = test_a2_ref$(EXEEXT)
TEST_BLOB = test_a2_blob$(EXEEXT)
TEST_SCALAR = test_a2_scalar$(EXEEXT)
TEST_MEMORY = test_memory$(EXEEXT)
TEST_PROFILE = test_profile$(EXEEXT)
TEST_AUDIO_PERF = test_audio_perf$(EXEEXT)
TEST_DSP_CHAIN = test_dsp_chain$(EXEEXT)
TEST_DSP_CHAIN_OFF = test_dsp_chain_off$(EXEEXT)

.PHONY: all test test-c test-python sanitize sanitize-ubsan sanitize-address clean

all: test

test: test-c test-python

test-c: $(TEST_REF) $(TEST_BLOB) $(TEST_SCALAR) $(TEST_MEMORY) $(TEST_PROFILE) $(TEST_AUDIO_PERF) $(TEST_DSP_CHAIN) $(TEST_DSP_CHAIN_OFF)
	./$(TEST_REF)
	./$(TEST_BLOB)
	./$(TEST_SCALAR)
	./$(TEST_MEMORY)
	./$(TEST_PROFILE)
	./$(TEST_AUDIO_PERF)
	./$(TEST_DSP_CHAIN)
	./$(TEST_DSP_CHAIN_OFF)

test-python: $(TEST_MEMORY)
	$(PYTHON) -m unittest -v test_nam_a2_convert.py test_nam_a2_full_pack.py

$(TEST_REF): $(REF_SRC) $(NAM_INCLUDE)/nam_a2_ref.h test_a2_ref.c
	$(CC) $(CFLAGS) $(REF_SRC) test_a2_ref.c -lm -o $@

$(TEST_BLOB): $(BLOB_SRC) $(NAM_INCLUDE)/nam_a2_blob.h test_a2_blob.c
	$(CC) $(CFLAGS) $(BLOB_SRC) test_a2_blob.c -o $@

$(TEST_SCALAR): $(REF_SRC) $(NAM_INCLUDE)/nam_a2_scalar.c $(NAM_INCLUDE)/nam_a2_ref.h $(NAM_INCLUDE)/nam_a2_scalar.h test_a2_scalar.c
	$(CC) $(CFLAGS) $(REF_SRC) $(NAM_INCLUDE)/nam_a2_scalar.c test_a2_scalar.c -lm -o $@

$(TEST_MEMORY): ../test_memory.c ../../source/memory/sdram.c \
		../../source/memory/sdram.h ../../source/memory/memory_guard.h \
		../../source/config.h $(NAM_MODULE)/pipeline/nam_pipeline_loader.c \
		$(NAM_MODULE)/pipeline/nam_pipeline_loader.h $(NAM_MODULE)/pipeline/nam_profile_mode.h \
		$(NAM_MODULE)/pipeline/nam_profile_layout.h
	$(CC) $(CFLAGS) -Wno-unknown-pragmas $< -o $@

$(TEST_PROFILE): test_profile.c $(REF_SRC) $(NAM_INCLUDE)/nam_a2_ref.h \
		$(NAM_MODULE)/pipeline/nam_pipeline_loader.c $(NAM_MODULE)/pipeline/nam_pipeline_loader.h \
		$(NAM_MODULE)/pipeline/nam_profile.h $(NAM_MODULE)/pipeline/nam_profile_layout.h \
		$(NAM_MODULE)/pipeline/nam_profile_image.h $(NAM_MODULE)/pipeline/nam_profile_mode.h
	$(CC) $(CFLAGS) -Wno-unknown-pragmas -ffp-contract=off $< $(REF_SRC) -lm -o $@

$(TEST_AUDIO_PERF): test_audio_perf.c ../../source/audio/audio_perf_core.h ../../source/audio/audio_perf.h
	$(CC) $(CFLAGS) $< -o $@

DSP_DEPS = test_dsp_chain.c ../../source/audio/audio.c ../../source/audio/audio.h \
		../../source/config.h ../../source/dsp/dsp_chain.c \
		../../source/dsp/dsp_chain.h ../../source/modules/nam/nam.c \
		../../source/modules/nam/nam.h $(NAM_MODULE)/pipeline/nam_profile_mode.h \
		$(NAM_MODULE)/pipeline/nam_pipeline_loader.h \
		../../source/modules/ir/ir.c ../../source/dsp/accel_resource.c ../../source/modules/ir/ir.h ../mock/fira_backend.c \
		../../source/modules/gate/gate.c ../../source/modules/gate/gate.h \
		../../source/memory/fx_pool.c ../../source/memory/fx_pool.h
# The lifecycle regression is separate from the isolated trained comparison.
# Do not inherit its optional profile flags from a caller's CFLAGS.
DSP_FLAGS = -Wno-unknown-pragmas -ffp-contract=off -UCP100FX_NAM_PROFILE \
		-UCP100FX_NAM_TRAINED -UCP100FX_NAM_AUDIO_TEST

$(TEST_DSP_CHAIN): $(DSP_DEPS)
	$(CC) $(CFLAGS) $(DSP_FLAGS) -DCP100FX_NAM_AUDIO_TEST=1 $< ../../source/audio/audio.c ../../source/modules/ir/ir.c ../../source/dsp/accel_resource.c ../mock/fira_backend.c ../../source/modules/gate/gate.c ../../source/memory/fx_pool.c -lm -o $@

$(TEST_DSP_CHAIN_OFF): $(DSP_DEPS)
	$(CC) $(CFLAGS) $(DSP_FLAGS) -DCP100FX_NAM_AUDIO_TEST=0 $< ../../source/audio/audio.c ../../source/modules/ir/ir.c ../../source/dsp/accel_resource.c ../mock/fira_backend.c ../../source/modules/gate/gate.c ../../source/memory/fx_pool.c -lm -o $@

sanitize:
	$(MAKE) clean
	$(MAKE) test CFLAGS="-std=c99 -O1 -g -Wall -Wextra -Werror -pedantic $(UBSAN_FLAGS)"

sanitize-ubsan: sanitize

sanitize-address:
	$(MAKE) clean
	$(MAKE) test CFLAGS="-std=c99 -O1 -g -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined"

clean:
	$(PYTHON) -c "from pathlib import Path; import shutil; [p.unlink() for p in (Path('test_a2_ref'), Path('test_a2_ref.exe'), Path('test_a2_blob'), Path('test_a2_blob.exe'), Path('test_a2_scalar'), Path('test_a2_scalar.exe'), Path('test_memory'), Path('test_memory.exe'), Path('test_profile'), Path('test_profile.exe'), Path('test_audio_perf'), Path('test_audio_perf.exe'), Path('test_dsp_chain'), Path('test_dsp_chain.exe'), Path('test_dsp_chain_off'), Path('test_dsp_chain_off.exe')) if p.exists()]; [shutil.rmtree(p) for p in (Path('__pycache__'), Path('../../../tools/__pycache__')) if p.exists()]"

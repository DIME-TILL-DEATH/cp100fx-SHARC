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

REF_SRC = ../../source/nam/nam_a2_ref.c
BLOB_SRC = ../../source/nam/nam_a2_blob.c
NAM_INCLUDE = ../../source/nam
TEST_REF = test_a2_ref$(EXEEXT)
TEST_BLOB = test_a2_blob$(EXEEXT)
TEST_SCALAR = test_a2_scalar$(EXEEXT)
TEST_SIMD = test_a2_simd$(EXEEXT)
TEST_STREAM_LAYER = test_a2_stream_layer$(EXEEXT)

.PHONY: all test test-c test-python sanitize sanitize-ubsan sanitize-address clean

all: test

test: test-c test-python

test-c: $(TEST_REF) $(TEST_BLOB) $(TEST_SCALAR) $(TEST_SIMD) $(TEST_STREAM_LAYER)
	./$(TEST_REF)
	./$(TEST_BLOB)
	./$(TEST_SCALAR)
	./$(TEST_SIMD)
	./$(TEST_STREAM_LAYER)

test-python:
	$(PYTHON) -m unittest -v test_nam_a2_convert.py test_nam_a2_full_pack.py

$(TEST_REF): $(REF_SRC) $(NAM_INCLUDE)/nam_a2_ref.h test_a2_ref.c
	$(CC) $(CFLAGS) $(REF_SRC) test_a2_ref.c -lm -o $@

$(TEST_BLOB): $(BLOB_SRC) $(NAM_INCLUDE)/nam_a2_blob.h test_a2_blob.c
	$(CC) $(CFLAGS) $(BLOB_SRC) test_a2_blob.c -o $@

$(TEST_SCALAR): $(REF_SRC) ../../source/nam/nam_a2_scalar.c $(NAM_INCLUDE)/nam_a2_ref.h $(NAM_INCLUDE)/nam_a2_scalar.h test_a2_scalar.c
	$(CC) $(CFLAGS) $(REF_SRC) ../../source/nam/nam_a2_scalar.c test_a2_scalar.c -lm -o $@

$(TEST_SIMD): ../../source/nam/nam_a2_simd.c $(NAM_INCLUDE)/nam_a2_simd.h test_a2_simd.c
	$(CC) $(CFLAGS) -DNAM_A2_SIMD_HOST_TEST ../../source/nam/nam_a2_simd.c test_a2_simd.c -lm -o $@


$(TEST_STREAM_LAYER): ../../source/nam/nam_a2_simd.c ../../source/nam/nam_a2_stream_layer.c $(NAM_INCLUDE)/nam_a2_simd.h $(NAM_INCLUDE)/nam_a2_stream_layer.h test_a2_stream_layer.c
	$(CC) $(CFLAGS) -DNAM_A2_SIMD_HOST_TEST -DNAM_A2_STREAM_HOST_TEST ../../source/nam/nam_a2_simd.c ../../source/nam/nam_a2_stream_layer.c test_a2_stream_layer.c -lm -o $@

sanitize:
	$(MAKE) clean
	$(MAKE) test CFLAGS="-std=c99 -O1 -g -Wall -Wextra -Werror -pedantic $(UBSAN_FLAGS)"

sanitize-ubsan: sanitize

sanitize-address:
	$(MAKE) clean
	$(MAKE) test CFLAGS="-std=c99 -O1 -g -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined"

clean:
	$(PYTHON) -c "from pathlib import Path; import shutil; [p.unlink() for p in (Path('test_a2_ref'), Path('test_a2_ref.exe'), Path('test_a2_blob'), Path('test_a2_blob.exe'), Path('test_a2_scalar'), Path('test_a2_scalar.exe'), Path('test_a2_simd'), Path('test_a2_simd.exe'), Path('test_a2_stream_layer'), Path('test_a2_stream_layer.exe')) if p.exists()]; [shutil.rmtree(p) for p in (Path('__pycache__'), Path('../../source/nam/tools/__pycache__')) if p.exists()]"

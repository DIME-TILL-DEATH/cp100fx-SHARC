CC ?= cc
PYTHON ?= python3
CFLAGS ?= -std=c99 -O2 -Wall -Wextra -Werror -pedantic

REF_SRC = ../../source/nam/nam_a2_ref.c
BLOB_SRC = ../../source/nam/nam_a2_blob.c
NAM_INCLUDE = ../../source/nam

.PHONY: all test test-c test-python clean sanitize

all: test

test: test-c test-python

test-c: test_a2_ref test_a2_blob
	./test_a2_ref
	./test_a2_blob

test-python:
	$(PYTHON) -m unittest -v test_nam_a2_convert.py

test_a2_ref: $(REF_SRC) $(NAM_INCLUDE)/nam_a2_ref.h test_a2_ref.c
	$(CC) $(CFLAGS) $(REF_SRC) test_a2_ref.c -lm -o $@

test_a2_blob: $(BLOB_SRC) $(NAM_INCLUDE)/nam_a2_blob.h test_a2_blob.c
	$(CC) $(CFLAGS) $(BLOB_SRC) test_a2_blob.c -o $@

sanitize:
	$(MAKE) clean
	$(MAKE) test CFLAGS="-std=c99 -O1 -g -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined"

clean:
	rm -f test_a2_ref test_a2_blob
	rm -rf __pycache__ ../../source/nam/tools/__pycache__

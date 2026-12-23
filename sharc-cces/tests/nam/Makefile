CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra -Werror -pedantic
.PHONY: all test clean
all: test_a2_ref
test_a2_ref: ../../source/nam/nam_a2_ref.c ../../source/nam/nam_a2_ref.h test_a2_ref.c
	$(CC) $(CFLAGS) ../../source/nam/nam_a2_ref.c test_a2_ref.c -lm -o $@
test: test_a2_ref
	./test_a2_ref
clean:
	rm -f test_a2_ref

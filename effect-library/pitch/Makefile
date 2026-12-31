CC ?= cc
CFLAGS ?= -O2 -std=c99 -Wall -Wextra -Werror -pedantic
LDLIBS ?= -lm
.PHONY: test sanitize clean
test: test_pitch
	./test_pitch
test_pitch: classic.c adt.c test.c classic.h adt.h ../fx.h
	$(CC) $(CFLAGS) classic.c adt.c test.c $(LDLIBS) -o $@
sanitize:
	$(CC) $(CFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer classic.c adt.c test.c $(LDLIBS) -o test_pitch_san
	./test_pitch_san
clean:
	rm -f test_pitch test_pitch_san

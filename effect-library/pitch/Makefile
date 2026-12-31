CC ?= cc
CFLAGS ?= -O2 -std=c99 -Wall -Wextra -Werror -pedantic
LDLIBS ?= -lm
.PHONY: test sanitize clean
test: test_pitch test_octave test_poly
	./test_pitch
	./test_octave
	./test_poly
test_pitch: classic.c adt.c test.c classic.h adt.h ../fx.h
	$(CC) $(CFLAGS) classic.c adt.c test.c $(LDLIBS) -o $@
test_octave: octave.c test_octave.c octave.h ../fx.h
	$(CC) $(CFLAGS) octave.c test_octave.c $(LDLIBS) -o $@
test_poly: poly.c test_poly.c poly.h ../fx.h
	$(CC) $(CFLAGS) poly.c test_poly.c $(LDLIBS) -o $@
sanitize:
	$(CC) $(CFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer classic.c adt.c test.c $(LDLIBS) -o test_pitch_san
	./test_pitch_san
	$(CC) $(CFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer octave.c test_octave.c $(LDLIBS) -o test_octave_san
	./test_octave_san
	$(CC) $(CFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer poly.c test_poly.c $(LDLIBS) -o test_poly_san
	./test_poly_san
clean:
	rm -f test_pitch test_pitch_san test_octave test_octave_san test_poly test_poly_san

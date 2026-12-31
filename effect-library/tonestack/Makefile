CC ?= cc
CFLAGS ?= -O2 -g
STRICT := -std=c99 -Wall -Wextra -Werror -pedantic -ffp-contract=off -fno-fast-math
BUILD ?= build
SOURCES := design.c kernel.c
.PHONY: all test quick sanitize sanitize-quick bench clean
all: $(BUILD)/test $(BUILD)/bench
$(BUILD)/test: $(SOURCES) test.c tonestack.h
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) $(SOURCES) test.c $(LDFLAGS) -lm -o $@
$(BUILD)/bench: $(SOURCES) bench.c tonestack.h
	@mkdir -p $(@D)
	$(CC) $(STRICT) $(CFLAGS) $(SOURCES) bench.c $(LDFLAGS) -lm -o $@
test: $(BUILD)/test
	./$(BUILD)/test
quick: $(BUILD)/test
	./$(BUILD)/test quick
sanitize:
	$(MAKE) BUILD=build-sanitize CFLAGS="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie" LDFLAGS="-fsanitize=address,undefined -no-pie" test
sanitize-quick:
	$(MAKE) BUILD=build-sanitize CFLAGS="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie" LDFLAGS="-fsanitize=address,undefined -no-pie" quick
bench: $(BUILD)/bench
	./$(BUILD)/bench
clean:
	rm -rf build build-sanitize

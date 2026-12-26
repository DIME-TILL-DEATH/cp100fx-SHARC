# Isolated host references; never a CCES or production build.
CC ?= cc
AR ?= ar
CFLAGS ?= -O2 -g
CPPFLAGS += -I../../source/legacy_modules
STRICT := -std=c99 -Wall -Wextra -Werror -ffp-contract=off -fno-fast-math
LDLIBS += -lm
BUILD ?= build
SRC := ../../source/legacy_modules
MODULES := $(sort $(wildcard $(SRC)/legacy_*.c))
OBJECTS := $(patsubst $(SRC)/%.c,$(BUILD)/%.o,$(MODULES))
TEST_SOURCES := $(sort $(wildcard ../test_legacy_*.c))
TESTS := $(patsubst ../%.c,$(BUILD)/%,$(TEST_SOURCES))
LIB := $(BUILD)/liblegacy_modules.a
.PHONY: all test sanitize clean
all: $(LIB) $(TESTS)
$(BUILD):
	mkdir -p $@
$(BUILD)/%.o: $(SRC)/%.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(STRICT) -MMD -MP -c $< -o $@
$(LIB): $(OBJECTS)
	$(AR) rcs $@ $^
$(BUILD)/test_legacy_%: ../test_legacy_%.c $(LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(STRICT) -MMD -MP -MF $@.d $< $(LIB) $(LDFLAGS) $(LDLIBS) -o $@
test: all
	@set -e; for t in $(TESTS); do echo "=== $$t ==="; "$$t"; done
sanitize:
	$(MAKE) BUILD=build-sanitize CFLAGS="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie" LDFLAGS="-fsanitize=address,undefined -no-pie" test
clean:
	rm -rf build build-sanitize
-include $(OBJECTS:.o=.d) $(addsuffix .d,$(TESTS))

#!/bin/sh
set -eu
cd "$(dirname "$0")"
dir=$(mktemp -d)
trap 'rm -f "$dir/test"; rmdir "$dir"' EXIT
flags="-std=c99 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all"
"${CC:-cc}" $flags test_audio.c ../source/audio/audio.c -o "$dir/test"
"$dir/test"
"${CC:-cc}" $flags -DDSP_SPI_CONTROL=1 test_control.c ../source/control/registers.c \
    ../source/audio/audio.c ../source/audio/meters.c -o "$dir/test"
"$dir/test"
# The target pointer is one 32-bit word. Never dereference a mock DMA index.
"${CC:-cc}" $flags -DDSP_SPI_CONTROL=1 -Wno-pointer-to-int-cast -Imock \
    test_spi_port.c -o "$dir/test"
"$dir/test"

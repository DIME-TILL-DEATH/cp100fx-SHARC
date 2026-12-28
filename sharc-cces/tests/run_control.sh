#!/bin/sh
set -eu
cd "$(dirname "$0")"
dir=$(mktemp -d)
trap 'rm -f "$dir/test"; rmdir "$dir"' EXIT
flags="-std=c99 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all"
"${CC:-cc}" $flags test_audio.c ../source/audio/audio.c -o "$dir/test"
"$dir/test"
"${CC:-cc}" $flags -Ddm= -Wno-unknown-pragmas test_control.c ../source/control/registers.c \
    ../source/control/master_registers.c ../source/control/system_registers.c \
    ../source/control/nam_registers.c ../source/dsp/nam_update.c ../source/dsp/dsp_chain.c \
    mock/nam_backend.c \
    ../source/audio/audio.c ../source/audio/meters.c -o "$dir/test"
"$dir/test"
# The target pointer is one 32-bit word. Never dereference a mock DMA index.
"${CC:-cc}" $flags -Wno-pointer-to-int-cast -Imock \
    test_spi_port.c -o "$dir/test"
"$dir/test"
"${CC:-cc}" $flags test_startup.c ../source/audio/audio.c ../source/audio/meters.c -o "$dir/test"
"$dir/test"
# The profiling entry still bypasses audio and control. Stub only CCES syntax.
"${CC:-cc}" $flags -Wno-unknown-pragmas -Ddm= -DCP100FX_NAM_PROFILE=1 \
    -include mock/sysreg.h -fsyntax-only ../source/cp100fx_app.c

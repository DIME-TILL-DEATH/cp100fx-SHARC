#!/bin/sh
set -eu
cd "$(dirname "$0")"
dir=$(mktemp -d)
trap 'rm -f "$dir/test"; rmdir "$dir"' EXIT
flags="-std=c99 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all"
fx_sources=""
for effect in eq chorus flanger phaser tremolo resonance_filter; do
    fx_sources="$fx_sources ../source/modules/$effect/$effect.c ../source/modules/$effect/legacy_$effect.c"
done
fx_sources="$fx_sources ../source/modules/common/legacy_dsp_utils.c"
"${CC:-cc}" $flags test_audio.c ../source/audio/audio.c -o "$dir/test"
"$dir/test"
"${CC:-cc}" $flags -Ddm= -Wno-unknown-pragmas test_control.c ../source/control/registers.c \
    ../source/control/master_registers.c ../source/control/system_registers.c \
    ../source/control/nam_registers.c ../source/modules/nam/nam_update.c ../source/dsp/dsp_chain.c ../source/memory/fx_pool.c \
    mock/nam_backend.c mock/fira_backend.c ../source/modules/ir/ir.c ../source/dsp/accel_resource.c ../source/control/ir_registers.c \
    ../source/modules/gate/gate.c ../source/control/gate_registers.c \
    ../source/audio/audio.c ../source/audio/meters.c $fx_sources -lm -o "$dir/test"
"$dir/test"
"${CC:-cc}" $flags -Wno-unknown-pragmas test_ir.c ../source/modules/ir/ir.c ../source/dsp/accel_resource.c \
    ../source/control/ir_registers.c mock/fira_backend.c -lm -o "$dir/test"
"$dir/test"
"${CC:-cc}" $flags -Wno-unknown-pragmas -Wno-pointer-to-int-cast -Imock/fira -Imock \
    test_fira.c -o "$dir/test"
"$dir/test"
"${CC:-cc}" $flags -Wno-unknown-pragmas test_gate.c ../source/modules/gate/gate.c \
    fx/reference/fx_noise_gate.c -lm -o "$dir/test"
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

# Full 32 MiB logical qualification, guards and last-word fault injection.
"${CC:-cc}" $flags test_sdram_full.c -o "$dir/test"
"$dir/test"

# Same driver and pool through the new normal DEV_BOARD configuration.
"${CC:-cc}" $flags -DCP100FX_DEV_SDRAM_DEFAULT=1 test_sdram_full.c -o "$dir/test"
"$dir/test"
# Other boards and explicit internal fallback must never expose the pool.
for cfg in "-DCP100FX_DEV_SDRAM_DEFAULT=1 -DMONO_MODEL" "-DCP100FX_DEV_SDRAM_DEFAULT=1 -DSTEREO_MODEL" "-DCP100FX_DEV_SDRAM_DEFAULT=1 -DCP100FX_USE_EXTERNAL_SDRAM=0"; do
    "${CC:-cc}" $flags $cfg test_sdram_off.c -o "$dir/test"
    "$dir/test"
done

"${CC:-cc}" $flags test_accel_resource.c ../source/dsp/accel_resource.c mock/fira_backend.c -o "$dir/test"
"$dir/test"

"${CC:-cc}" $flags test_spatial_memory.c ../source/memory/spatial_memory.c -o "$dir/test"
"$dir/test"

// SPDX-License-Identifier: GPL-3.0-only
// CP100FX ADSP-21489 A2-Full streaming pipeline.
// Adapted from hx-stomp-nam/src/sharc/nam_a2_simd.asm.
// Upstream: https://github.com/nocaseguy/hx-stomp-nam
// See repository LICENSE and THIRD_PARTY_NOTICES.md.
//
// Complete two-PE pipeline validated in the isolated ADSP-21489 Release
// simulator harness (25 Dec 2026). Only the default schedule is validated.
#ifndef NAM_DOT_X2
#define NAM_DOT_X2 0
#endif
// Code, scratch and fixed MODEL require the HX-style linker reservations.
// Linked into the application; audio dispatch awaits IRQ/ABI review.

// nam_a2_simd.asm - NAM A2-Full (8 channels) using both processing elements.
//
// Same arithmetic as nam_a2.asm, two output channels at a time: PEx computes
// channel 2p while PEy computes channel 2p+1. Inputs are read through I1 with
// broadcast loads so both elements see the same value; weights are stored
// interleaved (channel 2p, channel 2p+1) and read in pairs through I8.
//
// What keeps the instruction count near the multiply count:
//   - a layer's taps are next to each other in its ring, oldest first, so the
//     dot product reads them where they are. A convolution with dilation d
//     wants the samples from d, 2d, .. (K-1)d ago. The ring has (K-1)d + 1
//     places of C words and each sample is written (K-1)(d-1) + 1 places on
//     from the one before, going round; d such steps come to one place more
//     than a whole number of turns, so the sample from d ago is always in the
//     place just before. After a write the pointer is moved on to where the
//     next sample will go, and that is also where this sample's oldest tap
//     starts: K places back, going round.
//   - the dot loops read the ring through a circular I1 with broadcast loads
//     and step back to the oldest tap for the next pair of channels in the
//     instruction that adds the last product. The sum starts from the bias
//     plus the mix-in weight times the input sample, both read from the layer
//     table. Each row of convolution weights ends with a spare pair because
//     the loop fetches one pair ahead.
//   - the residual 1x1 starts its sum from x, and each result is written,
//     during the next pair's last multiply, both to x and into the next
//     layer's ring, so no layer copies x into its ring. Its multiplies are a
//     loop and not straight-line code, although that is four instructions a
//     layer more: every instruction that reads data through PM needs a place
//     in the 32-entry instruction cache, and with more such instructions than
//     places each one costs a cycle each time (measured on the unit).
//   - activations are kept per layer and summed for the head once per sample
// The pairing of the convolution and of the 1x1 is written out for 8 channels.
//
// Model block at MODEL, from place() in tools/sharc/nam_pack.py. The header,
// the layer table and the head ring are there, next to the scratch area. The
// dot loop reads a layer's ring through DM and its weights through PM in one
// instruction, so place() puts each layer's ring and weights in different
// memory blocks, and neither in the block of the scratch area.
//
//   MODEL+0 C          +1 layers        +2 -> layer table   +3 -> rechannel[C]
//        +4 -> head weights w[tap][ch]  +5 head scale       +6 head ring base
//        +7 head ring length (16*C)     +8 head ring write pointer, a spare word
//        +10 head bias
//   layer table, in the order it is read:
//        a ring: base, length, 2 + (K-1)(d-1)*C, write pointer, a spare word
//        then for every layer: K*C, -(K*C+1), -> weights, for each pair of
//        channels {mixin, mixin, bias, bias}, and the next ring
//        (the last layer's 1x1 output goes to a ring of C words nothing reads)
//   The spare words are there because the pointers are stored while SIMD is
//   on, and a store of a register that has no partner in the other processing
//   element then overwrites the following word too.
//   layer weights: C/2 rows of pairs {w[tap][ch].., a spare pair},
//                  then C/2 rows of C+1 pairs {w[ch].., bias}
//
// _nam_reset: clears every ring and rewinds its pointer; call it once after
// the model is loaded (the rings are not part of what is loaded).
// _nam_process: _NAM_IN -> input pointer, _NAM_OUT -> output pointer, _NAM_N samples.
// Needs MODE1 with RND32 and circular buffering on; returns with SIMD and
// broadcast off and L0, L1, L13 zero. In the SIMD part data registers are
// moved only through index registers, where the pairing rule is simple.
// Neither routine uses stack memory. An I, M, L or B register of DAG1 is never
// loaded through DAG1 with post-modify or stored through it: that does not
// work on the processor (sasm refuses it).

#define MODEL       0x000C0100
#define H_C         0
#define H_LAYERS    1
#define H_TABLE     2
#define H_RECH      3
#define H_HEAD      4
#define H_SCALE     5
#define H_HBASE     6
#define H_HLEN      7
#define H_HWP       8
#define H_HBIAS     10
#define MAXCH       8
#define MAXTAPS     15
#define MAXLAYERS   23
#define PEYEN       0x00200000
#define BDCST1      0x00800000
#define MODE1_SIMD_BROADCAST 0x00A00000


#include "nam_profile_mode.h"
#if CP100FX_NAM_PROFILE
// C writes this selector. A stale baseline-only object must fail to link.
.SECTION/DM seg_dmda;
.VAR _nam_profile_variant = 0;
.GLOBAL _nam_profile_variant;
#endif

.SECTION/DM namscr;
.VAR _NAM_IN;
.VAR _NAM_OUT;
.VAR _NAM_N[2];                        // sample count + retained padding; X must be even
.VAR X[MAXCH];                          // the signal between layers
.VAR AL[MAXLAYERS*MAXCH + 2];           // activations and the 1.0 residual term
.GLOBAL _NAM_IN, _NAM_OUT, _NAM_N;

.SECTION/PM/NW namcode;
.GLOBAL _nam_process, _nam_reset;
#if CP100FX_NAM_PROFILE
_nam_process:
        R0 = DM(_nam_profile_variant);
        R0 = R0 + R0;
        IF NE JUMP _nam_process_x2;
#define _nam_process _nam_process_base
#include "nam_process.inc"
#undef _nam_process
#undef NAM_DOT_X2
#define NAM_DOT_X2 1
#define _nam_process _nam_process_x2
#define rech rech_x2
#define push_sample push_sample_x2
#define dot0 dot0_x2
#define dot1 dot1_x2
#define dot2 dot2_x2
#define dot3 dot3_x2
#define res0 res0_x2
#define res2 res2_x2
#define res1 res1_x2
#define res3 res3_x2
#define layer layer_x2
#define hacc hacc_x2
#define hsum hsum_x2
#define hdot hdot_x2
#define sample sample_x2
#include "nam_process.inc"
#undef _nam_process
#undef rech
#undef push_sample
#undef dot0
#undef dot1
#undef dot2
#undef dot3
#undef res0
#undef res2
#undef res1
#undef res3
#undef layer
#undef hacc
#undef hsum
#undef hdot
#undef sample
#else
#include "nam_process.inc"
#endif

_nam_reset:
        L0 = 0; L4 = 0; L9 = 0;
        M1 = 1; M2 = 5; M3 = 16; M9 = 1;
        R0 = 0;
        I0 = DM(MODEL + H_HBASE);
        DM(MODEL + H_HWP) = I0;
        R1 = DM(MODEL + H_HLEN);
        LCNTR = R1, DO zhead UNTIL LCE;
zhead:    DM(I0, M1) = R0;
        I4 = DM(MODEL + H_TABLE);
        R2 = DM(MODEL + H_LAYERS);
        R2 = R2 + 1;                        // and the ring after the last layer
        LCNTR = R2, DO zrings UNTIL LCE;
          I9 = DM(I4, M1);                  // through DAG2: I0 could not be loaded this way
          R1 = DM(I4, M1);
          MODIFY(I4, M1);
          DM(I4, M2) = I9;                  // pointer = base; on to the next ring's entry
          MODIFY(I4, M3);
          LCNTR = R1, DO zring UNTIL LCE;
zring:      PM(I9, M9) = R0;
zrings:   NOP;
        RTS;

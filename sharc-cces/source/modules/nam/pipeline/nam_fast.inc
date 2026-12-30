// SPDX-License-Identifier: GPL-3.0-only
// CP100FX A2-Full. Adapted from the same HX kernel as nam_process.inc.
// Folded by default. Scheduled is compiled only in comparative profiles.
// Requires prepared SRAM layout after validation, before reset.
// The original N2P1 staging image remains available for a fresh load.
//
// F2 input, F5 slope, F9/F10/F11/F6 running head sums (both PEs).
// I4 walks the original descriptors. M5 skips over the next mixin in DM.
// In layers 1..22 the first three dots fetch the next mixin via their guards.
// The 22 repeated layers start with the preceding layer's residual, so the
// last activation goes straight to the head. No terminal 1x1 or dummy write.
_nam_process_fast:
        L0 = 0; L1 = 0; L2 = 0; L3 = 0; L4 = 0; L5 = 0; L6 = 0; L7 = 0;
        L8 = 0; L13 = 0;
        M0 = 0; M1 = 1; M3 = 2; M5 = 4;
        M9 = 1; M11 = 2;
        F5 = 0.01; S5 = 0.01;
        R3 = 0; S3 = 0;
        I6 = DM(_NAM_IN);
        I7 = DM(_NAM_OUT);
        R0 = DM(_NAM_N);
        LCNTR = R0, DO fast_sample UNTIL LCE;
          F2 = DM(I6, M1);
          S2 = R2;
          I8 = DM(MODEL + H_RECH);
          I5 = X;
          B1 = DM(MODEL + 11);
          L1 = DM(MODEL + 12);
          I1 = DM(MODEL + 14);
          // Keep the original eight rechannel products for the residual.
          // The last speculative PM read is inside the head coefficients.
          F4 = PM(I8, M9);
          LCNTR = 8, DO fast_rech UNTIL LCE;
            F8 = F2 * F4, F4 = PM(I8, M9);
fast_rech:  DM(I5, M1) = F8;
#if CP100FX_NAM_PROFILE
          R0 = DM(_nam_profile_variant_v2);
          R0 = R0 - 1;
          I5 = X;
          I8 = DM(MODEL + 18);
          IF NE JUMP fast_scalar;
          LCNTR = 8, DO fast_push UNTIL LCE;
            F0 = DM(I5, M1);
fast_push:  DM(I1, M1) = F0;
          JUMP fast_ready;
fast_scalar:
          DM(I1, M1) = F2;
fast_ready:
#else
          I5 = X;
          I8 = DM(MODEL + 18);
          DM(I1, M1) = F2;
#endif
          DM(MODEL + 14) = I1;
          I4 = MODEL + 19;
          I2 = AL;
          R13 = DM(MODEL + 16);
          M2 = DM(MODEL + 17);
          BIT SET MODE1 MODE1_SIMD_BROADCAST;
          NOP;
          // Layer zero only: four pairs, either 48 terms or six folded taps.
          LCNTR = 4, DO fast_first_pair UNTIL LCE;
            F4 = DM(I4, M3);
            F12 = F2 * F4, F8 = DM(I4, M3), F4 = PM(I8, M11);
            F0 = DM(I1, M1);
            LCNTR = R13, DO fast_first_dot UNTIL LCE;
fast_first_dot: F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
            F8 = F8 + F12, F0 = DM(I1, M2);
            F12 = F8 * F5;
            F14 = MAX(F8, F12);
fast_first_pair: DM(I2, M3) = F14;
          I2 = AL;
          // Keep the first use of I2 two instructions after its reload.
          L13 = 0;
          L1 = 0;
          F9 = DM(I2, M3);
          F10 = DM(I2, M3);
          F11 = DM(I2, M3);
          F6 = DM(I2, M3);

          LCNTR = 22, DO fast_layer UNTIL LCE;
            B1 = AL;
            L1 = 8;
            I0 = X;
            I5 = X;
            B13 = DM(I4, M1);
            L13 = DM(I4, M1);
            M12 = DM(I4, M1);
            I13 = DM(I4, M0);
            F8 = DM(I5, M3);
            // One shared straight-line 1x1 row, reused by all four pairs.
            // Add the bias directly instead of multiplying it by 1.0.
            LCNTR = 4, DO fast_res UNTIL LCE;
              F0 = DM(I1, M1), F4 = PM(I8, M11);
              F12 = F0 * F4, F0 = DM(I1, M1), F4 = PM(I8, M11);
              F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
              F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
              F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
              F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
              F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
              F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
              F12 = F0 * F4, F8 = F8 + F12, F14 = PM(I8, M11);
              F8 = F8 + F12;
              F14 = F8 + F14, F8 = DM(I5, M3); // last lookahead reads AL[0:2]
fast_res:     DM(I0, M3) = F14, PM(I13, M11) = F14;
            MODIFY(I13, M12);               // prepared step accounts for all four +2 stores
            DM(I4, M3) = I13;
            R13 = DM(I4, M1);
            M2 = DM(M0, I4);
            MODIFY(I4, M1);
            I8 = DM(I4, M1);
            B1 = B13;
            L1 = L13;
            I1 = I13;
            I2 = AL;

            // Six NW words between dot sites. Recheck profile_cost.py
            // after moving any instruction between fast_res and fast_dot3.
            // MAX uses the old F8/F12 as mixin and bias start the next pair.
            F4 = DM(I4, M3);
            F12 = F2 * F4, F8 = DM(I4, M5), F4 = PM(I8, M11);
            F0 = DM(I1, M1);
            LCNTR = R13, DO fast_dot0 UNTIL LCE;
fast_dot0:  F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
            F8 = F8 + F12, F0 = DM(I1, M2);
            F12 = F8 * F5;
            F12 = F2 * F4, F14 = MAX(F8, F12), F8 = DM(I4, M5), F4 = PM(I8, M11);
            F9 = F9 + F14, F0 = DM(I1, M1);
            LCNTR = R13, DO fast_dot1 UNTIL LCE;
fast_dot1:  F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
            F8 = F8 + F12, F0 = DM(I1, M2);
            F12 = F8 * F5, DM(I2, M3) = F14;
            F12 = F2 * F4, F14 = MAX(F8, F12), F8 = DM(I4, M5), F4 = PM(I8, M11);
            F10 = F10 + F14, F0 = DM(I1, M1);
            LCNTR = R13, DO fast_dot2 UNTIL LCE;
fast_dot2:  F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
            F8 = F8 + F12, F0 = DM(I1, M2);
            F12 = F8 * F5, DM(I2, M3) = F14;
            F12 = F2 * F4, F14 = MAX(F8, F12), F8 = DM(I4, M3), F4 = PM(I8, M11);
            F11 = F11 + F14, F0 = DM(I1, M1);
            LCNTR = R13, DO fast_dot3 UNTIL LCE;
fast_dot3:  F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
            F8 = F8 + F12, F0 = DM(I1, M2);
            F12 = F8 * F5, DM(I2, M3) = F14;
            F14 = MAX(F8, F12);
fast_layer: F6 = F6 + F14, DM(I2, M3) = F14;

          BIT CLR MODE1 0x00800000;
          NOP;
          B0 = DM(MODEL + H_HBASE);
          L0 = DM(MODEL + H_HLEN);
          I0 = DM(MODEL + H_HWP);
          I8 = DM(MODEL + H_HEAD);
          L1 = 0;
          DM(I0, M3) = F9;
          DM(I0, M3) = F10;
          DM(I0, M3) = F11;
          DM(I0, M3) = F6;
          DM(MODEL + H_HWP) = I0;
          R8 = R3 + R3, R12 = R3 - R3, F0 = DM(I0, M3), F4 = PM(I8, M11);
          LCNTR = 64, DO fast_head UNTIL LCE;
fast_head:  F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I0, M3), F4 = PM(I8, M11);
          F8 = F8 + F12;
          L0 = 0;
          L13 = 0;
          BIT CLR MODE1 0x00200000;
          NOP;
          R0 = S8;
          F8 = F8 + F0;
          F0 = DM(MODEL + H_HBIAS);
          F8 = F8 + F0;
          F4 = DM(MODEL + H_SCALE);
          F8 = F8 * F4;
fast_sample: DM(I7, M1) = F8;
        RTS;

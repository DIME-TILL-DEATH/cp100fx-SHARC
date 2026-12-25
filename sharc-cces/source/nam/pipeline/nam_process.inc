// SPDX-License-Identifier: GPL-3.0-only
// HX adaptation, see nam_a2_full_pipeline.asm. Intentionally included twice in profiling builds.
_nam_process:
        L0 = 0; L1 = 0; L2 = 0; L3 = 0; L4 = 0; L5 = 0; L6 = 0; L7 = 0;
        L8 = 0; L13 = 0;
        M0 = 0; M1 = 1; M3 = 2; M9 = 1; M10 = -2; M11 = 2;
        F5 = 0.01; S5 = 0.01;               // leaky ReLU slope, both elements
        R3 = 0; S3 = 0;                     // zero, both elements
        F7 = 1.0;
        R0 = DM(MODEL + H_C);
        M5 = R0;                            // C
        R11 = LSHIFT R0 BY -1;              // C/2
        R0 = R0 + 1;
        M6 = R0;                            // C+1
        R10 = DM(MODEL + H_HLEN);
        R10 = LSHIFT R10 BY -1;             // 16*C/2
        R1 = DM(MODEL + H_LAYERS);
        I6 = DM(_NAM_IN);
        I7 = DM(_NAM_OUT);
        R0 = DM(_NAM_N);
        LCNTR = R0, DO sample UNTIL LCE;
          F15 = DM(I6, M1);
          S15 = R15;                        // the input sample, in both elements
          I8 = DM(MODEL + H_RECH);
          I5 = X;
          LCNTR = M5, DO rech UNTIL LCE;    // x = rechannel * in
            F4 = PM(I8, M9);
            F8 = F4 * F15;
rech:       DM(I5, M1) = F8;
          I4 = DM(MODEL + H_TABLE);
          I2 = AL;
          BIT SET MODE1 MODE1_SIMD_BROADCAST;
          NOP;                              // the mode change takes a cycle
          B13 = DM(I4, M1);                 // first layer: x into its ring
          L13 = DM(I4, M1);
          M12 = DM(I4, M1);
          I13 = DM(I4, M0);
          I5 = X;
          F0 = DM(I5, M3);
          LCNTR = R11, DO push_sample UNTIL LCE;
            PM(I13, M11) = F0;
push_sample: F0 = DM(I5, M3);
          MODIFY(I13, M10);                 // back over the last pair, then on to where
          MODIFY(I13, M12);                 // the next sample goes = this one's oldest tap
          DM(I4, M3) = I13;                 // and over the spare word
          LCNTR = R1, DO layer UNTIL LCE;
            R13 = DM(I4, M1);               // K*C
            M2 = DM(M0, I4);                // -(K*C+1): a DAG1 register, loaded without post-modify
            MODIFY(I4, M1);
            I8 = DM(I4, M1);
#if NAM_DOT_X2
            // N2P1 loader enforces K*8. Keep M2 and the guard fetch unchanged.
            R13 = LSHIFT R13 BY -1;
#endif
            B1 = B13;                       // this layer's ring, as its writer left it
            L1 = L13;
            I1 = I13;
            I0 = I2;                        // where this layer's activations go

            // a = lrelu(bias + mixin * in + w . taps), channels 0,1. The mix-in
            // weights and biases come from the table, a pair of each for a pair
            // of channels. Baseline uses two PM read sites per pair, x2 uses three.
            F4 = DM(I4, M3);
            F12 = F15 * F4, F8 = DM(I4, M3), F4 = PM(I8, M11);  // mixin * in; bias; first weights
            F0 = DM(I1, M1);
            LCNTR = R13, DO dot0 UNTIL LCE;
#if NAM_DOT_X2
              F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
#endif
dot0:         F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
            F8 = F8 + F12, F0 = DM(I1, M2);     // and back to the oldest tap
            F12 = F8 * F5;
            F9 = MAX(F8, F12), F4 = DM(I4, M3);
            // channels 2,3; the previous pair is stored on the way
            F12 = F15 * F4, F8 = DM(I4, M3), F4 = PM(I8, M11);  // mixin * in; bias; first weights
            F0 = DM(I1, M1);
            LCNTR = R13, DO dot1 UNTIL LCE;
#if NAM_DOT_X2
              F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
#endif
dot1:         F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
            F8 = F8 + F12, F0 = DM(I1, M2);     // and back to the oldest tap
            F12 = F8 * F5, DM(I2, M3) = F9;
            F9 = MAX(F8, F12), F4 = DM(I4, M3);
            // channels 4,5
            F12 = F15 * F4, F8 = DM(I4, M3), F4 = PM(I8, M11);  // mixin * in; bias; first weights
            F0 = DM(I1, M1);
            LCNTR = R13, DO dot2 UNTIL LCE;
#if NAM_DOT_X2
              F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
#endif
dot2:         F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
            F8 = F8 + F12, F0 = DM(I1, M2);     // and back to the oldest tap
            F12 = F8 * F5, DM(I2, M3) = F9;
            F9 = MAX(F8, F12), F4 = DM(I4, M3);
            // channels 6,7
            F12 = F15 * F4, F8 = DM(I4, M3), F4 = PM(I8, M11);  // mixin * in; bias; first weights
            F0 = DM(I1, M1);
            LCNTR = R13, DO dot3 UNTIL LCE;
#if NAM_DOT_X2
              F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
#endif
dot3:         F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
            F8 = F8 + F12, F0 = DM(I1, M2);     // and back to the oldest tap
            F12 = F8 * F5, DM(I2, M3) = F9;
            F9 = MAX(F8, F12);
            DM(I2, M3) = F9;
            DM(I2, M0) = F7;                // 1.0 after the activations: the 1x1 bias term

            // x += w . {a, 1}; results go to x and into the next layer's ring
            B1 = I0;
            L1 = M6;
            I0 = X;
            I5 = X;
            B13 = DM(I4, M1);
            L13 = DM(I4, M1);
            M12 = DM(I4, M1);
            I13 = DM(I4, M0);
            // channels 0,1 in F8
            F8 = DM(I5, M3);
            R12 = R3 - R3, F0 = DM(I1, M1), F4 = PM(I8, M11);
            LCNTR = M5, DO res0 UNTIL LCE;
res0:         F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
            F12 = F0 * F4, F8 = F8 + F12;
            // channels 2,3 in F9
            F8 = F8 + F12, F9 = DM(I5, M3);
            R14 = R3 - R3, F0 = DM(I1, M1), F4 = PM(I8, M11);
            LCNTR = M5, DO res2 UNTIL LCE;
res2:         F14 = F0 * F4, F9 = F9 + F14, F0 = DM(I1, M1), F4 = PM(I8, M11);
            F14 = F0 * F4, F9 = F9 + F14, DM(I0, M3) = F8, PM(I13, M11) = F8;
            // channels 4,5 in F8
            F9 = F9 + F14, F8 = DM(I5, M3);
            R12 = R3 - R3, F0 = DM(I1, M1), F4 = PM(I8, M11);
            LCNTR = M5, DO res1 UNTIL LCE;
res1:         F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I1, M1), F4 = PM(I8, M11);
            F12 = F0 * F4, F8 = F8 + F12, DM(I0, M3) = F9, PM(I13, M11) = F9;
            // channels 6,7 in F9
            F8 = F8 + F12, F9 = DM(I5, M3);
            R14 = R3 - R3, F0 = DM(I1, M1), F4 = PM(I8, M11);
            LCNTR = M5, DO res3 UNTIL LCE;
res3:         F14 = F0 * F4, F9 = F9 + F14, F0 = DM(I1, M1), F4 = PM(I8, M11);
            F14 = F0 * F4, F9 = F9 + F14, DM(I0, M3) = F8, PM(I13, M11) = F8;
            F9 = F9 + F14;
            DM(I0, M3) = F9, PM(I13, M12) = F9; // and on to where the next sample goes
layer:      DM(I4, M3) = I13;               // the next ring's pointer, now at its oldest tap

          BIT CLR MODE1 0x00800000;
          NOP;
          B0 = DM(MODEL + H_HBASE);
          L0 = DM(MODEL + H_HLEN);
          I0 = DM(MODEL + H_HWP);
          I4 = AL;
          LCNTR = R11, DO hsum UNTIL LCE;   // head input: activations summed over the layers
            I2 = I4;
            MODIFY(I4, M3);
            R8 = R3 + R3, F0 = DM(I2, M5);
            LCNTR = R1, DO hacc UNTIL LCE;
hacc:         F8 = F8 + F0, F0 = DM(I2, M5);
hsum:       DM(I0, M3) = F8;
          DM(MODEL + H_HWP) = I0;
          I8 = DM(MODEL + H_HEAD);          // head: PEx takes even terms, PEy odd
          NOP;                              // keeps the next two out of a full set of the
                                            // instruction cache (tools/sharc/pmcache.py)
          R8 = R3 + R3, R12 = R3 - R3, F0 = DM(I0, M3), F4 = PM(I8, M11);
          LCNTR = R10, DO hdot UNTIL LCE;
hdot:       F12 = F0 * F4, F8 = F8 + F12, F0 = DM(I0, M3), F4 = PM(I8, M11);
          F8 = F8 + F12;
          L0 = 0;
          L1 = 0;
          L13 = 0;
          BIT CLR MODE1 0x00200000;
          NOP;
          R0 = S8;                          // add the two elements' halves
          F8 = F8 + F0;
          F0 = DM(MODEL + H_HBIAS);
          F8 = F8 + F0;
          F4 = DM(MODEL + H_SCALE);
          F8 = F8 * F4;
sample:   DM(I7, M1) = F8;
        RTS;

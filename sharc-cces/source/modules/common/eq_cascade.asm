/* ADSP-21489 whole-block EQ / Master EQ experiment.
 * One C ABI entry, no static scratch, no C calls in SIMD mode.
 * Section-major register-resident coefficients/history; independent L/R
 * in PEx/PEy. Scalar mono uses the same schedule with PEy disabled.
 * Keep FP grouping of fx_filter_hot.h, no transposed topology or FMA.
 * Target TestBench only until assembler, parity and timing qualification. */
#include <asm_sprt.h>
#include <def21489.h>
.SECTION/PM seg_pmco;
.GLOBAL _cp100fx_eq_cascade_run;
_cp100fx_eq_cascade_run:
    leaf_entry;
    R0 = I4;
    I4 = R4;
    NOP;
    NOP;
    DM(5,I4) = R0;
    DM(6,I4) = R3;
    DM(7,I4) = R5;
    DM(8,I4) = R6;
    DM(9,I4) = R7;
    DM(10,I4) = R9;
    DM(11,I4) = R10;
    DM(12,I4) = R11;
    DM(13,I4) = R13;
    DM(14,I4) = R14;
    DM(15,I4) = R15;
    R0 = I0;
    DM(16,I4) = R0;
    R0 = I1;
    DM(17,I4) = R0;
    R0 = I2;
    DM(18,I4) = R0;
    R0 = I3;
    DM(19,I4) = R0;
    R0 = I8;
    DM(20,I4) = R0;
    R0 = I9;
    DM(21,I4) = R0;
    R0 = M0;
    DM(22,I4) = R0;
    R0 = M2;
    DM(23,I4) = R0;
    R0 = M3;
    DM(24,I4) = R0;
    R0 = L0;
    DM(25,I4) = R0;
    R0 = L1;
    DM(26,I4) = R0;
    R0 = L2;
    DM(27,I4) = R0;
    R0 = L3;
    DM(28,I4) = R0;
    R0 = MODE1;
    DM(29,I4) = R0;
    BIT CLR MODE1 PEYEN | BDCST1 | IRPTEN;
    BIT SET MODE1 RND32;
    NOP;
    NOP;
    L0 = 0;
    L1 = 0;
    L2 = 0;
    L3 = 0;
    R0 = DM(0,I4);
    I8 = R0;
    R0 = DM(1,I4);
    I2 = R0;
    R0 = DM(2,I4);
    M0 = R0;
    R0 = DM(4,I4);
    I9 = R0;
    M3 = 2;
    M2 = 1;
    R0 = DM(3,I4);
    R0 = PASS R0;
    IF EQ JUMP eq_ready;
    M2 = 2;
    BIT SET MODE1 PEYEN;
    NOP;
    NOP;
eq_ready:
    R2 = I9;
    S2 = R2;
    R2 = PASS R2;
    IF EQ JUMP eq_master;
    CALL eq_first;
    CALL eq_df2;
    CALL eq_df2;
    CALL eq_df2;
    CALL eq_df2;
    CALL eq_df2;
    CALL eq_first;
    JUMP eq_finish;
eq_master:
    CALL eq_df2;
    CALL eq_df2;
    CALL eq_df2;
eq_finish:
    BIT CLR MODE1 PEYEN | BDCST1;
    NOP;
    NOP;
    R3 = DM(6,I4);
    R5 = DM(7,I4);
    R6 = DM(8,I4);
    R7 = DM(9,I4);
    R9 = DM(10,I4);
    R10 = DM(11,I4);
    R11 = DM(12,I4);
    R13 = DM(13,I4);
    R14 = DM(14,I4);
    R15 = DM(15,I4);
    R0 = DM(16,I4);
    I0 = R0;
    R0 = DM(17,I4);
    I1 = R0;
    R0 = DM(18,I4);
    I2 = R0;
    R0 = DM(19,I4);
    I3 = R0;
    R0 = DM(20,I4);
    I8 = R0;
    R0 = DM(21,I4);
    I9 = R0;
    R0 = DM(22,I4);
    M0 = R0;
    R0 = DM(23,I4);
    M2 = R0;
    R0 = DM(24,I4);
    M3 = R0;
    R0 = DM(25,I4);
    L0 = R0;
    R0 = DM(26,I4);
    L1 = R0;
    R0 = DM(27,I4);
    L2 = R0;
    R0 = DM(28,I4);
    L3 = R0;
    R0 = DM(29,I4);
    MODE1 = R0;
    NOP;
    NOP;
    R0 = DM(5,I4);
    I4 = R0;
    NOP;
    NOP;
    leaf_exit;

/* Internal hardware CALL/RTS. I8=data base, I2=next descriptor,
 * M0=frame count, M2=sample stride, M3=descriptor pair stride.
 * F0/F1=w2/w1, F4/F5=a2/a1, F6/F7=b2/b1, F3=b0.
 * No PM operand data: no instruction-cache pressure from coefficient reads. */
eq_df2:
    R2 = I2;
    I3 = R2;
    R2 = I8;
    I0 = R2;
    I1 = R2;
    F0 = DM(I2,M3);
    F1 = DM(I2,M3);
    F4 = DM(I2,M3);
    F5 = DM(I2,M3);
    F6 = DM(I2,M3);
    F7 = DM(I2,M3);
    F3 = DM(I2,M3);
    R2 = M0;
    LCNTR = R2, DO eq_df2_last UNTIL LCE;
        F8 = F0 * F4, F12 = DM(I0,M2);
        F9 = F1 * F5, F12 = F8 + F12;
        F10 = F0 * F6, F2 = F9 + F12;
        F13 = F1 * F7;
        F14 = F2 * F3, R0 = R1;
        F8 = F10 + F13, R1 = R2;
        F15 = F8 + F14;
eq_df2_last:
        DM(I1,M2) = F15;
    DM(I3,M3) = F0;
    DM(I3,M3) = F1;
    RTS;

/* First-order HP/LP. F0/F1=x1/y1, F3=b0,F7=b1,F5=a1. */
eq_first:
    R2 = I2;
    I3 = R2;
    R2 = I8;
    I0 = R2;
    I1 = R2;
    F0 = DM(I2,M3);
    F1 = DM(I2,M3);
    F4 = DM(I2,M3);
    F5 = DM(I2,M3);
    F6 = DM(I2,M3);
    F7 = DM(I2,M3);
    F3 = DM(I2,M3);
    R2 = M0;
    LCNTR = R2, DO eq_first_last UNTIL LCE;
        F2 = DM(I0,M2);
        F8 = F2 * F3;
        F12 = F0 * F7;
        F9 = F1 * F5, F8 = F8 + F12;
        F1 = F8 + F9, R0 = R2;
eq_first_last:
        DM(I1,M2) = F1;
    DM(I3,M3) = F0;
    DM(I3,M3) = F1;
    RTS;
_cp100fx_eq_cascade_run.end:

#include "fira.h"
#include <Cdef21489.h>
#include <def21489.h>

/* ADSP-214xx HRM FIR TCB, chapter 6, FIRCTL1/2, FIRDMASTAT.
 * One channel, no CAI, floating-point, single-rate. 4096 taps are processed
 * by the native multi-iteration engine (no core partial-sum loop). */
#define FIRA_RUN 0x101u
#define FIRA_DMA_BUSY 0x1fu
#define FIRA_DMA_DONE 0x40u
#define FIRA_CP_MASK 0x7ffffu
#pragma section("cp_ir", ZERO_INIT)
#pragma align _LONG
static volatile unsigned int tcb[13];
static unsigned int running, done;
volatile unsigned int fira_last_status;

#ifndef FIRA_CLOCK_SETTLE
#define FIRA_CLOCK_SETTLE() asm("nop; nop; nop; nop;")
#endif
void fira_init(void)
{
    *pPMCTL1 &= ~(3u << 17); /* ACCSEL=00 (FIR), as legacy PN_FX */
    FIRA_CLOCK_SETTLE();
    fira_abort();
}
void fira_abort(void)
{
    *pFIRCTL1 = 0u;
    fira_last_status = *pFIRDMASTAT; /* read clears completion latch */
    running = done = 0u;
}
int fira_submit(const float *coeff, unsigned int taps, float *history,
                unsigned int length, unsigned int oldest,
                volatile float *output, unsigned int frames)
{
    unsigned int last;
    if (running || !coeff || !history || !output || !taps || taps > 4096u ||
        !frames || frames > 1024u || length < taps + frames - 1u || oldest >= length)
        return 0;
    fira_last_status = *pFIRDMASTAT;
    if (fira_last_status & FIRA_DMA_BUSY) return 0;
    *pFIRCTL1 = 0u;
    last = (unsigned int)&tcb[12];
    tcb[0] = last; /* self chain; one channel, auto iteration disabled */
    tcb[1] = taps;
    tcb[2] = (unsigned int)-1;
    tcb[3] = (unsigned int)(coeff + taps - 1u);
    tcb[4] = (unsigned int)output;
    tcb[5] = frames;
    tcb[6] = 1u;
    tcb[7] = (unsigned int)output;
    tcb[8] = (unsigned int)history;
    tcb[9] = length;
    tcb[10] = 1u;
    tcb[11] = (unsigned int)(history + oldest);
    tcb[12] = (taps - 1u) | ((frames - 1u) << 14);
    *pCPFIR = last & FIRA_CP_MASK;
    done = 0u;
    running = 1u;
    *pFIRCTL1 = FIRA_RUN;
    return 1;
}
int fira_poll(void)
{
    if (!running) return -1;
    fira_last_status = *pFIRDMASTAT;
    done |= fira_last_status & FIRA_DMA_DONE;
    if (!done || (fira_last_status & FIRA_DMA_BUSY)) return 0;
    *pFIRCTL1 = 0u;
    running = done = 0u;
    return 1;
}

#ifndef BOARD_FIRA_H
#define BOARD_FIRA_H
/* Single accelerator, single outstanding window. All DMA buffers must be
 * internal normal-word SRAM and immutable until completion. Coefficients
 * in causal order h[0]..h[taps-1], circular history oldest index supplied.
 * No interrupt, spin wait or software FIR fallback. */
void fira_init(void);
int fira_submit(const float *coeff, unsigned int taps, float *history,
                unsigned int length, unsigned int oldest,
                volatile float *output, unsigned int frames);
int fira_poll(void); /* 0 pending, 1 completed, -1 no job */
void fira_abort(void);
extern volatile unsigned int fira_last_status;
#endif

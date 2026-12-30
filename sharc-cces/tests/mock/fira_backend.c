/* Causal convolution oracle and one-window delayed completion contract.
 * Models no accelerator registers, contention, timing or numerical rounding. */
#include <assert.h>
#include "../../source/board/fira.h"
static int busy;
int test_fira_stall;
unsigned int test_fira_submits;
volatile unsigned int fira_last_status;
void fira_init(void) { busy = test_fira_stall = 0; test_fira_submits = 0; }
void fira_abort(void) { busy = 0; }
int fira_submit(const float *c, unsigned int taps, float *h, unsigned int len,
                unsigned int oldest, volatile float *out, unsigned int frames)
{
    assert(!busy && len == taps + frames - 1u);
    for (unsigned int i = 0; i < frames; ++i) {
        float sum = 0;
        unsigned int j = (oldest + taps - 1u + i) % len;
        for (unsigned int k = 0; k < taps; ++k) {
            sum += c[k] * h[j];
            j = j ? j - 1u : len - 1u;
        }
        out[i] = sum;
    }
    busy = 1;
    ++test_fira_submits;
    return 1;
}
int fira_poll(void)
{
    if (!busy) return -1;
    if (test_fira_stall) return 0;
    busy = 0;
    return 1;
}

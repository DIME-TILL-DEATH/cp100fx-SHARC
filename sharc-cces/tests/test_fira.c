#include <assert.h>
#include <stdio.h>
#define FIRA_CLOCK_SETTLE() ((void)0)
#include "../source/board/fira.c"
static float coeff[4096], history[4127], out[32];
int main(void)
{
    pmctl1 = ~0u;
    fira_init();
    assert(pmctl1 == (~0u & ~(3u << 17)) && firctl1 == 0u);
    firdmastat = 1;
    assert(!fira_submit(coeff,4096,history,4127,17,out,32));
    firdmastat = 0;
    assert(fira_submit(coeff,4096,history,4127,17,out,32));
    assert(firctl1 == 0x101 && cpfir == ((unsigned int)&tcb[12] & 0x7ffff));
    assert(tcb[0] == (unsigned int)&tcb[12] && tcb[1] == 4096);
    assert(tcb[2] == (unsigned int)-1 && tcb[3] == (unsigned int)(coeff+4095));
    assert(tcb[4] == (unsigned int)out && tcb[7] == (unsigned int)out);
    assert(tcb[5] == 32 && tcb[6] == 1 && tcb[8] == (unsigned int)history);
    assert(tcb[9] == 4127 && tcb[10] == 1 && tcb[11] == (unsigned int)(history+17));
    assert(tcb[12] == (4095u | (31u<<14)));
    assert(!fira_submit(coeff,4096,history,4127,17,out,32));
    firdmastat = 8; assert(!fira_poll());
    firdmastat = 0x50; assert(!fira_poll()); /* done latch + TCB writeback */
    firdmastat = 0; assert(fira_poll() == 1 && !firctl1);
    assert(fira_poll() == -1);
    fira_abort();
    puts("FIRA one-channel TCB and completion model PASS");
    return 0;
}

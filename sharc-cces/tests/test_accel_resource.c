#include "../source/dsp/accel_resource.h"
#include <assert.h>
#include <stdio.h>
extern int test_fira_stall;
extern unsigned test_fira_submits;
static float c[2]={1.f,0.f},h[3]={1.f,2.f,3.f},h2[3]={3.f,4.f,5.f};
static volatile float out[2],out2[2];
int main(void)
{
    cp100fx_accel_request_t a={1,CP100FX_ACCEL_FIR,2,2,10},b={2,CP100FX_ACCEL_FIR,2,2,10};
    cp100fx_accel_request_t iir={3,CP100FX_ACCEL_IIR,2,2,10};
    cp100fx_accel_job_t j={c,h,out,2,3,0,2},k={c,h2,out2,2,3,0,2};
    cp100fx_accel_init(0);
    cp100fx_accel_handle_t x=cp100fx_accel_request(&a),y=cp100fx_accel_request(&b);
    assert(x&&y&&cp100fx_accel_status(x)==CP100FX_ACCEL_GRANTED&&cp100fx_accel_status(y)==CP100FX_ACCEL_WAIT);
    assert(!cp100fx_accel_request(&iir)&&!cp100fx_accel_request(&a));
    assert(!cp100fx_accel_submit(y,&k)&&cp100fx_accel_submit(x,&j));
    assert(!cp100fx_accel_submit(x,&j));
    test_fira_stall=1;
    assert(cp100fx_accel_retire(x)==CP100FX_ACCEL_DRAINING);
    cp100fx_accel_service();
    assert(cp100fx_accel_status(y)==CP100FX_ACCEL_WAIT);
    test_fira_stall=0;cp100fx_accel_service();
    assert(cp100fx_accel_status(x)==CP100FX_ACCEL_INVALID&&cp100fx_accel_status(y)==CP100FX_ACCEL_GRANTED);
    assert(cp100fx_accel_submit(y,&k)&&cp100fx_accel_poll(y)==1&&out2[0]==4.f&&out2[1]==5.f);
    assert(cp100fx_accel_poll(y)<0&&cp100fx_accel_retire(y)==1);
    cp100fx_accel_init(20); /* host scheduler experiment, not production admission */
    x=cp100fx_accel_request(&a);y=cp100fx_accel_request(&b);
    assert(cp100fx_accel_status(x)==1&&cp100fx_accel_status(y)==1);
    assert(cp100fx_accel_submit(x,&j)&&cp100fx_accel_submit(y,&k)&&test_fira_submits==1);
    assert(cp100fx_accel_poll(x)==1&&test_fira_submits==2);
    assert(cp100fx_accel_poll(y)==1&&out[0]==2.f&&out[1]==3.f);
    assert(cp100fx_accel_submit(x,&j));
    cp100fx_accel_fault(x);
    assert(cp100fx_accel_status(x)==CP100FX_ACCEL_FAULT&&cp100fx_accel_status(y)==CP100FX_ACCEL_FAULT);
    assert(cp100fx_accel_retire(x)==CP100FX_ACCEL_FAULT&&!cp100fx_accel_request(&a));
    puts("Accelerator exclusive/queued shared FIR, drain, stale handle and fault quarantine PASS");
    return 0;
}

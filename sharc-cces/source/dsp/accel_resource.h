#ifndef CP100FX_ACCEL_RESOURCE_H
#define CP100FX_ACCEL_RESOURCE_H
/* ADSP-21489: FIR/IIR/FFT share ONE selected accelerator domain.
 * One serialized realtime caller (audio execution domain); init only with
 * audio stopped. No allocator, wait, register access or ISR preemption here.
 * Modules publish desired enable in foreground; actual claims/jobs are
 * serialized in the audio domain. Future graph preflight is separate.
 * Handles are generation tickets; zero is invalid. All buffers stay valid
 * and immutable while QUEUED/RUNNING. A fault quarantines the domain until boot. */
enum { CP100FX_ACCEL_FIR=1u, CP100FX_ACCEL_IIR, CP100FX_ACCEL_FFT };
enum { CP100FX_ACCEL_INVALID=-1, CP100FX_ACCEL_FAULT=-2,
       CP100FX_ACCEL_WAIT=0, CP100FX_ACCEL_GRANTED=1, CP100FX_ACCEL_DRAINING=2 };
typedef unsigned int cp100fx_accel_handle_t;
typedef struct {
    unsigned owner, kind, taps, frames, max_pclk;
} cp100fx_accel_request_t;
typedef struct {
    const float *coeff;
    float *history;
    volatile float *output;
    unsigned taps, length, oldest, frames;
} cp100fx_accel_job_t;
/* share_pclk=0: exclusive reservation (production default).
 * Nonzero enables bounded same-kind sharing ONLY in a qualified scheduler.
 * The current polled driver has NOT been qualified for shared deadlines. */
void cp100fx_accel_init(unsigned share_pclk);
cp100fx_accel_handle_t cp100fx_accel_request(const cp100fx_accel_request_t *r);
int cp100fx_accel_status(cp100fx_accel_handle_t h);
int cp100fx_accel_submit(cp100fx_accel_handle_t h,const cp100fx_accel_job_t *j);
/* 1 consumed completed job, 0 queued/running, negative invalid/fault. */
int cp100fx_accel_poll(cp100fx_accel_handle_t h);
void cp100fx_accel_service(void);
/* Call only after tail processing ceases. Queued work canceled; in-flight
 * work drained (not aborted). Handle invalid after release. */
int cp100fx_accel_retire(cp100fx_accel_handle_t h);
void cp100fx_accel_fault(cp100fx_accel_handle_t h);
unsigned cp100fx_accel_last_status(void);
#endif

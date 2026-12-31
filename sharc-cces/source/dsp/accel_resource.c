#include "accel_resource.h"
#include "../board/fira.h"
#include <string.h>

#define CLIENTS 4u
enum { FREE, WAIT, GRANTED, DRAINING, FAULT };
enum { IDLE, QUEUED, RUNNING, DONE };
typedef struct {
    cp100fx_accel_handle_t ticket;
    cp100fx_accel_request_t req;
    cp100fx_accel_job_t job;
    unsigned state, work, order;
} client_t;
static client_t clients[CLIENTS];
static unsigned serial, job_order, shared_budget, failed;
static int running=-1;
static int lookup(cp100fx_accel_handle_t h)
{
    if(h)for(unsigned i=0;i<CLIENTS;++i)
        if(clients[i].state!=FREE&&clients[i].ticket==h)return (int)i;
    return -1;
}
static void clear(client_t *c){c->work=IDLE;c->state=FREE;}
static void fail(void)
{
    if(failed)return;
    failed=1u;
    fira_abort();
    running=-1;
    for(unsigned i=0;i<CLIENTS;++i)
        if(clients[i].state!=FREE)clients[i].state=FAULT;
}
void cp100fx_accel_init(unsigned share_pclk)
{
    /* exclusive stopped-audio boot only; not a runtime recovery path */
    memset(clients,0,sizeof clients);
    running=-1;job_order=0u;shared_budget=share_pclk;failed=0u;
    fira_init();
}
static void grant_waiters(void)
{
    unsigned kind=0u,total=0u,active=0u;
    for(unsigned i=0;i<CLIENTS;++i){
        client_t *c=&clients[i];
        if(c->state==GRANTED||c->state==DRAINING){
            kind=c->req.kind;++active;total+=c->req.max_pclk;
        }
    }
    for(unsigned pass=0;pass<CLIENTS;++pass){
        int next=-1;
        for(unsigned i=0;i<CLIENTS;++i)
            if(clients[i].state==WAIT&&(next<0||clients[i].ticket<clients[next].ticket))next=(int)i;
        if(next<0)return;
        client_t *c=&clients[next];
        if(active&&(!shared_budget||kind!=c->req.kind||
            total>shared_budget||c->req.max_pclk>shared_budget-total))return;
        if(shared_budget&&c->req.max_pclk>shared_budget)return;
        c->state=GRANTED;kind=c->req.kind;total+=c->req.max_pclk;++active;
    }
}
cp100fx_accel_handle_t cp100fx_accel_request(const cp100fx_accel_request_t *r)
{
    int slot=-1;
    /* IIR/FFT enum reserved; unsupported requests must not block FIR. */
    if(failed||!r||!r->owner||r->kind!=CP100FX_ACCEL_FIR||
       !r->taps||r->taps>4096u||!r->frames||r->frames>1024u||
       !r->max_pclk||(shared_budget&&r->max_pclk>shared_budget))return 0u;
    for(unsigned i=0;i<CLIENTS;++i){
        if(clients[i].state==FREE){if(slot<0)slot=(int)i;}
        else if(clients[i].req.owner==r->owner)return 0u;
    }
    if(slot<0||serial==~0u)return 0u; /* no generation reuse */
    client_t *c=&clients[slot];
    c->ticket=++serial;c->req=*r;c->work=IDLE;c->state=WAIT;
    grant_waiters();
    return c->ticket;
}
int cp100fx_accel_status(cp100fx_accel_handle_t h)
{
    int i=lookup(h);
    if(i<0)return CP100FX_ACCEL_INVALID;
    switch(clients[i].state){
        case WAIT:return CP100FX_ACCEL_WAIT;
        case GRANTED:return CP100FX_ACCEL_GRANTED;
        case DRAINING:return CP100FX_ACCEL_DRAINING;
        default:return CP100FX_ACCEL_FAULT;
    }
}
static void start_next(void)
{
    int next=-1;
    if(failed||running>=0)return;
    for(unsigned i=0;i<CLIENTS;++i)
        if(clients[i].state==GRANTED&&clients[i].work==QUEUED&&
           (next<0||clients[i].order<clients[next].order))next=(int)i;
    if(next<0)return;
    client_t *c=&clients[next];const cp100fx_accel_job_t *j=&c->job;
    if(!fira_submit(j->coeff,j->taps,j->history,j->length,j->oldest,j->output,j->frames)){
        fail();return;
    }
    c->work=RUNNING;running=next;
}
int cp100fx_accel_submit(cp100fx_accel_handle_t h,const cp100fx_accel_job_t *j)
{
    int i=lookup(h);
    if(failed||i<0||!j)return 0;
    client_t *c=&clients[i];
    if(c->state!=GRANTED||c->work!=IDLE||!j->coeff||!j->history||!j->output||
       !j->taps||j->taps>c->req.taps||!j->frames||j->frames>c->req.frames||
       j->length!=j->taps+j->frames-1u||j->oldest>=j->length)return 0;
    /* bounded FIFO; order wrap is refused until reboot, never ambiguous */
    if(job_order==~0u){
        if(running>=0)return 0;
        for(unsigned k=0;k<CLIENTS;++k)if(clients[k].work==QUEUED)return 0;
        job_order=0u;
    }
    c->job=*j;c->order=++job_order;c->work=QUEUED;
    start_next();
    return !failed;
}
void cp100fx_accel_service(void)
{
    if(failed)return;
    if(running>=0){
        int s=fira_poll();
        if(s<0){fail();return;}
        if(!s)return; /* one read, never spin */
        client_t *c=&clients[running];running=-1;
        if(c->state==DRAINING)clear(c);
        else c->work=DONE;
        grant_waiters();
    }
    start_next();
}
int cp100fx_accel_poll(cp100fx_accel_handle_t h)
{
    int i=lookup(h);
    if(i<0)return CP100FX_ACCEL_INVALID;
    if(failed)return CP100FX_ACCEL_FAULT;
    if(clients[i].work==RUNNING||clients[i].work==QUEUED)cp100fx_accel_service();
    if(failed)return CP100FX_ACCEL_FAULT;
    if(clients[i].state!=GRANTED)return CP100FX_ACCEL_INVALID;
    if(clients[i].work==DONE){clients[i].work=IDLE;return 1;}
    if(clients[i].work==IDLE)return CP100FX_ACCEL_INVALID;
    return 0;
}
int cp100fx_accel_retire(cp100fx_accel_handle_t h)
{
    int i=lookup(h);
    if(i<0)return CP100FX_ACCEL_INVALID;
    if(failed)return CP100FX_ACCEL_FAULT; /* no unsafe reuse */
    if(clients[i].work==RUNNING){
        clients[i].state=DRAINING;return CP100FX_ACCEL_DRAINING;
    }
    clear(&clients[i]);grant_waiters();return 1;
}
void cp100fx_accel_fault(cp100fx_accel_handle_t h)
{if(lookup(h)>=0)fail();}
unsigned cp100fx_accel_last_status(void){return fira_last_status;}

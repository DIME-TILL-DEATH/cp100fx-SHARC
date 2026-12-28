#ifndef CONTROL_TRANSPORT_H
#define CONTROL_TRANSPORT_H

typedef struct {
    unsigned int reads, writes, rejected, aborted, timeouts;
} control_stats_t;
extern volatile control_stats_t control_stats;

void control_start(void);
void control_poll(void);
#endif

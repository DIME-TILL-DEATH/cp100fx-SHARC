#ifndef DSP_NAM_UPDATE_H
#define DSP_NAM_UPDATE_H

/* Single foreground producer. The active model stays live through verify.
 * Step result: pending, done, or negative on failure. */
unsigned int nam_update_capacity(void);
void nam_update_store(unsigned int word, unsigned int value);
void nam_update_check(unsigned int crc);
int nam_update_verify(void);
void nam_update_activate(void);
int nam_update_poll(void);
int nam_update_fault(void);
#endif

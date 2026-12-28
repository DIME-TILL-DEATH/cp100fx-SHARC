#ifndef LEGACY_AMP_BANKS_H
#define LEGACY_AMP_BANKS_H
#include "legacy_power_amp.h"

#define LEGACY_AMP_BANK_COUNT 22u
#define LEGACY_AMP_TAPS 1024u
/* Exact LDR words, ascending addresses, before type2/3 scaling. */
extern const float legacy_amp_banks[LEGACY_AMP_BANK_COUNT*LEGACY_AMP_TAPS];
int legacy_amp_select_builtin(float active[LEGACY_AMP_TAPS],unsigned type,int *flat);
#endif

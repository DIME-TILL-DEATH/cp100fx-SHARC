#ifndef NAM_PROFILE_LAYOUT_H
#define NAM_PROFILE_LAYOUT_H

/* Folded production layout and scheduled comparison transformation of a
 * freshly validated, exclusively owned SRAM
 * copy. Never apply twice. Reload N2P1 before changing the schedule.
 * This header is shared with the host layout tests. */
#include <stdint.h>

#ifndef NAM_DM_AT
#define NAM_DM_AT(address) ((volatile unsigned long dm *)(address))
#endif

typedef union { float value; uint32_t bits; } profile_word_t;

static void nam_profile_prepare(int fold)
{
	volatile unsigned long dm *model = NAM_DM_AT(0xc0100ul);
	volatile unsigned long dm *first = model + 11;
	unsigned int layer, pair, lane;

	for (layer = 1; layer < 23; ++layer) {
		volatile unsigned long dm *desc = first + 24 * layer;
		volatile unsigned long dm *weights = NAM_DM_AT(desc[7]);
		unsigned int row = 2 * (desc[5] + 1);
		/* All four ring writes post-increment by two, including the last. */
		desc[2] -= 2;
		for (pair = 0; pair < 3; ++pair)
			for (lane = 0; lane < 2; ++lane)
				weights[(pair + 1) * row - 2 + lane] = desc[8 + 4 * (pair + 1) + lane];
	}

	if (fold) {
		/* x[j,t] = r[j] * u[t]. Contract j once at load time. Keep
		 * the original residual at word 392 and end the four shorter
		 * rows just before it. The source and destination overlap. */
		const volatile unsigned long dm *r = NAM_DM_AT(model[3]);
		volatile unsigned long dm *w = NAM_DM_AT(first[7]);
		uint32_t compact[56];
		unsigned int tap, j;
		for (pair = 0; pair < 4; ++pair) {
			for (lane = 0; lane < 2; ++lane) {
				for (tap = 0; tap < 6; ++tap) {
					profile_word_t sum, a, b;
					sum.value = 0.0f;
					for (j = 0; j < 8; ++j) {
						a.bits = r[j];
						b.bits = w[98 * pair + 16 * tap + 2 * j + lane];
						sum.value += a.value * b.value;
					}
					compact[14 * pair + 2 * tap + lane] = sum.bits;
				}
				compact[14 * pair + 12 + lane] = 0;
			}
		}
		for (j = 0; j < 56; ++j)
			w[336 + j] = compact[j];
		first[7] += 336;
		first[1] = 6;
		first[5] = 6;
		/* With dilation 1 the dot spans the whole ring. Undo only
		 * the extra fetch, including when the cursor wraps at slot 5. */
		first[6] = 0xfffffffful;
	}
}

#endif

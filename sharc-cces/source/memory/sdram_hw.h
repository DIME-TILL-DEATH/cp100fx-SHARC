#ifndef CP100FX_SDRAM_HW_H
#define CP100FX_SDRAM_HW_H

#include <Cdef21489.h>
#include <def21489.h>

/* ADSP-21489 IOP word address, HRM rev 1.1 B-4 and table A-15.
 * Use a read-only volatile access independent of CCES pointer aliases. */
#define CP100FX_SDSTAT0 (*(const volatile unsigned int *)0x1803u)

#define CP100FX_MS0_BASE ((volatile unsigned long *)0x00200000ul)
#define NOPS8 "nop; nop; nop; nop; nop; nop; nop; nop;"
#define WAIT_SDC() asm volatile(NOPS8)

/* PMCTL (0x2000): the divider change must be followed immediately by
 * at least 15 idle cycles. Keep these in a single asm (HRM 4-158/159). */
#define LATCH_DIVIDERS(value) \
	asm volatile("dm(0x2000) = %0; " NOPS8 NOPS8 : : "d"(value) : "memory")

#endif

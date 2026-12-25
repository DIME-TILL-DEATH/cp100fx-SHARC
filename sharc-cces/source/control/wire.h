#ifndef DSP_CONTROL_WIRE_H
#define DSP_CONTROL_WIRE_H

/* Identical on both processors. Lengths count wire octets, never sizeof.
 * No C structure layout or SHARC word address is part of the ABI. */
enum {
    WIRE_READ = 0x80, WIRE_SYSTEM = 0, WIRE_MASTER = 1,
    WIRE_INFO = 0, WIRE_BUDGET = 0x10, WIRE_LOAD = 0x11,
    WIRE_FAULTS = 0x12, WIRE_METER_BASE = 0x20,
    WIRE_LEVEL = 0, WIRE_EXPRESSION = 1, WIRE_PARAMS = 0x7f,
    WIRE_MAX_BODY = 32, WIRE_INFO_VALUE = 0x31505344u /* DSP1 */
};

/* Audio taps are distinct from the LFO/LED selector in the MCU menus. */
enum {
    TAP_OUTPUT = 0, TAP_INPUT, TAP_PREAMP, TAP_AMP, TAP_CAB1, TAP_CAB2,
    TAP_COUNT, TAP_VALID = 1, TAP_CLIP_L = 2, TAP_CLIP_R = 4
};

static inline unsigned int wire_length(unsigned int address, unsigned int param)
{
    if (address == (WIRE_READ | WIRE_SYSTEM)) {
        if (param == WIRE_INFO || param == WIRE_BUDGET) return 4;
        if (param == WIRE_LOAD || param == WIRE_FAULTS) return 32;
        if (param >= WIRE_METER_BASE && param < WIRE_METER_BASE + TAP_COUNT)
            return 8;
    }
    if (address == WIRE_MASTER || address == (WIRE_READ | WIRE_MASTER)) {
        if (param == WIRE_LEVEL || param == WIRE_EXPRESSION) return 1;
        if (param == WIRE_PARAMS) return 2;
    }
    return 0;
}
#endif

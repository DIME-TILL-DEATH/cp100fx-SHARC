#ifndef DSP_CONTROL_WIRE_H
#define DSP_CONTROL_WIRE_H

/* Identical on both processors. Lengths count wire octets, never sizeof.
 * No C structure layout or SHARC word address is part of the ABI. */
typedef enum {
    WIRE_SYSTEM = 0, WIRE_MASTER = 1, WIRE_NAM = 2 /* reserved */
} WireModule;

#define WIRE_READ 0x80u
#define WIRE_METER_BASE 0x20u
enum { WIRE_MAX_BODY = 32, WIRE_INFO_VALUE = 0x31505344u };
enum WireSystemParameter {
    WIRE_INFO = 0, WIRE_BUDGET = 0x10, WIRE_LOAD = 0x11,
    WIRE_FAULTS = 0x12
};
enum WireMasterParameter { WIRE_LEVEL = 0, WIRE_EXPRESSION = 1, WIRE_PARAMS = 0x7f };
enum { MASTER_MAX = 127, MASTER_LEVEL_OFFSET = 0, MASTER_EXPRESSION_OFFSET = 1, MASTER_BYTES = 2 };

/* Offsets in octets. Both peers access each field by name. */
enum {
    LOAD_SEQUENCE = 0, LOAD_BLOCKS = 4, LOAD_BUDGET = 8, LOAD_WINDOWS = 12,
    LOAD_AVERAGE = 16, LOAD_WINDOW_PEAK = 20, LOAD_LAST = 24, LOAD_PEAK = 28, LOAD_BYTES = 32
};
enum {
    FAULT_SEQUENCE = 0, FAULT_HANDLER_OVER = 4, FAULT_OVER = 8, FAULT_LATE = 12,
    FAULT_HALF = 16, FAULT_RX_REUSED = 20, FAULT_TX_ACTIVE = 24, FAULT_MODE1 = 28, FAULT_BYTES = 32
};
enum {
    METER_TAP_OFFSET = 0, METER_FLAGS_OFFSET = 1, METER_EPOCH_OFFSET = 2,
    METER_LEFT_OFFSET = 4, METER_RIGHT_OFFSET = 6, METER_BYTES = 8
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
        if (param == WIRE_LOAD) return LOAD_BYTES;
        if (param == WIRE_FAULTS) return FAULT_BYTES;
        if (param >= WIRE_METER_BASE && param < WIRE_METER_BASE + TAP_COUNT)
            return METER_BYTES;
    }
    if (address == WIRE_MASTER || address == (WIRE_READ | WIRE_MASTER)) {
        if (param == WIRE_LEVEL || param == WIRE_EXPRESSION) return 1;
        if (param == WIRE_PARAMS) return MASTER_BYTES;
    }
    return 0;
}
#endif

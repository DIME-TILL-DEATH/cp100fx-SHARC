#ifndef DSP_CONTROL_WIRE_H
#define DSP_CONTROL_WIRE_H

/* Identical on both processors. Lengths count wire octets, never sizeof.
 * No C structure layout or SHARC word address is part of the ABI. */
typedef enum {
    WIRE_SYSTEM = 0, WIRE_MASTER = 1, WIRE_NAM = 2
} WireModule;

#define WIRE_READ 0x80u
#define WIRE_METER_BASE 0x20u
enum { WIRE_MAX_BODY = 102, WIRE_INFO_VALUE = 0x31505344u };
enum WireSystemParameter {
    WIRE_INFO = 0, WIRE_BUDGET = 0x10, WIRE_LOAD = 0x11,
    WIRE_FAULTS = 0x12
};
enum WireMasterParameter { WIRE_LEVEL = 0, WIRE_EXPRESSION = 1, WIRE_PARAMS = 0x7f };
enum { MASTER_MAX = 127, MASTER_LEVEL_OFFSET = 0, MASTER_EXPRESSION_OFFSET = 1, MASTER_BYTES = 2 };

/* One in-flight object. Every bulk frame ends in CRC16/IBM-3740 LE,
 * including its two header octets in the calculation. */
enum WireNamParameter {
    NAM_BEGIN = 0xf0, NAM_DATA, NAM_COMMIT, NAM_ABORT, NAM_STATUS, NAM_ACTIVATE
};
enum WireNamState {
    NAM_IDLE, NAM_RECEIVING, NAM_CHECKING, NAM_VERIFIED,
    NAM_SWITCHING, NAM_PLAYING, NAM_FAILED
};
enum WireNamError {
    NAM_OK, NAM_NO_MEMORY, NAM_BAD_IMAGE, NAM_LOAD_FAILED, NAM_AUDIO_FAILED
};
enum {
    NAM_PROFILE_FULL = 1, NAM_IMAGE_BYTES = 50556, NAM_CHUNK_BYTES = 96,
    NAM_CHUNKS = (NAM_IMAGE_BYTES + NAM_CHUNK_BYTES - 1) / NAM_CHUNK_BYTES,
    NAM_ID_OFFSET = 0, NAM_PROFILE_OFFSET = 2, NAM_CRC32_OFFSET = 3,
    NAM_INDEX_OFFSET = 2, NAM_PAYLOAD_OFFSET = 4,
    NAM_STATE_OFFSET = 2, NAM_ERROR_OFFSET = 3, NAM_NEXT_OFFSET = 4,
    NAM_STATUS_CRC32_OFFSET = 6, NAM_CRC_BYTES = 2,
    NAM_BEGIN_BYTES = 9, NAM_DATA_BYTES = NAM_PAYLOAD_OFFSET + NAM_CHUNK_BYTES + NAM_CRC_BYTES,
    NAM_COMMAND_BYTES = 4, NAM_STATUS_BYTES = 12
};

static inline unsigned int wire_crc16_octet(unsigned int crc, unsigned int octet)
{
    unsigned int bit;
    crc ^= octet << 8;
    for (bit = 0; bit < 8; ++bit)
        crc = ((crc << 1) ^ ((crc & 0x8000u) ? 0x1021u : 0u)) & 0xffffu;
    return crc;
}

static inline unsigned int wire_crc16_start(unsigned int address, unsigned int parameter)
{
    return wire_crc16_octet(wire_crc16_octet(0xffffu, address), parameter);
}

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
    if (address == WIRE_NAM) {
        switch (param) {
        case NAM_BEGIN: return NAM_BEGIN_BYTES;
        case NAM_DATA: return NAM_DATA_BYTES;
        case NAM_COMMIT: case NAM_ABORT: case NAM_ACTIVATE: return NAM_COMMAND_BYTES;
        default: return 0;
        }
    }
    if (address == (WIRE_READ | WIRE_NAM) && param == NAM_STATUS) return NAM_STATUS_BYTES;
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

#ifndef DSP_CONTROL_WIRE_H
#define DSP_CONTROL_WIRE_H

/* Identical on both processors. Lengths count wire octets, never sizeof.
 * No C structure layout or SHARC word address is part of the ABI. */
typedef enum {
    WIRE_SYSTEM = 0, WIRE_MASTER = 1,
    WIRE_SLOT_BASE = 0x10,
    WIRE_SLOT_0 = 0x10, WIRE_SLOT_1, WIRE_SLOT_2, WIRE_SLOT_3,
    WIRE_SLOT_4, WIRE_SLOT_5, WIRE_SLOT_6, WIRE_SLOT_7,
    WIRE_SLOT_8, WIRE_SLOT_9, WIRE_SLOT_10, WIRE_SLOT_11,
    WIRE_SLOT_12, WIRE_SLOT_13, WIRE_SLOT_14, WIRE_SLOT_15,
    /* A2-Full position aliases used by existing fixed-module loaders. */
    WIRE_NAM = WIRE_SLOT_2, WIRE_GATE = WIRE_SLOT_3, WIRE_IR = WIRE_SLOT_4
} WireModule;
enum { WIRE_SLOT_COUNT = 16, WIRE_SLOT_LAST = WIRE_SLOT_15 };
enum WirePresetMode { WIRE_CLASSIC = 0, WIRE_A2LIGHT = 1, WIRE_A2FULL = 2 };
enum WireA2FullSlot {
    SLOT_EQ1 = 0, SLOT_FX1, SLOT_NAM, SLOT_GATE, SLOT_IR,
    SLOT_EQ2, SLOT_FX2, SLOT_RV, A2FULL_SLOT_COUNT
};
enum WireModuleType {
    TYPE_NONE = 0, TYPE_EQ, TYPE_MASTER_EQ, TYPE_CHORUS, TYPE_FLANGER,
    TYPE_PHASER, TYPE_TREMOLO, TYPE_RESONANCE_FILTER, TYPE_NAM_A2FULL,
    TYPE_IR, TYPE_GATE, TYPE_REVERB, TYPE_NAM_A2LIGHT
};
enum WireSlotParameter {
    SLOT_TYPE = 0, SLOT_ENABLE = 1, SLOT_LOCAL_BASE = 2,
    SLOT_TIME_MS = 34, SLOT_FREQUENCY_HZ = 35, SLOT_STATUS = 0xe0
};
enum { SLOT_SCALAR_COUNT = 36, SLOT_STATUS_BYTES = 8,
    SLOT_SEQ_OFFSET = 0, SLOT_PARAM_OFFSET = 2, SLOT_RESULT_OFFSET = 3,
    SLOT_VALUE_OFFSET = 4, SLOT_BOUND_OFFSET = 6 };
enum WireSlotResult {
    SLOT_OK = 0, SLOT_PENDING, SLOT_BUSY, SLOT_INVALID_TYPE,
    SLOT_INVALID_PARAMETER, SLOT_NO_MEMORY, SLOT_INIT_FAILED,
    SLOT_DISABLE_FAILED, SLOT_UNSUPPORTED
};
enum { MODE_STATUS_BYTES = 6 };
static inline int wire_is_slot(unsigned int address)
{
    return address >= WIRE_SLOT_BASE && address <= WIRE_SLOT_LAST;
}
static inline int wire_type_allowed(unsigned int slot, unsigned int type)
{
    switch (slot) {
    case SLOT_EQ1: case SLOT_EQ2: return type == TYPE_NONE || type == TYPE_EQ;
    case SLOT_FX1: return type == TYPE_NONE ||
        (type >= TYPE_CHORUS && type <= TYPE_RESONANCE_FILTER);
    case SLOT_FX2: return type == TYPE_NONE ||
        (type >= TYPE_CHORUS && type <= TYPE_TREMOLO);
    case SLOT_NAM: return type == TYPE_NAM_A2FULL;
    case SLOT_GATE: return type == TYPE_GATE;
    case SLOT_IR: return type == TYPE_IR;
    case SLOT_RV: return type == TYPE_NONE;
    default: return 0;
    }
}

#define WIRE_READ 0x80u
#define WIRE_METER_BASE 0x20u
/* DSP3: profile-local slots, U16 controls and semantic status. */
enum {
	CP100FX_SDRAM_OFF, CP100FX_SDRAM_CHECKING, CP100FX_SDRAM_READY,
	CP100FX_SDRAM_LAYOUT_ERROR, CP100FX_SDRAM_CLOCK_ERROR,
	CP100FX_SDRAM_BUSY, CP100FX_SDRAM_CONFIG_ERROR,
	CP100FX_SDRAM_TIMEOUT, CP100FX_SDRAM_DATA_ERROR
};
/* SDRAM status, qualified/available counts in 32-bit words. */
enum { MEMORY_STATUS = 0, MEMORY_TESTED = 4, MEMORY_AVAILABLE = 8,
    MEMORY_CLOCK = 12, MEMORY_OFFSET = 16, MEMORY_EXPECTED = 20,
    MEMORY_OBSERVED = 24, MEMORY_SDSTAT = 28, MEMORY_BYTES = 32 };
enum { WIRE_MAX_READ_BODY = 32, WIRE_INFO_VALUE = 0x33505344u };
enum WireSystemParameter {
    WIRE_INFO = 0, WIRE_PRESET_MODE = 1, WIRE_BUDGET = 0x10, WIRE_LOAD = 0x11,
    WIRE_FAULTS = 0x12, WIRE_MEMORY = 0x13
};
enum WireMasterParameter { WIRE_LEVEL = 0, WIRE_EXPRESSION = 1, WIRE_PARAMS = 0x7f };
enum { MASTER_MAX = 127, MASTER_LEVEL_OFFSET = 0, MASTER_EXPRESSION_OFFSET = 1, MASTER_BYTES = 2 };

/* One in-flight object. Every bulk frame ends in CRC16/IBM-3740 LE,
 * including its two header octets in the calculation. */
enum WireContainerParameter {
    CONTAINER_BEGIN = 0xf0, CONTAINER_DATA, CONTAINER_COMMIT,
    CONTAINER_ABORT, CONTAINER_STATUS, CONTAINER_ACTIVATE
};
/* Existing loader terminology aliases the common container commands. */
enum WireNamParameter {
    NAM_ENABLE = SLOT_ENABLE, NAM_BEGIN = CONTAINER_BEGIN,
    NAM_DATA = CONTAINER_DATA, NAM_COMMIT = CONTAINER_COMMIT,
    NAM_ABORT = CONTAINER_ABORT, NAM_STATUS = CONTAINER_STATUS,
    NAM_ACTIVATE = CONTAINER_ACTIVATE
};
enum WireNamState {
    NAM_IDLE, NAM_RECEIVING, NAM_CHECKING, NAM_VERIFIED,
    NAM_SWITCHING, NAM_PLAYING, NAM_FAILED
};
enum WireNamError {
    NAM_OK, NAM_NO_MEMORY, NAM_BAD_IMAGE, NAM_LOAD_FAILED, NAM_AUDIO_FAILED
};
enum {
    NAM_PROFILE_FULL = 1, NAM_IMAGE_BYTES = 50556, NAM_CHUNK_BYTES = 1536,
    NAM_CHUNKS = (NAM_IMAGE_BYTES + NAM_CHUNK_BYTES - 1) / NAM_CHUNK_BYTES,
    NAM_ID_OFFSET = 0, NAM_PROFILE_OFFSET = 2, NAM_CRC32_OFFSET = 3,
    NAM_INDEX_OFFSET = 2, NAM_PAYLOAD_OFFSET = 4,
    NAM_STATE_OFFSET = 2, NAM_ERROR_OFFSET = 3, NAM_NEXT_OFFSET = 4,
    NAM_STATUS_CRC32_OFFSET = 6, NAM_CRC_BYTES = 2,
    NAM_BEGIN_BYTES = 9, NAM_DATA_BYTES = NAM_PAYLOAD_OFFSET + NAM_CHUNK_BYTES + NAM_CRC_BYTES,
    NAM_COMMAND_BYTES = 4, NAM_STATUS_BYTES = 12,
    WIRE_MAX_BODY = NAM_DATA_BYTES
};

/* IR: one mono PCM24 LE image, zero padded to 4096 samples. Scalar controls
 * keep their established numeric ranges in U16. Bulk layout/CRC matches NAM, but states are independent. */
enum WireIrParameter {
    IR_ENABLE = SLOT_ENABLE, IR_VOLUME = SLOT_LOCAL_BASE, IR_PAN,
    IR_BEGIN = CONTAINER_BEGIN, IR_DATA = CONTAINER_DATA,
    IR_COMMIT = CONTAINER_COMMIT, IR_ABORT = CONTAINER_ABORT,
    IR_STATUS = CONTAINER_STATUS, IR_ACTIVATE = CONTAINER_ACTIVATE
};
enum WireIrState {
    IR_IDLE, IR_RECEIVING, IR_VERIFIED, IR_SWITCHING, IR_PLAYING, IR_FAILED
};
enum WireIrError { IR_OK, IR_UNAVAILABLE, IR_BAD_IMAGE, IR_AUDIO_FAILED };
enum {
    IR_TAPS = 4096, IR_IMAGE_BYTES = IR_TAPS * 3, IR_CHUNKS = IR_IMAGE_BYTES / NAM_CHUNK_BYTES,
    IR_PCM24 = 1, IR_MAX = 127, IR_CENTER = 63, IR_DEFAULT_VOLUME = 82
};

/* Gate's local values retain the established 0..127 encoding in U16. */
enum WireGateParameter { GATE_ENABLE = SLOT_ENABLE, GATE_THRESHOLD_BYTE = SLOT_LOCAL_BASE, GATE_ATTACK_BYTE, GATE_DECAY_BYTE };
enum { GATE_MAX = 127, GATE_DEFAULT_THRESHOLD = 64, GATE_DEFAULT_ATTACK = 0,
       GATE_DEFAULT_DECAY = 8 };

static inline unsigned int wire_crc16_octet(unsigned int crc, unsigned int octet)
{
    /* Two four-bit steps, same CRC16/IBM-3740. Bound foreground
     * work while the audio ISR preempts long bulk-frame validation. */
    static const unsigned int table[16] = {
        0x0000u, 0x1021u, 0x2042u, 0x3063u, 0x4084u, 0x50a5u, 0x60c6u, 0x70e7u,
        0x8108u, 0x9129u, 0xa14au, 0xb16bu, 0xc18cu, 0xd1adu, 0xe1ceu, 0xf1efu
    };
    crc ^= octet << 8;
    crc = ((crc << 4) ^ table[(crc >> 12) & 15u]) & 0xffffu;
    return ((crc << 4) ^ table[crc >> 12]) & 0xffffu;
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
    const unsigned int module = address & ~WIRE_READ;
    if (wire_is_slot(module)) {
        if (address & WIRE_READ) {
            if (param == SLOT_STATUS) return SLOT_STATUS_BYTES;
            if (param == CONTAINER_STATUS) return NAM_STATUS_BYTES;
            return 0;
        }
        if (param < SLOT_SCALAR_COUNT) return 2;
        switch (param) {
        case CONTAINER_BEGIN: return NAM_BEGIN_BYTES;
        case CONTAINER_DATA: return NAM_DATA_BYTES;
        case CONTAINER_COMMIT: case CONTAINER_ABORT: case CONTAINER_ACTIVATE: return NAM_COMMAND_BYTES;
        default: return 0;
        }
    }
    if (address == WIRE_SYSTEM && param == WIRE_PRESET_MODE) return 2;
    if (address == (WIRE_READ | WIRE_SYSTEM)) {
        if (param == WIRE_INFO || param == WIRE_BUDGET) return 4;
        if (param == WIRE_PRESET_MODE) return MODE_STATUS_BYTES;
        if (param == WIRE_LOAD) return LOAD_BYTES;
        if (param == WIRE_FAULTS) return FAULT_BYTES;
        if (param == WIRE_MEMORY) return MEMORY_BYTES;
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

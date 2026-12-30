#include "registers.h"
#include "modules.h"
#include "wire.h"
#include "octets.h"
#include "../modules/nam/pipeline/nam_profile_mode.h"
#include "../modules/ir/ir.h"
#include "../dsp/dsp_chain.h"
#if CP100FX_IR_AVAILABLE
#include "../modules/eq/eq.h"
#include "../modules/chorus/chorus.h"
#include "../modules/flanger/flanger.h"
#include "../modules/phaser/phaser.h"
#include "../modules/tremolo/tremolo.h"
#include "../modules/resonance_filter/resonance_filter.h"
#endif

/* Only the foreground control owner accesses these results. TYPE may
 * outlive a frame; refresh its result from the existing retirement manager.
 * The sequence identifies completed scalar frames, not audio samples. */
typedef struct {
    unsigned int sequence, parameter, value, result;
    unsigned int pending;
} slot_reply_t;
static slot_reply_t replies[WIRE_SLOT_COUNT];
static unsigned int requested_mode = WIRE_A2FULL;
static unsigned int mode_result = SLOT_OK;

static unsigned int internal_id(unsigned int slot)
{
    static const unsigned int ids[A2FULL_SLOT_COUNT] = {
        CP100FX_DSP_MODULE_EQ1, CP100FX_DSP_MODULE_FX1,
        CP100FX_DSP_MODULE_NAM, CP100FX_DSP_MODULE_GATE,
        CP100FX_DSP_MODULE_IR, CP100FX_DSP_MODULE_EQ2,
        CP100FX_DSP_MODULE_FX2, CP100FX_DSP_MODULE_RV
    };
    return slot < A2FULL_SLOT_COUNT ? ids[slot] : 0u;
}

static unsigned int bound_type(unsigned int slot)
{
    const unsigned int type = cp100fx_dsp_bound_type(internal_id(slot));
    if (!type) return TYPE_NONE;
    switch (slot) {
    case SLOT_NAM: return TYPE_NAM_A2FULL;
    case SLOT_GATE: return TYPE_GATE;
    case SLOT_IR: return TYPE_IR;
    default: return type;
    }
}

static unsigned int assignment_result(int result)
{
    switch (result) {
    case CP100FX_ASSIGN_OK: return SLOT_OK;
    case CP100FX_ASSIGN_PENDING: return SLOT_PENDING;
    case CP100FX_ASSIGN_BUSY: return SLOT_BUSY;
    case CP100FX_ASSIGN_NO_MEMORY: return SLOT_NO_MEMORY;
    case CP100FX_ASSIGN_INIT_FAILED: return SLOT_INIT_FAILED;
    case CP100FX_ASSIGN_DISABLE_FAILED: return SLOT_DISABLE_FAILED;
    default: return SLOT_INVALID_TYPE;
    }
}

static void refresh_slot(unsigned int slot)
{
    slot_reply_t *r = &replies[slot];
    if (r->pending) {
        const unsigned int result = assignment_result(cp100fx_dsp_assignment_status(internal_id(slot)));
        if (result != SLOT_PENDING) {
            r->pending = 0u;
            if (r->parameter == SLOT_TYPE && r->result == SLOT_PENDING) r->result = result;
        }
    }
}

static unsigned int assign(unsigned int slot, unsigned int type)
{
    if (!wire_type_allowed(slot, type)) return SLOT_INVALID_TYPE;
    if (slot == SLOT_NAM || slot == SLOT_GATE || slot == SLOT_IR)
        return bound_type(slot) == type ? SLOT_OK : SLOT_UNSUPPORTED;
    if (slot == SLOT_RV) return SLOT_OK;
#if CP100FX_IR_AVAILABLE
    {
        const int mono = slot == SLOT_EQ1 || slot == SLOT_FX1;
        const cp100fx_dsp_ops_t *ops = 0;
        switch (type) {
        case TYPE_NONE: break;
        case TYPE_EQ: ops = mono ? &cp100fx_eq_mono : &cp100fx_eq_stereo; break;
        case TYPE_CHORUS: ops = mono ? &cp100fx_chorus_mono : &cp100fx_chorus_stereo; break;
        case TYPE_FLANGER: ops = mono ? &cp100fx_flanger_mono : &cp100fx_flanger_stereo; break;
        case TYPE_PHASER: ops = mono ? &cp100fx_phaser_mono : &cp100fx_phaser_stereo; break;
        case TYPE_TREMOLO: ops = mono ? &cp100fx_tremolo_mono : &cp100fx_tremolo_stereo; break;
        case TYPE_RESONANCE_FILTER: ops = &cp100fx_resonance_filter_mono; break;
        default: return SLOT_INVALID_TYPE;
        }
        return assignment_result(cp100fx_dsp_assign(internal_id(slot), ops));
    }
#else
    return SLOT_UNSUPPORTED;
#endif
}

static int scalar(unsigned int slot, unsigned int param, const volatile unsigned int *data)
{
    slot_reply_t *r = &replies[slot];
    const unsigned int value = get16(data);
    unsigned int result = SLOT_INVALID_PARAMETER;
    int accepted = 0;
    refresh_slot(slot);
    if (slot >= A2FULL_SLOT_COUNT) result = SLOT_UNSUPPORTED;
    else if (r->pending) result = SLOT_BUSY;
    else if (param == SLOT_TYPE) {
        result = assign(slot, value);
        r->pending = result == SLOT_PENDING;
    } else if (param == SLOT_ENABLE && value > 1u) result = SLOT_INVALID_PARAMETER;
    else if (bound_type(slot) == TYPE_NONE)
        result = param == SLOT_ENABLE && !value ? SLOT_OK : SLOT_INVALID_PARAMETER;
#if !CP100FX_NAM_PROFILE
    else if (slot == SLOT_NAM) {
        if (param == NAM_ENABLE) accepted = nam_write(param, data);
    } else if (slot == SLOT_GATE) {
        accepted = gate_write(param, data);
    }
#endif
#if CP100FX_IR_AVAILABLE
    else if (slot == SLOT_IR) {
        if (param == IR_ENABLE || param == IR_VOLUME || param == IR_PAN)
            accepted = ir_write(param, data);
    }
#endif
    else {
        unsigned int p = CP100FX_DSP_PARAM_ENABLE;
        if (param == SLOT_TIME_MS) p = CP100FX_DSP_PARAM_FX_TIME_MS;
        else if (param == SLOT_FREQUENCY_HZ) p = CP100FX_DSP_PARAM_FX_FREQUENCY_HZ;
        else if (param >= SLOT_LOCAL_BASE) p = CP100FX_DSP_PARAM_FX_BASE + param - SLOT_LOCAL_BASE;
        accepted = cp100fx_dsp_set_parameter(internal_id(slot), p, value);
    }
    if (accepted) result = SLOT_OK;
    r->sequence = (r->sequence + 1u) & 0xffffu;
    r->parameter = param;
    r->value = value;
    r->result = result;
    return result == SLOT_OK || result == SLOT_PENDING;
}

static int slot_read(unsigned int slot, unsigned int param, volatile unsigned int *p)
{
    if (param == SLOT_STATUS) {
        const slot_reply_t *r = &replies[slot];
        refresh_slot(slot);
        put16(p + SLOT_SEQ_OFFSET, r->sequence);
        p[SLOT_PARAM_OFFSET] = r->parameter;
        p[SLOT_RESULT_OFFSET] = r->result;
        put16(p + SLOT_VALUE_OFFSET, r->value);
        put16(p + SLOT_BOUND_OFFSET, bound_type(slot));
        return 1;
    }
#if !CP100FX_NAM_PROFILE
    if (slot == SLOT_NAM && param == CONTAINER_STATUS) return nam_read(param, p);
#endif
#if CP100FX_IR_AVAILABLE
    if (slot == SLOT_IR && param == CONTAINER_STATUS) return ir_read(param, p);
#endif
    if (param == CONTAINER_STATUS) {
        unsigned int i, crc = wire_crc16_start(WIRE_READ | (WIRE_SLOT_BASE + slot), param);
        for (i = 0; i < NAM_STATUS_BYTES - NAM_CRC_BYTES; ++i) {
            p[i] = 0u;
            crc = wire_crc16_octet(crc, 0u);
        }
        put16(p + i, crc);
        return 1;
    }
    return 0;
}

int control_read(unsigned int address, unsigned int param,
        volatile unsigned int *p, unsigned int size)
{
    const unsigned int module = address & ~WIRE_READ;
    if (!p || !(address & WIRE_READ) || !size || wire_length(address, param) != size) return 0;
    if (module == WIRE_SYSTEM) {
        if (param == WIRE_PRESET_MODE) {
            put16(p, WIRE_A2FULL); put16(p + 2, requested_mode); put16(p + 4, mode_result);
            return 1;
        }
        return system_read(param, p);
    }
    if (module == WIRE_MASTER) return master_read(param, p);
    if (wire_is_slot(module)) return slot_read(module - WIRE_SLOT_BASE, param, p);
    return 0;
}

int control_write(unsigned int address, unsigned int param,
        const volatile unsigned int *p, unsigned int size)
{
    unsigned int slot;
    if (!p || (address & WIRE_READ) || !size || wire_length(address, param) != size) return 0;
    if (address == WIRE_MASTER) return master_write(param, p);
    if (address == WIRE_SYSTEM && param == WIRE_PRESET_MODE) {
        requested_mode = get16(p);
        mode_result = requested_mode == WIRE_A2FULL ? SLOT_OK : SLOT_UNSUPPORTED;
        return mode_result == SLOT_OK;
    }
    if (!wire_is_slot(address)) return 0;
    slot = address - WIRE_SLOT_BASE;
    if (param < SLOT_SCALAR_COUNT) return scalar(slot, param, p);
#if !CP100FX_NAM_PROFILE
    if (slot == SLOT_NAM) return nam_write(param, p);
#endif
#if CP100FX_IR_AVAILABLE
    if (slot == SLOT_IR) return ir_write(param, p);
#endif
    return 0;
}

void control_service(void)
{
#if !CP100FX_NAM_PROFILE
    nam_service();
#endif
#if CP100FX_IR_AVAILABLE
    ir_service();
#endif
    cp100fx_dsp_service();
}

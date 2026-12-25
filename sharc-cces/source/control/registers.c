#include "registers.h"
#include "modules.h"
#include "wire.h"
#include "../nam/pipeline/nam_profile_mode.h"

typedef struct {
    WireModule id;
    module_reader_t read;
    module_writer_t write;
    void (*service)(void);
} module_t;

static const module_t modules[] = {
    { WIRE_SYSTEM, system_read, 0, 0 },
    { WIRE_MASTER, master_read, master_write, 0 },
#if !CP100FX_NAM_PROFILE
    { WIRE_NAM, nam_read, nam_write, nam_service }
#endif
};
#define MODULE_COUNT (sizeof modules / sizeof modules[0])

static const module_t *lookup(unsigned int address, unsigned int param, unsigned int size)
{
    unsigned int i;
    if (!size || wire_length(address, param) != size) return 0;
    for (i = 0; i < MODULE_COUNT; ++i)
        if (modules[i].id == (address & ~WIRE_READ)) return &modules[i];
    return 0;
}

int control_read(unsigned int address, unsigned int param,
        volatile unsigned int *p, unsigned int size)
{
    const module_t *module = lookup(address, param, size);
    return p && (address & WIRE_READ) && module && module->read && module->read(param, p);
}

int control_write(unsigned int address, unsigned int param,
        const volatile unsigned int *p, unsigned int size)
{
    const module_t *module = lookup(address, param, size);
    return p && !(address & WIRE_READ) && module && module->write && module->write(param, p);
}

void control_service(void)
{
    unsigned int i;
    for (i = 0; i < MODULE_COUNT; ++i)
        if (modules[i].service) modules[i].service();
}

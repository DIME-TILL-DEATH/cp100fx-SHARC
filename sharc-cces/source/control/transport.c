#include "../config.h"
#include "transport.h"
#include "wire.h"
#include "registers.h"
#include "../board/spi_port.h"

#define PHASE_TIMEOUT 4000000u /* 10 ms at 400 MHz */
enum phase { IDLE, HEADER, PRIME, BODY, DRAIN };
static enum phase phase;
static unsigned int since, size;
static int reading;

#pragma section("cp_dma", ZERO_INIT)
static volatile unsigned int header[2];
/* Long bulk payload: SPIA DMA still uses one 32-bit word per octet.
 * Keep it out of the fixed 512-word SPORT/short-header reservation. */
#pragma section("cp_spi", ZERO_INIT)
static volatile unsigned int body[WIRE_MAX_BODY];
volatile control_stats_t control_stats;

static void rearm(void)
{
    port_stop();
    (void)port_released();
    port_arm(header, 2u, 0);
    phase = IDLE;
    port_signal(0);
}

void control_start(void)
{
    port_init();
    if (port_selected()) phase = DRAIN; /* MCU reset with active select */
    else rearm();
}

static void discard(void)
{
    port_stop();
    phase = DRAIN;
    if (!port_selected()) rearm();
}

static void grant(void)
{
    /* Selection may have changed during an intervening audio ISR. */
    if (!port_selected() || port_released()) {
        ++control_stats.aborted;
        discard();
        return;
    }
    since = port_cycles();
    phase = BODY;
    port_signal(1);
}

void control_poll(void)
{
    int selected = port_selected();
    if (phase == DRAIN) {
        if (!selected) rearm();
        return;
    }
    if (phase == IDLE) {
        if (!selected) {
            /* An entire short/aborted selection can fall inside an ISR. */
            if (port_released()) {
                ++control_stats.aborted;
                rearm();
            } else {
                control_service();
            }
            return;
        }
        phase = HEADER;
        since = port_cycles();
    }
    if (port_cycles() - since >= PHASE_TIMEOUT) {
        ++control_stats.timeouts;
        discard();
        return;
    }
    if (port_released() || !selected) {
        if (phase != BODY || port_selected() || !port_complete(reading)) {
            ++control_stats.aborted;
            discard();
            return;
        }
        if (reading) ++control_stats.reads;
        else if (control_write(header[0], header[1], body, size))
            ++control_stats.writes;
        else ++control_stats.rejected;
        rearm();
        return;
    }
    if (phase == HEADER && port_complete(0)) {
        size = wire_length(header[0], header[1]);
        reading = (header[0] & WIRE_READ) != 0;
        if (!size || size > WIRE_MAX_BODY ||
            (reading && !control_read(header[0], header[1], body, size))) {
            ++control_stats.rejected;
            discard();
            return;
        }
        port_stop();
        port_arm(body, size, reading);
        if (!reading) grant();
        else phase = PRIME;
    }
    if (phase == PRIME && port_tx_primed()) grant();
}

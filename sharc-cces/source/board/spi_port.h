#ifndef BOARD_SPI_PORT_H
#define BOARD_SPI_PORT_H
/* Port owns DMA and the CS edge latch. No SPI interrupt on the audio core. */
void port_init(void);
unsigned int port_cycles(void);
int port_selected(void);
int port_released(void);
void port_stop(void);
void port_arm(volatile unsigned int *buffer, unsigned int length, int transmit);
int port_complete(int transmit);
int port_tx_primed(void);
void port_signal(int high);
#endif

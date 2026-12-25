#ifndef CONTROL_REGISTERS_H
#define CONTROL_REGISTERS_H
/* Each buffer slot holds one zero-extended SPI octet. */
int control_read(unsigned int address, unsigned int param,
        volatile unsigned int *body, unsigned int size);
int control_write(unsigned int address, unsigned int param,
        const volatile unsigned int *body, unsigned int size);
void control_service(void);
#endif

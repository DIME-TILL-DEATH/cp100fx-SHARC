#ifndef CONTROL_MODULES_H
#define CONTROL_MODULES_H

/* The dispatcher guarantees direction, parameter and exact size. */
typedef int (*module_reader_t)(unsigned int parameter, volatile unsigned int *reply);
typedef int (*module_writer_t)(unsigned int parameter, const volatile unsigned int *data);

int system_read(unsigned int parameter, volatile unsigned int *reply);
int master_read(unsigned int parameter, volatile unsigned int *reply);
int master_write(unsigned int parameter, const volatile unsigned int *data);
int nam_read(unsigned int parameter, volatile unsigned int *reply);
int nam_write(unsigned int parameter, const volatile unsigned int *data);
void nam_service(void);
int ir_read(unsigned int parameter, volatile unsigned int *reply);
int ir_write(unsigned int parameter, const volatile unsigned int *data);
void ir_service(void);
int gate_write(unsigned int parameter, const volatile unsigned int *data);
#endif

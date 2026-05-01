#ifndef REGISTROSEINSTRUCCIONES
#define REGISTROSEINSTRUCCIONES

#include <utils/utils.h>
#include <stdint.h>

extern t_registros* registros;

void set(void *reg, const void* valor, size_t size);

void sum(size_t *reg_destino, size_t *reg_origen);

void sub(size_t *reg_destino, size_t *reg_origen);


#endif
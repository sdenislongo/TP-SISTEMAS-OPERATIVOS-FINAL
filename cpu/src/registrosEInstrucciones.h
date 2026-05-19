#ifndef REGISTROSEINSTRUCCIONES
#define REGISTROSEINSTRUCCIONES

#include <utils/utils.h>
#include <stdint.h>

extern t_registros* registros;
typedef struct{
    op_code opcode; //puede ser uno de mis opcodes o el de la syscall 
    char* valor1;
    char* valor2;
}t_instruccion;

void set(void *reg, const void* valor, size_t size);

void sum(void *reg_destino, void *reg_origen, size_t size_destino, size_t size_origen);

void sub(void *reg_destino, void *reg_origen, size_t size_destino, size_t size_origen);

void jnz(void *reg, size_t size, uint32_t instruccion);


#endif
#ifndef REGISTROSEINSTRUCCIONES
#define REGISTROSEINSTRUCCIONES

#include <utils/utils.h>
#include <stdint.h>

extern t_registros* registros;
extern conexion_kernel_scheduler;

typedef struct{
    op_code opcode; //puede ser uno de mis opcodes o el de la syscall 
    void* valor1;
    size_t size1;
    bool puedofreear1;
    void* valor2;
    size_t size2;
    bool puedofreear2;
}t_instruccion;

void set(void *reg, const void* valor, size_t size);

void sum(void *reg_destino, void *reg_origen, size_t size_destino, size_t size_origen);

void sub(void *reg_destino, void *reg_origen, size_t size_destino, size_t size_origen);

void jnz(void *reg, size_t size, uint32_t instruccion);

void mutex(void *nombre, size_t size, op_code operacion);

void io(void* regdirlogica, size_t sizedir, void* regtamanio, size_t sizetamanio, op_code operacion);

void mem_alloc(uint32_t idsegmento, uint32_t tamaniosegmento);

void mem_free(uint32_t idsegmento);

void sleep_syscall(uint32_t time);

void exit_syscall();

void init_proc(void* nombrearchivo, size_t sizenombre, uint32_t prioridad);

#endif
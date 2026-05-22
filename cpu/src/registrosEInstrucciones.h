#ifndef REGISTROSEINSTRUCCIONES
#define REGISTROSEINSTRUCCIONES

#include <utils/utils.h>
#include <stdint.h>

extern t_registros* registros;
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

void mutex(void *nombre, size_t size, op_code operacion, int conexion_kernel_memory);

void io(void* regdirlogica, size_t sizedir, void* regtamanio, size_t sizetamanio, op_code operacion, int conexion_kernel_scheduler);

void mem_alloc(uint32_t idsegmento, uint32_t tamaniosegmento, int conexion_kernel_scheduler);

void mem_free(uint32_t idsegmento, int conexion_kernel_scheduler);

void sleep_syscall(uint32_t time, int conexion_kernel_scheduler);

void exit_syscall(int conexion_kernel_scheduler);

void init_proc(void* nombrearchivo, size_t sizenombre, uint32_t prioridad, int conexion_kernel_scheduler);

#endif
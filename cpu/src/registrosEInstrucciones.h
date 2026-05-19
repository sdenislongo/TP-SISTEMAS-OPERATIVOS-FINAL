#ifndef REGISTROSEINSTRUCCIONES
#define REGISTROSEINSTRUCCIONES

#include <utils/utils.h>
#include <stdint.h>

extern t_registros registros;
typedef enum{
    NOOP,
    SET,
    MOV_IN,
    MOV_OUT,
    SUM,
    SUB,
    JNZ,
    COPY_MEM,
    MUTEX_CREATE,
    MUTEX_LOCK,
    MUTEX_UNLOCK,
    MEM_ALLOC,
    MEM_FREE,
    SLEEP,
    STDOUT,
    STDIN,
    INIT_PROC,
    EXIT,
}inst_op_code;
typedef struct{

}t_instruccion;

void set(void *reg, const void* valor, size_t size);

void sum(void *reg_destino, void *reg_origen, size_t size_destino, size_t size_origen);

void sub(void *reg_destino, void *reg_origen, size_t size_destino, size_t size_origen);

void jnz(void *reg, size_t size, uint32_t instruccion);


#endif
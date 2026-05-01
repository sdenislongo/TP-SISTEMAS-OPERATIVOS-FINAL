#include <registrosEInstrucciones.h>

void set(void *reg, const void* valor, size_t size){
    switch(size){
        case 1:
            *(uint8_t*)reg = *(uint8_t*)valor;
            break;
        case 4:
            *(uint32_t*)reg = *(uint32_t*)valor;
            break;
    }
}

void sum(size_t *reg_destino, size_t *reg_origen){
    *reg_destino = *reg_destino + *reg_origen;
}

void sub(size_t *reg_destino, size_t *reg_origen){
    *reg_destino = *reg_destino - *reg_origen;
}

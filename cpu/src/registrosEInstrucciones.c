#include <registrosEInstrucciones.h>

uint32_t PC;
uint8_t AX;
uint8_t BX;
uint8_t CX;
uint8_t DX;
uint32_t EAX;
uint32_t EBX;
uint32_t ECX;
uint32_t EDX;
uint32_t SI;
uint32_t DI;

void set(size_t *reg, size_t valor){
    *reg = valor;
}

void sum(size_t *reg_destino, size_t *reg_origen){
    *reg_destino = *reg_destino + *reg_origen;
}

void sub(size_t *reg_destino, size_t *reg_origen){
    *reg_destino = *reg_destino - *reg_origen;
}

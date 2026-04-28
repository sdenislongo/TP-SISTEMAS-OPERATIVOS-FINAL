#ifndef REGISTROSEINSTRUCCIONES
#define REGISTROSEINSTRUCCIONES

#include <utils/utils.h>
#include <stdint.h>

extern uint32_t PC;
extern uint8_t AX;
extern uint8_t BX;
extern uint8_t CX;
extern uint8_t DX;
extern uint32_t EAX;
extern uint32_t EBX;
extern uint32_t ECX;
extern uint32_t EDX;
extern uint32_t SI;
extern uint32_t DI;

void set(size_t *reg, size_t valor);

void sum(size_t *reg_destino, size_t *reg_origen);

void sub(size_t *reg_destino, size_t *reg_origen);


#endif
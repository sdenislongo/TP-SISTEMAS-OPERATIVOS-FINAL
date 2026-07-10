#ifndef OPERACIONES_MEMORY_STICK_H
#define OPERACIONES_MEMORY_STICK_H

#include <utils/utils.h>


bool direccion_valida(uint32_t direccion_fisica, uint32_t tamanio);

void atender_lectura_memoria(int socket_cliente);

void atender_escritura_memoria(int socket_cliente);

void enviar_respuesta_memoria(int socket_cliente, op_code codigo);

void enviar_lectura_ok(int socket_cliente, void* datos, uint32_t tamanio);

#endif
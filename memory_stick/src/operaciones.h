#ifndef OPERACIONES_MEMORY_STICK_H
#define OPERACIONES_MEMORY_STICK_H

#include <utils/utils.h>


bool direccion_valida(uint32_t direccion_fisica, uint32_t tamanio);

void atender_lectura_memoria(int socket_cpu, t_paquete* paquete);

void atender_escritura_memoria(int socket_cpu, t_paquete* paquete);

#endif
#ifndef OPERACIONES_MEMORY_STICK_H
#define OPERACIONES_MEMORY_STICK_H

#include <utils/utils.h>

bool direccion_valida(int direccion_fisica, int tamanio);
void atender_lectura_memoria(int socket_cpu);
void atender_escritura_memoria(int socket_cpu);

#endif
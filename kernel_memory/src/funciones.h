#ifndef FUNCIONES_H
#define FUNCIONES_H

#include "kernelMemory.h"

t_proceso_km* buscar_proceso(uint32_t pid);
t_list*       cargar_instrucciones(const char* path);
void          liberar_proceso(t_proceso_km* p);
void          serializar_registros(t_paquete* paquete, t_registros* regs);
t_registros   deserializar_registros(t_paquete* paquete, int* offset);

// Nuevos helpers checkpoint 3
t_memory_stick* buscar_memory_stick_por_direccion(uint32_t direccion_global);

t_hueco* buscar_hueco(uint32_t tamanio);

void compactar_memoria();

#endif
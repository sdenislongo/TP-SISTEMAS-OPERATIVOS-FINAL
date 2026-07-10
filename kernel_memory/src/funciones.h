#ifndef FUNCIONES_H
#define FUNCIONES_H

#include "kernelMemory.h"

t_proceso_km* buscar_proceso(uint32_t pid);
t_list*       cargar_instrucciones(const char* path);
void          liberar_proceso(t_proceso_km* p);
void          serializar_registros(t_paquete* paquete, t_registros* regs);
t_registros   deserializar_registros(t_paquete* paquete, int* offset);

void consolidar_huecos(t_list* tabla_huecos);
t_memory_stick* buscar_memory_stick(uint32_t dir_fisica_global);
t_segmento* buscar_segmento(t_proceso_km* proc, uint32_t dir_fisica);
void* leer_de_memoria(uint32_t base_global, uint32_t tamanio);
void  escribir_en_memoria(uint32_t base_global, void* datos, uint32_t tamanio);

t_hueco* buscar_hueco(uint32_t tamanio);
uint32_t espacio_libre_total();
void compactar_memoria();
bool comparar_base(void* a, void* b);
void mover_segmento(uint32_t base_origen, uint32_t base_destino, uint32_t tamanio);

void enviar_lista_ms(int socket_cpu);

void destruir_memory_stick(void* elem);

#endif
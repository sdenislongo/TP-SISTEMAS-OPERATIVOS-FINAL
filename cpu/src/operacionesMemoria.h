#ifndef OPERACIONESMEMORIA
#define OPERACIONESMEMORIA

#include "utils/utils.h"

extern bool desalojada;
extern uint32_t PID;
extern uint32_t TAM_MAX_SEGMENTO;
extern pthread_mutex_t mutex_lista_memoria;
extern t_list* lista_de_segmentos;
extern t_list* lista_de_memory_sticks; 
extern uint32_t NUM_SEGMENTO_COMPARACION;

typedef struct {
    uint32_t direccion_fisica;
    bool hubo_segfault;
}segfaultcheck;

void segfault(char* str);

segfaultcheck* mmu(uint32_t dir_logica, uint32_t bytes);

bool encontrar_segmento(void* elem);

void desalojar_cpu();

t_memory_stick* buscar_memory_stick(uint32_t dir_fisica_global);

void* leer_de_memoria(uint32_t base_global, uint32_t tamanio);

void escribir_en_memoria(uint32_t base_destino, void* datos, uint32_t tamanio);

#endif
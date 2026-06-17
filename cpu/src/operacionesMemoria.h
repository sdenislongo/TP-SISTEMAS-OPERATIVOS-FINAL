#ifndef OPERACIONESMEMORIA
#define OPERACIONESMEMORIA

#include "utils/utils.h"

extern bool desalojada;
extern uint32_t PID;
extern uint32_t TAM_MAX_SEGMENTO;
extern pthread_mutex_t mutex_lista_memoria;
extern t_list* lista_de_segmentos;
extern t_list* lista_de_memory_sticks; 

typedef struct {
    uint32_t direccion_fisica;
    bool hubo_segfault;
} segfaultcheck;

#endif
#ifndef KERNELMEMORY_H
#define KERNELMEMORY_H

#include <utils/utils.h>

t_log* logger;
char*   path_pseudocodigos;
int     instruction_delay_ms;

t_list*         lista_procesos;
pthread_mutex_t mutex_procesos;


typedef struct {
    uint32_t          PID;
    t_registros registros;
    t_list*       tabla_segmentos;  // lista de t_segmento
    t_list*       instrucciones;    // lista de strings (char*)
} t_proceso_km;

typedef struct {
    uint32_t id_segmento;
    uint32_t base;
    uint32_t limite;
} t_segmento;


void* atender_cliente(void* arg);
void  atender_kernel_scheduler(int socket_cliente);
void  atender_cpu(int socket_cliente, int32_t id_cpu);
void  atender_memory_stick(int socket_cliente);
void  atender_swap(int socket_cliente);


#endif
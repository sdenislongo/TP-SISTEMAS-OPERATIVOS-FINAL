#ifndef KERNELMEMORY_H
#define KERNELMEMORY_H

#include <utils/utils.h>

t_log* logger;
char*   path_pseudocodigos;
int     instruction_delay_ms;

// Memoria global
uint32_t memoria_total;
uint32_t memoria_libre_total;
uint32_t proxima_base_global; //donde comienza el proximo stick cuando se conecta

// Procesos
t_list* lista_procesos;
pthread_mutex_t mutex_procesos;

// Memory sticks
t_list* lista_memory_sticks;
pthread_mutex_t mutex_memory_sticks;

// Huecos libres
t_list* tabla_huecos;
pthread_mutex_t mutex_huecos;

int socket_kernel_scheduler;
pthread_mutex_t mutex_socket_ks;


typedef struct {
    uint32_t          PID;
    t_registros registros;
    t_list*       tabla_segmentos;  // lista de t_segmento
    t_list*       instrucciones;    // lista de strings (char*)
} t_proceso_km;

typedef struct {
    uint32_t id_segmento;
    uint32_t base; // Dirección física global
    uint32_t limite;
} t_segmento;

typedef struct {
    int id;
    uint32_t base_global; // Inicio dentro de la memoria global
    uint32_t tamanio;
    char* ip;
    char* puerto;
    int socket;
} t_memory_stick;

// Hueco libre en memoria global
typedef struct {
    uint32_t base;
    uint32_t tamanio;
} t_hueco;


void* atender_cliente(void* arg);
void  atender_kernel_scheduler(int socket_cliente);
void  atender_cpu(int socket_cliente, int32_t id_cpu);
void  atender_memory_stick(int socket_cliente);
void  atender_swap(int socket_cliente);


#endif
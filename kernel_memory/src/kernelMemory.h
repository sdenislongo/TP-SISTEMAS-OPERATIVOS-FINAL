#ifndef KERNELMEMORY_H
#define KERNELMEMORY_H

#include <utils/utils.h>

extern t_log* logger;
extern char*   path_pseudocodigos;
extern int     instruction_delay_ms;
extern uint32_t segment_max_size;
extern char*            log_level_str;

extern bool cpus_desalojadas;

// Memoria global
extern uint32_t memoria_total;
extern uint32_t memoria_libre_total;
extern uint32_t proxima_base_global; //donde comienza el proximo stick cuando se conecta

// Procesos
extern t_list* lista_procesos;
extern pthread_mutex_t mutex_procesos;

// Memory sticks
extern t_list* lista_memory_sticks;
extern pthread_mutex_t mutex_memory_sticks;     //TENGO QUE PONERLES EXTERN A ESTAS VARIABLES Y DECLARARLAS AFUERA DEL MAIN DE KERNELMEMORY.C? o ASI ESTA BIEN???

// Huecos libres
extern t_list* tabla_huecos;
extern pthread_mutex_t mutex_huecos;

extern int socket_kernel_scheduler;
extern pthread_mutex_t mutex_socket_ks;

extern pthread_mutex_t mutex_memoria; // protege memoria_libre_total y operaciones

extern pthread_mutex_t mutex_compactacion;
extern pthread_cond_t  cond_compactacion;
extern int             compaction_delay_ms;

extern char* allocation_strategy;
extern t_list*          lista_sockets_cpu;
extern pthread_mutex_t  mutex_sockets_cpu;


extern t_list*          tabla_swap;
extern pthread_mutex_t  mutex_swap;
extern int              socket_swap;
extern uint32_t         swap_block_size;
extern uint32_t         swap_total_size;
extern t_list*          lista_bloques_libres_swap; // lista de uint32_t*
extern pthread_mutex_t  mutex_bloques_swap;
extern pthread_mutex_t mutex_socket_swap;

typedef struct {
    uint32_t          PID;
    t_registros registros;
    t_list*       tabla_segmentos;  // lista de t_segmento
    t_list*       instrucciones;    // lista de strings (char*)
} t_proceso_km;

typedef struct {
    uint32_t pid;
    uint32_t id_segmento;
    uint32_t tamanio;
    t_list*  bloques; // lista de uint32_t*
} t_segmento_swap;


// Hueco libre en memoria global
typedef struct {
    uint32_t base;
    uint32_t tamanio;
} t_hueco;


void* atender_cliente(void* socket_recibido);
void  atender_kernel_scheduler(int socket_cliente);
void  atender_cpu(int socket_cliente, int32_t id_cpu);
void  atender_memory_stick(int socket_cliente, uint32_t tamanio, char* ip, char* puerto);
void  atender_swap(int socket_cliente);


#endif
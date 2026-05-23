#ifndef MAIN_H
#define MAIN_H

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
    uint32_t      id_segmento;
    uint32_t base;
    uint32_t limite;
} t_segmento;

// Prototipos
void* atender_cliente(void* arg);
void  atender_kernel_scheduler(int socket_cliente);
void  atender_cpu(int socket_cliente, int32_t id_cpu);
void  atender_memory_stick(int socket_cliente);
void  atender_swap(int socket_cliente);


// Operaciones
void op_crear_proceso(int socket_cliente, t_paquete* paquete);
void op_fetch_instruccion(int socket_cliente, t_paquete* paquete);
void op_pedir_contexto(int socket_cliente, t_paquete* paquete);
void op_guardar_contexto(int socket_cliente, t_paquete* paquete);
void op_leer_memoria(int socket_cliente, t_paquete* paquete);
void op_escribir_memoria(int socket_cliente, t_paquete* paquete);
void op_espacio_libre(int socket_cliente, t_paquete* paquete);
void op_mem_alloc(int socket_cliente, t_paquete* paquete);
void op_mem_free(int socket_cliente, t_paquete* paquete);
void op_finalizar_proceso(int socket_cliente, t_paquete* paquete);



// Helpers
t_proceso_km* buscar_proceso(uint32_t pid);
t_list*        cargar_instrucciones(const char* path);
void          liberar_proceso(t_proceso_km* p);
void          serializar_registros(t_paquete* paquete, t_registros* regs);
t_registros deserializar_registros(t_paquete* paquete, int* offset);


#endif
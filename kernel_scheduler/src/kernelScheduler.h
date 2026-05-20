#ifndef KS_H
#define KS_H

#include <utils/utils.h>

// Variables globales

extern t_log* logger;
extern uint32_t contador_procesos;

extern t_queue* cola_new;
extern t_queue* cola_ready; // Utilizo cola, ya que solo usare FIFO y RR (FIFO con timer)
extern t_list* lista_exec; // Utilizo lista para saber cual es el que debo sacar segun la CPU
extern t_list* lista_block; // Utilizo una lista, para saber cual proceso termino de esperar su evento en la CPU


extern t_queue* cola_cpus_libres;
extern sem_t sem_cpus_libres; 
extern pthread_mutex_t mutex_cpus_libres;

void* atender_cliente(void* arg);
void atenderCPU();
void crear_proceso(char* archivo_de_instrucciones, uint32_t prioridad, int socket);
void pasar_new_ready();
void finalizar_proceso(int socket, char* motivo);

void agregar_cpu_libre(int socket_cpu);
t_pcb* buscar_proceso_en_cpu(int socket_cpu);

void atender_exit(int socket_cpu);
void atender_iniciar_proceso(char* path_instrucciones, uint32_t prioridad);
void atender_sleep(uint32_t milisegundos);
void atender_stdout(int socket, uint32_t tamanio_a_leer, char* direccion_logica);
void atender_stdin(int socket, uint32_t tamanio_a_leer, char* direccion_logica);
void atender_mem_alloc(uint32_t id_segmento, size_t tamanio);
void atender_mem_free(uint32_t id_segmento);
void atender_creacion_mutex(char* nombre_mutex);
void atender_lock_mutex(char* nombre_mutex);
void atender_unlock_mutex(char* nombre_mutex);

typedef enum{
    NEW,
    READY,
    EXEC,
    EXIT,
    BLOCK,
    SUSP_BLOCK,
    SUSP_READY
}estado_proceso;

typedef struct {
    uint32_t PID;
    uint16_t prioridad;
    estado_proceso estado;
    int socket_cpu; // Es -1 si no tiene
    char* path_proceso;
    size_t tamanio_path;
}t_pcb;


#endif
#ifndef MAIN_H
#define MAIN_H

#include <utils/utils.h>
#include <pthread.h>

// Variables globales

extern t_log* logger;
extern uint32_t contador_procesos;
extern t_queue* cola_new;
extern t_queue* cola_ready; // Utilizo cola, ya que solo usare FIFO y RR (FIFO con timer)
extern t_list* lista_exec; // Utilizo lista para saber cual es el que debo sacar segun la CPU
extern t_list* lista_block; // Utilizo una lista, para saber cual proceso termino de esperar su evento en la CPU

void* atender_cliente(void* arg);
void atenderCPU();
void crear_proceso(char* archivo_de_instrucciones, uint32_t prioridad, int socket);
void pasar_new_ready();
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
    uint32_t PC;
    char* path_proceso;
    size_t tamanio_path;
}t_pcb;


#endif
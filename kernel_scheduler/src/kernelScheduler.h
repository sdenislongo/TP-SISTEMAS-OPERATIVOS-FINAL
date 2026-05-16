#ifndef MAIN_H
#define MAIN_H

#include <utils/utils.h>
#include <pthread.h>

// Variables globales

extern t_log* logger;
extern uint32_t contador_procesos;
t_queue* cola_new;


void* atender_cliente(void* arg);
void atenderCPU();
void crear_proceso(char* archivo_de_instrucciones, uint16_t prioridad, int socket);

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
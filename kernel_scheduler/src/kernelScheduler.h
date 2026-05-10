#ifndef MAIN_H
#define MAIN_H

#include <utils/utils.h>
#include <pthread.h>

// Variables globales

extern t_log* logger;
extern uint32_t contador_procesos;


void* atender_cliente(void* arg);
typedef struct {
    uint32_t PID;
    uint16_t prioridad;
    estado_proceso estado;
    int socket_cpu; // Es -1 si no tiene
    uint32_t PC;
}t_pcb;

typedef enum{
    NEW,
    READY,
    EXEC,
    EXIT,
    BLOCK,
    SUSP_BLOCK,
    SUSP_READY
}estado_proceso;


#endif
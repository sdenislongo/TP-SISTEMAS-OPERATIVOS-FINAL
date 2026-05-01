#ifndef MAIN_H
#define MAIN_H

#include <utils/utils.h>
#include <pthread.h>

void* atender_cliente(void* arg);
t_log* logger;

typedef struct {
    uint32_t PID;
    t_pcb PCB;
    uint16_t prioridad;
    estado_proceso estado;
}t_proceso;

typedef struct{
    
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
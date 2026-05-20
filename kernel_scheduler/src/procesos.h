#ifndef PROCESOS_H
#define PROCESOS_H

#include <stdint.h>
#include <utils/utils.h>

typedef struct {
    uint32_t PID;           // Identificador asignado por KS
    uint16_t prioridad;     // Prioridad usada por el planificador
    estado_proceso estado;  // Estado actual del proceso
    int socket_cpu;         // CPU asignada,o es -1 si no tiene
    char* path_proceso;     // path del proceso 
    size_t tamanio_path;    // Tamaño del path del proceso
}t_pcb;

typedef enum {
    ESTADO_NEW,
    ESTADO_READY,
    ESTADO_EXEC,
    ESTADO_BLOCK,
    ESTADO_SUSP_BLOCK,
    ESTADO_SUSP_READY,
    ESTADO_EXIT
} estado_proceso;

bool crear_proceso(char* path_proceso, uint16_t prioridad);


#endif
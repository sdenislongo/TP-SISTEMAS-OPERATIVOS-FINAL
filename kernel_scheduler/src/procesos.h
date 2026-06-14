#ifndef PROCESOS_H
#define PROCESOS_H

#include <stdint.h>
#include "utils/utils.h"
#include "schedulerMain.h"
#include <stdlib.h>
#include <string.h>

typedef enum {
    ESTADO_NEW,
    ESTADO_READY,
    ESTADO_EXEC,
    ESTADO_BLOCK,
    ESTADO_SUSP_BLOCK,
    ESTADO_SUSP_READY,
    ESTADO_EXIT
} estado_proceso;

typedef struct {
    uint32_t PID;           // Identificador asignado por KS
    uint16_t prioridad_original; // Prioridad usada por el planificador
    uint16_t prioridad_actual; // Prioridad cambiada, por si hay herencia de prioridades
    estado_proceso estado;  // Estado actual del proceso
    int socket_cpu;         // CPU asignada,o es -1 si no tiene
    char* path_proceso;     // path del proceso 
    size_t tamanio_path;    // Tamaño del path del proceso
    pthread_mutex_t mutex_estado; // Mutex para proteger el acceso al estado del proceso
}t_pcb;

#include "planificador.h"

extern uint32_t contador_procesos;

t_pcb* crear_pcb(char* archivo_de_instrucciones, uint32_t prioridad);

void crear_proceso(char* archivo_de_instrucciones, uint32_t prioridad, int socket_KM);

void enviar_proceso_nuevo(t_pcb* proceso, int socket_KM);

void cambiar_estado(t_pcb* proceso, estado_proceso nuevo_estado);

char* estado_to_string(estado_proceso estado);

void destruir_pcb(t_pcb* proceso);

t_pcb* buscar_PCB_ejecutando_en_cpu(int socket_cpu);

void finalizar_proceso(int socket, char* motivo);



#endif
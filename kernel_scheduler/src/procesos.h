#ifndef PROCESOS_H
#define PROCESOS_H


#include "utils/utils.h"
#include "estructuras.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>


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
#ifndef PROCESOS_H
#define PROCESOS_H

#include "utils/utils.h"
#include "estructuras.h"
#include <stdint.h>

// ------------------ Variables globales -----------------------

// Declaración de la variable global.
// La definición real tiene que estar en UN solo .c.
extern uint32_t contador_procesos;

// ------------------ Funciones -----------------------

t_pcb* crear_pcb(char* archivo_de_instrucciones, uint32_t prioridad);

void crear_proceso(char* archivo_de_instrucciones, uint32_t prioridad, int socket_KM);

bool enviar_proceso_nuevo(t_pcb* proceso, int socket_KM);

//----------------Estados-----------------------

void cambiar_estado(t_pcb* proceso, estado_proceso nuevo_estado);

char* estado_to_string(estado_proceso estado);

void destruir_pcb(t_pcb* proceso);

t_pcb* buscar_pcb_por_socket_cpu(int socket_cpu);

void finalizar_proceso(int socket_cpu, char* motivo);

void* obtener_prioridad_mayor(void* a, void* b);

char* estado_a_texto(estado_proceso estado);

#endif
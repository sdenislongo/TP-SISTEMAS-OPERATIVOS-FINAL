#ifndef CORTO_PLAZO_H
#define CORTO_PLAZO_H

#include "utils/utils.h"
#include "estructuras.h"

//-----------------PLanificador corto plazo-----------------
void* planificador_corto_plazo(void* arg);

bool planificar_FIFO(int socket_cpu, uint16_t prioridad, bool liberar_cpu);

bool planificar_RR(int socket_cpu, uint16_t prioridad, bool liberar_cpu);

int planificar_CMN(char** lista_algoritmos_CMN, int socket_cpu);

//-----------------Round Robin-----------------
void iniciar_quantum_rr(t_pcb* proceso);

void* controlar_quantum_rr(void* arg);

void enviar_interrupcion_fin_quantum(uint32_t pid, int socket_cpu);

bool proceso_sigue_en_exec(uint32_t pid, int socket_cpu);

//----------------- Desalojo -----------------
void desalojar_toda_cpu(t_pcb* proceso_solicitante);

void intentar_desalojo_por_prioridad(t_pcb* proceso_nuevo);

bool realizar_desalojo_por_prioridad_cola(int socket_cpu);

int buscar_cpu_victima(t_pcb* proceso_nuevo);

#endif // CORTO_PLAZO_H

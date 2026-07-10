#ifndef CORTO_PLAZO_H
#define CORTO_PLAZO_H

#include "utils/utils.h"
#include "estructuras.h"

//-----------------PLanificador corto plazo-----------------
void* planificador_corto_plazo(void* arg);

bool planificar_FIFO(int socket_cpu, uint16_t prioridad);

bool planificar_RR(int socket_cpu, uint16_t prioridad);

int planificar_CMN(int socket_cpu);

//-----------------Round Robin-----------------
void iniciar_quantum_rr(t_pcb* proceso);

void* controlar_quantum_rr(void* arg);

void enviar_interrupcion_fin_quantum(uint32_t pid, int socket_cpu);

bool proceso_sigue_en_exec(uint32_t pid, int socket_cpu);

//----------------- Desalojo -----------------
void desalojar_toda_cpu();

#endif // CORTO_PLAZO_H

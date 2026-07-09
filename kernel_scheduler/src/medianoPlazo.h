#ifndef MEDIANO_PLAZO_H
#define MEDIANO_PLAZO_H

#include "planificador.h"
#include "schedulerMain.h"

extern t_list* lista_susp_ready;
extern t_list* lista_susp_block;
extern pthread_mutex_t mutex_suspension;

void iniciar_hilo_mediano_plazo(void);
void iniciar_hilo_suspension_bloqueo(t_pcb* proceso);
void finalizar_bloqueo_proceso(t_pcb* proceso);
void intentar_desuspender_suspendidos(void);
void desalojar_cpus_para_compactacion(void);

#endif
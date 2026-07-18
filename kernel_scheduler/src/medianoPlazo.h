#ifndef MEDIANO_PLAZO_H
#define MEDIANO_PLAZO_H

#include "planificador.h"
#include "schedulerMain.h"

void iniciar_hilo_mediano_plazo(void);
void iniciar_hilo_suspension_bloqueo(t_pcb* proceso);
void avisar_nueva_memoria(void);
estado_proceso finalizar_bloqueo_proceso(t_pcb* proceso);
void intentar_desuspender_suspendidos(void);
bool suspender_bloqueados_para_liberar_memoria(void);
uint64_t obtener_tiempo_actual_ms(void);

#endif

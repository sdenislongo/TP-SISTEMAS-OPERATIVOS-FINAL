#ifndef MUTEX_H
#define MUTEX_H

#include "utils/utils.h"
#include "procesos.h"

extern t_list* lista_pseudo_mutex;
extern pthread_mutex_t mutex_lista_pseudo_mutex;

t_pcb* signal_pseudo_mutex(pseudo_mutex_t* mutex);
bool wait_pseudo_mutex(pseudo_mutex_t* mutex, t_pcb* proceso);
pseudo_mutex_t* buscar_mutex(char* nombre_mutex);
t_list* lista_filtrada_con_mutex_con_mi_proceso(t_list* lista_mutex, t_pcb* proceso);
void liberar_recursos_mutex(t_pcb* proceso);

#endif
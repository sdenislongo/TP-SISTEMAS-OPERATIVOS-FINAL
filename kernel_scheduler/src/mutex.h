#ifndef MUTEX_H
#define MUTEX_H

#include "utils/utils.h"
#include "procesos.h"

extern t_list* lista_pseudo_mutex;
extern pthread_mutex_t mutex_lista_pseudo_mutex;

typedef struct{
    char* nombre;
    int valor;
    t_queue* cola;
    t_pcb* proceso_act;
}pseudo_mutex_t;

void signal_pseudo_mutex(pseudo_mutex_t* mutex, t_pcb* proceso);
void wait_pseudo_mutex(pseudo_mutex_t* mutex, t_pcb* proceso);

#endif
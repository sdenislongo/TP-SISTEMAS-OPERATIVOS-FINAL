#include "mutex.h"
#include "estructuras.h"
#include "planificador.h"

bool wait_pseudo_mutex(pseudo_mutex_t* mutex, t_pcb* proceso){
    mutex->valor--;
    if(mutex->valor < 0){
        queue_push(mutex->cola, proceso);
        return true;
    }
    else{
        mutex->proceso_act = proceso;
        return false;
    }
}

t_pcb* signal_pseudo_mutex(pseudo_mutex_t* mutex){
    t_pcb* proceso = NULL;
    mutex->valor++;
    if(mutex->valor <= 0 && !queue_is_empty(mutex->cola)){
        proceso = queue_pop(mutex->cola);
        mutex->proceso_act = proceso;
    }
    else {
        mutex->proceso_act = NULL; 
    }
    return proceso;
}

pseudo_mutex_t* buscar_mutex(char* nombre_mutex){
    for(int i = 0; i < 	list_size(lista_pseudo_mutex); i++){
        pseudo_mutex_t* mutexSig = list_get(lista_pseudo_mutex,i);
        if(strcmp(nombre_mutex, mutexSig->nombre)==0) return mutexSig;
    }
    return NULL;
}
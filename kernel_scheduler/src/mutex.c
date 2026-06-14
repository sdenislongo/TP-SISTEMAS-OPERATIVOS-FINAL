#include "mutex.h"
#include "estructuras.h"

bool wait_pseudo_mutex(pseudo_mutex_t* mutex, t_pcb* proceso){
    mutex->valor--;
    if(mutex->valor < 0){
        queue_push(mutex->cola, proceso);
        // bloquear_proceso(proceso); SE BLOQUEA EL PROCESO (FALTA ESTO PENDEJO)
        // chequearPrioridad(proceso); SE CHEQUEA SI HAY INVERSION DE PRIORIDADES (POR OBVIAMENTE FALTABA)
        return true;
    }
    else{
        mutex->proceso_act = proceso;
        return false;
    }
}

void signal_pseudo_mutex(pseudo_mutex_t* mutex){
    mutex->valor++;
    if(mutex->valor <= 0 && !queue_is_empty(mutex->cola)){
        t_pcb* proceso = queue_pop(mutex->cola);
        mutex->proceso_act = proceso;
        // desbloquear_proceso(proceso);  SE DESBLOQUEA EL PROCESO (FALTA HACER)
    }
    return;
}

pseudo_mutex_t* buscar_mutex(char* nombre_mutex){
    for(int i = 0; i < 	list_size(lista_pseudo_mutex); i++){
        pseudo_mutex_t* mutexSig = list_get(lista_pseudo_mutex,i);
        if(strcmp(nombre_mutex, mutexSig->nombre)==0) return mutexSig;
    }
    return NULL;
}
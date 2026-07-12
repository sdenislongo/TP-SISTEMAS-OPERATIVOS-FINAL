#include "mutex.h"
#include "estructuras.h"
#include "planificador.h"

bool wait_pseudo_mutex(pseudo_mutex_t* mutex, t_pcb* proceso){
    mutex->valor--;
    if(mutex->valor < 0){
        list_add(mutex->lista, proceso);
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
    // Si valor <= 0, significa que había al menos un proceso bloqueado esperando
    if(mutex->valor <= 0 && !list_is_empty(mutex->lista)){
        
        // Removemos el primer elemento de la lista y lo retornamos
        proceso = list_remove(mutex->lista, 0);

        // Lo asignamos como el proceso actual del mutex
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

t_list* lista_filtrada_con_mutex_con_mi_proceso(t_list* lista_mutex, t_pcb* proceso){
    t_list* lista_filtrada = list_create();
    int i = 0;
    while(i<list_size(lista_mutex)){
        pseudo_mutex_t* mutex_actual = (pseudo_mutex_t*) list_get(lista_mutex, i);
        if(mutex_actual->proceso_act == proceso){
            list_add(lista_filtrada, mutex_actual);
        }
        i++;
    }
    
    return lista_filtrada;
}
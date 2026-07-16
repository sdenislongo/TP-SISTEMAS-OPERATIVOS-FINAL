#include "mutex.h"
#include "estructuras.h"
#include "planificador.h"
#include "schedulerMain.h"   
#include "medianoPlazo.h"
#include "atencion_cpu.h"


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


void liberar_recursos_mutex(t_pcb* proceso){ // Funcion para liberar mutex en un proceso

    t_list* desbloqueados = list_create(); //Aca van a estar todos los mutex que van a ser desbloqueados

    pthread_mutex_lock(&mutex_lista_pseudo_mutex);

    for(int i = 0 ; i < list_size(lista_pseudo_mutex) ; i++){
        pseudo_mutex_t* mutex = list_get(lista_pseudo_mutex, i);
        
        // Si el proceso estaba esperando por un mutex
        if(list_remove_element(mutex->lista, proceso)) mutex->valor++;

        // Si el proceso era duenio de un mutex
        if(mutex->proceso_act == proceso){
            t_pcb* proceso_desbloqueado = signal_pseudo_mutex(mutex);
            if(proceso_desbloqueado != NULL){
                log_info(logger, "## (%u) Toma el Mutex %s", proceso_desbloqueado->PID, mutex->nombre);
                setear_herencia_de_prioridades(mutex, proceso_desbloqueado);
                list_add(desbloqueados, proceso_desbloqueado);
            }
        }
    }

    pthread_mutex_unlock(&mutex_lista_pseudo_mutex);

    // Los procesos siguientes en la cola del mutex, son desbloqueados
    for(int i = 0; i < list_size(desbloqueados); i++){
        finalizar_bloqueo_proceso((t_pcb*) list_get(desbloqueados, i));
    }
    list_destroy(desbloqueados);
}

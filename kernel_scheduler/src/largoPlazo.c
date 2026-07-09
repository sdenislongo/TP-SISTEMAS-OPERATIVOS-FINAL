#include "largoPlazo.h"
#include "planificador.h"
#include "procesos.h"
#include "schedulerMain.h"

void* planificador_largo_plazo(void* arg)
{
    while (1) {
        log_debug(logger, "Planificador largo plazo esperando procesos en NEW");
        
        //semafaro para indicar que hay un proceso en new para planificar
        sem_wait(&sem_new);

        //semaforo para controlar el acceso a la cola de new
        pthread_mutex_lock(&mutex_new);
        //obtenemos el proceso de la cola de new
        t_pcb* proceso = queue_pop(cola_new);
        pthread_mutex_unlock(&mutex_new);

        if (proceso == NULL) {
            log_warning(logger, "sem_new despertó, pero cola_new estaba vacía");
            continue;
        }
        
        log_debug(logger, "Planificador largo plazo tomó PID %u de cola NEW", proceso->PID);

        /* PROBLEMON, ACA SOLO PUEDE PASAR A READY CUANDO SE QUE MEMORIA LO CREO,
         EN LAS PRUEBAS MEMORIA NO PUEDE GUARDARLE MEMORIA Y KERNEL_SCHEDULER NO SABE ESO */

        //cambiar el estado del proceso a ready
        cambiar_estado(proceso, ESTADO_READY);

        //lo agregamos a la cola de ready
        agregar_ready(proceso);

        log_debug(logger, "PID %u agregado a READY por planificador largo plazo", proceso->PID);
    }
    return NULL;
}
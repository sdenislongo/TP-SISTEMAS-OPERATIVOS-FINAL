#include "kernelScheduler.h"

    cola_new = queue_create();
    cola_ready = queue_create();
    lista_block = list_create();
    lista_exec = list_create();

void agregar_new(t_pcb* proceso)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede agregar a NEW un proceso NULL");
        return;
    }

    pthread_mutex_lock(&mutex_new);

    queue_push(cola_new, proceso);

    log_debug(logger, "PID %u agregado a cola NEW - Tamaño cola NEW: %d",proceso->PID,queue_size(cola_new));

    pthread_mutex_unlock(&mutex_new);

    sem_post(&sem_new);
}

void* planificador_largo_plazo(void* arg)
{
    while (1) {
        sem_wait(&sem_new);

        pthread_mutex_lock(&mutex_new);
        t_pcb* proceso = queue_pop(cola_new);
        pthread_mutex_unlock(&mutex_new);

        if (proceso == NULL) {
            log_warning(logger, "sem_new despertó, pero cola_new estaba vacía");
            continue;
        }

        cambiar_estado(proceso, ESTADO_READY);

        agregar_ready(proceso);
    }

    return NULL;
}

agregar_ready(t_pcb* proceso)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede agregar a READY un proceso NULL");
        return;
    }

    pthread_mutex_lock(&mutex_ready);

    queue_push(cola_ready, proceso);

    log_debug(logger, "PID %u agregado a cola READY - Tamaño cola READY: %d",proceso->PID,queue_size(cola_ready));

    pthread_mutex_unlock(&mutex_ready);

    sem_post(&sem_ready);
}

void pasar_new_ready(){
    t_pcb* proceso = queue_pop(cola_new);
    
    proceso->estado = READY;

    log_info(logger, "## (%d) Pasa del estado NEW al estado READY");
    queue_push(cola_ready, proceso);
}

void ejecutar_proceso(int socket_cpu_donde_ejecuta){
    t_pcb* proceso = queue_pop(cola_ready);

    t_paquete* paquete = crear_paquete(EXEC_PROCESO);

    agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));
    enviar_paquete(paquete, socket_cpu_donde_ejecuta);
    eliminar_paquete(paquete);
    list_add(lista_exec, proceso);

    log_info(logger, "## (%d) Pasa del estado READY al estado EXEC", proceso->PID);
    proceso->estado = EXEC;
    proceso->socket_cpu = socket_cpu_donde_ejecuta; // Se le asigna el socket donde esta ejecutando el proceso

}

pasar_exec_block(int socket_cpu){ // FALTA TERMINAR ESTO --------------------------------------------------------------
    t_pcb* proceso_a_bloquear = buscar_PCB_ejecutando_en_cpu(socket_cpu);
    list_remove_element(lista_exec, proceso_a_bloquear);

    log_info(logger, "## (%d) Pasa del estado EXEC al estado BLOCK", proceso->PID);
    proceso_a_bloquear->estado = BLOCK;
    proceso_a_bloquear->socket_cpu = -1;
    
    list_add(lista_block, proceso_a_bloquear);
}



// Funciones auxiliares para otras --------------------------------------------------------

void enviar_proceso_nuevo(t_pcb* proceso, int socket_kernel_memory){ // Esto se llama en la funcion de crear proceso
    t_paquete* paquete = crear_paquete(CREAR_PROCESO);
    agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));
    agregar_a_paquete(paquete, proceso->path_proceso, proceso->tamanio_path);
    enviar_paquete(paquete, socket_kernel_memory);
    eliminar_paquete(paquete);
}









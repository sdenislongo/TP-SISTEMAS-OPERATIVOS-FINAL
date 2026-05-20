#include "kernelScheduler.h"

// Funciones para procesos (planificadores) -------------------------------------------------

void crear_proceso(char* archivo_de_instrucciones, uint32_t prioridad, int socket){
    t_pcb* proceso = malloc(sizeof(t_pcb));

    proceso->PID = contador_procesos++;
    proceso->prioridad = prioridad;
    proceso->estado = NEW;
    proceso->socket_cpu = -1;
    proceso->path_proceso =  strdup(archivo_de_instrucciones);
    proceso->tamanio_path = strlen(archivo_de_instrucciones)+1;
    
    enviar_proceso_nuevo(proceso, socket);

    queue_push(cola_new, proceso);
    log_info(logger, "## (%u) Se crea el proceso - Estado: NEW", proceso->PID);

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
    proceso->socket_cpu = socket; // Se le asigna el socket donde esta ejecutando el proceso

}

void finalizar_proceso(int socket, char* motivo){
    t_pcb* proceso = buscar_proceso_en_cpu(socket);
    list_remove_element(lista_exec, proceso);

    t_paquete* paquete = crear_paquete(FINALIZAR_PROCESO);
    agregar_a_paquete(paquete, &(proceso->PID), sizeof(uint32_t));
    enviar_paquete(paquete, socket);

    proceso->estado = EXIT;

    log_info(logger, "## (%d) finalizó su ejecución con motivo de %s", proceso->PID, motivo);

    free(proceso->path_proceso);
    free(proceso);
}

t_pcb* buscar_proceso_en_cpu(int socket_cpu){
    for(int i = 0; i < 	list_size(lista_exec); i++){
        t_pcb* proceso = list_get(lista_exec,i);
        if(proceso->socket_cpu == socket_cpu){
            return proceso;
        }
    }
    return NULL;
}


// Funciones auxiliares para otras --------------------------------------------------------

void enviar_proceso_nuevo(t_pcb* proceso, int socket_kernel_memory){ // Esto se llama en la funcion de crear proceso
    t_paquete* paquete = crear_paquete(CREAR_PROCESO);
    agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));
    agregar_a_paquete(paquete, proceso->path_proceso, proceso->tamanio_path);
    enviar_paquete(paquete, socket_kernel_memory);
    eliminar_paquete(paquete);
}









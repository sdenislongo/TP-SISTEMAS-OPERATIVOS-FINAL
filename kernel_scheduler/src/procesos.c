#include "procesos.h"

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
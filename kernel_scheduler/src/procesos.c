#include "procesos.h"
#include "schedulerMain.h"

//creamos el PCB 
t_pcb* crear_pcb(char* archivo_de_instrucciones, uint32_t prioridad)
{
    t_pcb* nuevoPCB = malloc(sizeof(t_pcb));

    if (nuevoPCB == NULL) {
        log_error(logger, "No se pudo reservar memoria para el PCB");
        return NULL;
    }

    nuevoPCB->PID = contador_nuevoPCBs++;
    nuevoPCB->prioridad = prioridad;
    nuevoPCB->estado = ESTADO_NEW;
    nuevoPCB->socket_cpu = -1;
    nuevoPCB->path_proceso = strdup(archivo_de_instrucciones);
    nuevoPCB->tamanio_path = strlen(archivo_de_instrucciones) + 1;

    if (nuevoPCB -> path_proceso == NULL) {
        log_error(logger, "No se pudo copiar el path del proceso");
        free(nuevoPCB);
        return NULL;
    }

    return nuevoPCB;
}

//para crear el proceso llamando al PCB y enviarlo a KM
void crear_proceso(char* archivo_de_instrucciones, uint32_t prioridad, int socket_KM)
{    
    t_pcb* proceso = crear_pcb(archivo_de_instrucciones, prioridad);

    if (proceso == NULL) {
        return;
    }
    
    //enviamos el proceso a KM para que lo cree allá y le asigne el PID 
    enviar_proceso_nuevo(proceso, socket_KM);

    //envio el proceso al final de la cola de new
    agregar_new(proceso);

    log_info(logger, "## (%u) Se crea el proceso - Estado: NEW", proceso->PID);

}

//Funcion enviar proceso a KM 
void enviar_proceso_nuevo(t_pcb* proceso, int socket_KM)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede enviar proceso nuevo a KM: PCB NULL");
        return;
    }

    t_paquete* paquete = crear_paquete(CREAR_PROCESO);

    agregar_a_paquete(paquete, &(proceso->PID), sizeof(uint32_t));
    log_debug(logger, "PID agregado al paquete CREAR_PROCESO - PID: %u", proceso->PID);

    agregar_a_paquete(paquete, proceso->path_proceso, proceso->tamanio_path);
    log_debug(logger, "Path agregado al paquete CREAR_PROCESO - Path: %s - Tamaño: %zu", proceso->path_proceso, proceso->tamanio_path);

    enviar_paquete(paquete, socket_KM);
    log_debug( logger, "Paquete CREAR_PROCESO enviado a Kernel Memory - PID: %u",proceso->PID);

    //libera la memoria del paquete
    eliminar_paquete(paquete);
}

void finalizar_nuevoPCB(int socket, char* motivo){
    t_pcb* nuevoPCB = buscar_nuevoPCB_en_cpu(socket);
    list_remove_element(lista_exec, nuevoPCB);

    t_paquete* paquete = crear_paquete(FINALIZAR_NUEVO_PCB);
    agregar_a_paquete(paquete, &(nuevoPCB->PID), sizeof(uint32_t));
    enviar_paquete(paquete, socket);

    nuevoPCB->estado = EXIT;

    log_info(logger, "## (%d) finalizó su ejecución con motivo de %s", nuevoPCB->PID, motivo);

    free(nuevoPCB->path_nuevoPCB);
    free(nuevoPCB);
}

t_pcb* buscar_PCB_ejecutando_en_cpu(int socket_cpu){
    for(int i = 0; i < 	list_size(lista_exec); i++){
        t_pcb* nuevoPCB = list_get(lista_exec,i);
        if(nuevoPCB->socket_cpu == socket_cpu){
            return nuevoPCB;
        }
    }
    return NULL;
}
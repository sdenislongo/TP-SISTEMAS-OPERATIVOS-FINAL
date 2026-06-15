#include "procesos.h"
#include "schedulerMain.h"
#include "estructuras.h"
#include "planificador.h"

//para crear el proceso llamando al PCB y enviarlo a KM
void crear_proceso(char* archivo_de_instrucciones, uint32_t prioridad, int socket_KM)
{    
    
    t_pcb* proceso = crear_pcb(archivo_de_instrucciones, prioridad);

    if (proceso == NULL) {
        return;
    }
    
    // Enviamos PID + path a KM para que cree el contexto del proceso
    enviar_proceso_nuevo(proceso, socket_KM);

    //envio el proceso al final de la cola de new
    agregar_new(proceso);

    log_info(logger, "## (%u) Se crea el proceso - Estado: NEW", proceso->PID);

}

//creamos el PCB 
t_pcb* crear_pcb(char* archivo_de_instrucciones, uint32_t prioridad)
{
    //le asignamos memoria al PCB
    t_pcb* nuevoPCB = malloc(sizeof(t_pcb));

    if (nuevoPCB == NULL) {
        log_error(logger, "No se pudo reservar memoria para el PCB");
        return NULL;
    }

    //asignamos los valores al PCB
    nuevoPCB->PID = contador_procesos++;
    nuevoPCB->prioridad_original = prioridad;
    nuevoPCB->prioridad_actual = prioridad;
    nuevoPCB->estado = ESTADO_NEW;
    nuevoPCB->socket_cpu = -1;
    nuevoPCB->path_proceso = strdup(archivo_de_instrucciones);
    nuevoPCB->tamanio_path = strlen(archivo_de_instrucciones) + 1;

    //pthread_mutex_init(&nuevoPCB->mutex_estado, NULL);

    if (nuevoPCB -> path_proceso == NULL) {
        log_error(logger, "No se pudo copiar el path del proceso");
        //pthread_mutex_destroy(&nuevoPCB->mutex_estado);
        free(nuevoPCB);
        return NULL;
    }

    return nuevoPCB;
}

//Cambiar el Estado del proceso 
void cambiar_estado(t_pcb* proceso, estado_proceso nuevo_estado)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede cambiar el estado de un proceso NULL");
        return;
    }

    //tomamos el estado anterior y luego cambiamos el estado del proceso al nuevo estado
    estado_proceso estado_anterior = proceso->estado;
    proceso->estado = nuevo_estado;

    log_info(logger,"## (%u) Pasa del estado %s al estado %s", proceso->PID, estado_to_string(estado_anterior), estado_to_string(nuevo_estado));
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

char* estado_to_string(estado_proceso estado)
{
    switch (estado) {
        case ESTADO_NEW:
            return "NEW";
        case ESTADO_READY:
            return "READY";
        case ESTADO_EXEC:
            return "EXEC";
        case ESTADO_BLOCK:
            return "BLOCK";
        case ESTADO_SUSP_BLOCK:
            return "SUSP. BLOCK";
        case ESTADO_SUSP_READY:
            return "SUSP. READY";
        case ESTADO_EXIT:
            return "EXIT";
        default:
            return "DESCONOCIDO";
    }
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


void finalizar_proceso(int socket, char* motivo){
    t_pcb* nuevoPCB = buscar_nuevoPCB_en_cpu(socket);
    list_remove_element(lista_exec, nuevoPCB);

    t_paquete* paquete = crear_paquete(FINALIZAR_PROCESO);
    agregar_a_paquete(paquete, &(nuevoPCB->PID), sizeof(uint32_t));
    enviar_paquete(paquete, socket);

    nuevoPCB->estado = EXIT;

    log_info(logger, "## (%d) finalizó su ejecución con motivo de %s", nuevoPCB->PID, motivo);

    free(nuevoPCB->path_nuevoPCB);
    free(nuevoPCB);
}

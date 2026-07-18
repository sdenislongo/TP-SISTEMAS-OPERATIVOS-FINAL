#include "procesos.h"
#include "schedulerMain.h"
#include "planificador.h"
#include "atencion_km.h"
#include "mutex.h"
#include "atencion_cpu.h"

uint32_t contador_procesos = 0;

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
    nuevoPCB->instante_suspendido_ms = 0; // se setea cuando pasa a SUSP. BLOCK
    nuevoPCB->bloqueo_seguro_para_suspension = false;
    nuevoPCB->path_proceso = strdup(archivo_de_instrucciones);

    //Flags administrativos
    nuevoPCB->desalojo_en_curso = false;
    nuevoPCB->desalojo_por_compactacion = false;
    nuevoPCB->requiere_replanificar = true;
    nuevoPCB->cpu_quieta = true;
    nuevoPCB->reencolar_al_frente = false;

    if (nuevoPCB -> path_proceso == NULL) {
        log_error(logger, "No se pudo copiar el path del proceso");
        //pthread_mutex_destroy(&nuevoPCB->mutex_estado);
        free(nuevoPCB);
        return NULL;
    }

    //asignamos el tamaño del path al PCB
    nuevoPCB->tamanio_path = strlen(nuevoPCB->path_proceso) + 1;
    
    pthread_mutex_init(&nuevoPCB->mutex_estado, NULL);

    return nuevoPCB;
}

//para crear el proceso llamando al PCB y enviarlo a KM
bool crear_proceso(char* archivo_de_instrucciones, uint32_t prioridad, int socket_KM)
{    
    
    t_pcb* proceso = crear_pcb(archivo_de_instrucciones, prioridad);

    if (proceso == NULL) {
        return false;
    }
    
    // Enviamos PID + path a KM para que cree el contexto del proceso
    if(!enviar_proceso_nuevo(proceso, socket_KM)){
        log_error(logger, "## (%u) No se ha podido crear el proceso, error en memoria", proceso->PID);
        destruir_pcb(proceso); // libera path, mutex de estado y el PCB (si no, se pierde esta memoria)
        return false;
    }

    // Envio el proceso al final de la cola de new
    agregar_new(proceso);
    log_info(logger, "## (%u) Se crea el proceso - Estado: NEW", proceso->PID);
    return true;

}

// Funcion enviar proceso a KM 
bool enviar_proceso_nuevo(t_pcb* proceso, int socket_KM)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede enviar proceso nuevo a KM: PCB NULL");
        return false;
    }

    t_paquete* paquete = crear_paquete(CREAR_PROCESO);

    agregar_a_paquete(paquete, &(proceso->PID), sizeof(uint32_t));
    log_debug(logger, "PID agregado al paquete CREAR_PROCESO - PID: %u", proceso->PID);

    uint32_t len_path = strlen(proceso->path_proceso) + 1;
    agregar_a_paquete(paquete, &len_path, sizeof(uint32_t));          
    agregar_a_paquete(paquete, proceso->path_proceso, len_path);
    log_debug(logger, "Path agregado al paquete CREAR_PROCESO - Path: %s - Tamaño: %zu", proceso->path_proceso, proceso->tamanio_path);

    // Se encarga el dispatcher
    t_paquete* respuesta_creacion = enviar_y_esperar_km(paquete);

    if (respuesta_creacion == NULL) {
        log_error(logger, "No se recibió respuesta de KM al crear el proceso");
        return false;
    }

    if(respuesta_creacion->codigo_operacion != MEMORIA_OK){
        log_error(logger, "No se ha podido crear el proceso");
        eliminar_paquete(respuesta_creacion);
        return false;
    }

    eliminar_paquete(respuesta_creacion);

    return true;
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

t_pcb* buscar_pcb_por_socket_cpu(int socket_cpu)
{
    pthread_mutex_lock(&mutex_exec);

    for (int i = 0; i < list_size(lista_exec); i++) {
        t_pcb* proceso = list_get(lista_exec, i);

        if (proceso->socket_cpu == socket_cpu) {
            pthread_mutex_unlock(&mutex_exec);
            return proceso;
        }
    }

    pthread_mutex_unlock(&mutex_exec);
    return NULL;
}

void finalizar_proceso(t_pcb* proceso, char* motivo){

    //Si no encontramos el proceso, no podemos finalizarlo, por lo que logueamos un error
    if (proceso == NULL) {
        log_error(logger, "No se puede finalizar un proceso NULL");
        return;
    }

    // Sacar el proceso del estado en el que esté
    switch(proceso->estado){
        case ESTADO_EXEC:{
            pthread_mutex_lock(&mutex_exec);
            list_remove_element(lista_exec, proceso);
            bool debia_ack = tomar_ack_compactacion_pendiente(proceso); // por si finaliza justo en una compactación
            pthread_mutex_unlock(&mutex_exec);
            if(debia_ack) sem_post(&sem_ack_compactacion);
            break;
        }
        case ESTADO_BLOCK:{
            pthread_mutex_lock(&mutex_block);
            list_remove_element(lista_block, proceso);
            pthread_mutex_unlock(&mutex_block);
            break;
        }
        case ESTADO_SUSP_BLOCK:{
            pthread_mutex_lock(&mutex_suspension);
            list_remove_element(lista_susp_block, proceso);
            pthread_mutex_unlock(&mutex_suspension);
            break;
        }
        case ESTADO_SUSP_READY:{
            pthread_mutex_lock(&mutex_suspension);
            list_remove_element(lista_susp_ready, proceso);
            pthread_mutex_unlock(&mutex_suspension);
            break;
        }
        default:
            // NEW y READY son colas (no listas) y no deberían llegar acá.
            log_debug(logger, "## (%d) finalizado desde un estado inesperado (%s)", proceso->PID, estado_to_string(proceso->estado));
            break;
    }

    //Liberamos todos los recursos q pedia el proceso
    liberar_recursos_mutex(proceso);
    //Enviamos a KM el mensaje de que el proceso finalizo para que libere los recursos asociados al proceso
    t_paquete* paquete = crear_paquete(FINALIZAR_PROCESO);
    //agregamos el PID del proceso al paquete para que KM sepa cual proceso finalizo
    agregar_a_paquete(paquete, &(proceso->PID), sizeof(uint32_t));

    //enviamos el paquete a KM para que libere los recursos del proceso
    t_paquete* respuesta = enviar_y_esperar_km(paquete);

    if (respuesta == NULL) {
        log_error(logger, "## (%d) - No hubo respuesta de KM al finalizar", proceso->PID);
        destruir_pcb(proceso);
        return;
    }

    if(respuesta->codigo_operacion == MEMORIA_OK){
        cambiar_estado(proceso, ESTADO_EXIT);
        log_info(logger, "## (%d) finalizó su ejecución con motivo de %s", proceso->PID, motivo);
    }
    else {
        log_error(logger, "## (%d) - KM no pudo eliminar el proceso", proceso->PID);
    }

    destruir_pcb(proceso); // libera path, mutex de estado y el PCB
    eliminar_paquete(respuesta);
    return;
}

void destruir_pcb(t_pcb* proceso)
{
    if (proceso == NULL) {
        return;
    }

    pthread_mutex_destroy(&proceso->mutex_estado);
    free(proceso->path_proceso);
    free(proceso);
}


void* obtener_prioridad_mayor(void* a, void* b){
    t_pcb* proceso_a = (t_pcb*) a;
    t_pcb* proceso_b = (t_pcb*) b;
    return proceso_a->prioridad_original >= proceso_b->prioridad_original ? proceso_b : proceso_a;
    // Retorna el primero si es verdad, retorna el segundo si es falso
}

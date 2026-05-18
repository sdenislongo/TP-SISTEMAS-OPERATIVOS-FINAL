#include "kernelScheduler.h"

t_log* logger;
uint32_t contador_procesos = 0;
t_queue* cola_new;
t_queue* cola_ready;

// Funciones para procesos (planificadores) -------------------------------------------------

void crear_proceso(char* archivo_de_instrucciones, uint32_t prioridad, int socket){
    t_pcb* proceso = malloc(sizeof(t_pcb));

    proceso->PID = contador_procesos++;
    proceso->prioridad = prioridad;
    proceso->estado = NEW;
    proceso->socket_cpu = -1;
    proceso->PC = 0;
    proceso->path_proceso =  strdup(archivo_de_instrucciones);
    proceso->tamanio_path = strlen(archivo_de_instrucciones)+1;
    
    enviar_proceso_nuevo(proceso, socket);

    queue_push(cola_new, proceso);
    log_info(logger, "## (%u) Se crea el proceso - Estado: NEW", proceso->PID);

}


/* Creo que esta funcion no sirve xD

char* recibir_path_archivo(int socket){
    t_paquete* paquete = recibir_paquete(socket);
    size_t tamanio;
    
    memcpy(&tamanio, paquete->buffer->stream + paquete->buffer->offset, sizeof(size_t));
    paquete->buffer->offset += sizeof(size_t);

    char* path = malloc(sizeof(char) * tamanio);

	memcpy(path,paquete->buffer->stream + paquete->buffer->offset, tamanio);
    paquete->buffer->offset += tamanio;

    free(paquete);

    return path;
}

*/ 

void pasar_new_ready(){
    t_pcb* proceso = queue_pop(cola_new);
    
    proceso->estado = READY;

    log_info(logger, "## (%d) Pasa del estado NEW al estado READY");
    queue_push(cola_ready, proceso);
}

void ejecutar_proceso(int socket){
    t_pcb* proceso = queue_pop(cola_ready);

    t_paquete* paquete = crear_paquete(EXEC_PROCESO);

    agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));
    enviar_paquete(paquete, socket);
    eliminar_paquete(paquete);
    list_add(lista_exec, proceso);

    log_info(logger, "## (%d) Pasa del estado READY al estado EXEC", proceso->PID);
    proceso->estado = EXEC;
    proceso->socket_cpu = socket; // Se le asigna el socket donde esta ejecutando el proceso

}

void bloquear_proceso(uint32_t tiempo_espera){
    
}


// Funciones auxiliares para otras --------------------------------------------------------

void enviar_proceso_nuevo(t_pcb* proceso, int socket){ // Esto se llama en la funcion de crear proceso
    t_paquete* paquete = crear_paquete(CREAR_PROCESO);
    agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));
    agregar_a_paquete(paquete, proceso->path_proceso, proceso->tamanio_path);
    enviar_paquete(paquete, socket);
    eliminar_paquete(paquete);
}




























void* atender_cliente(void* socket_recibido) {
    int socket_cliente = *(int*)socket_recibido;
    free(socket_recibido);
    
    int32_t tipo_modulo = handshake_servidor(socket_cliente);

    switch (tipo_modulo){
        case ID_IO:
            int32_t id_io;
            recv(socket_cliente, &id_io, sizeof(int32_t), MSG_WAITALL);
            log_info(logger, "## IO %d Conectado", id_io);
            atender_IO();
        case ID_CPU:
            int32_t id_cpu;
            recv(socket_cliente, &id_cpu, sizeof(int32_t), MSG_WAITALL);
            log_info(logger, "## CPU %d Conectada", id_cpu);
            atender_CPU();
        case -1:
            log_warning(logger, "Handshake inválido");
            close(socket_cliente);
            return NULL;

    }
    close(socket_cliente);
    return NULL;
}

void atender_CPU(){

}

void atender_IO(){

}



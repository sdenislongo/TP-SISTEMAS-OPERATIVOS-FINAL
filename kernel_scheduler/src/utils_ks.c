#include "kernelScheduler.h"

t_log* logger;
uint32_t contador_procesos = 0;
t_queue* cola_new = queue_create();



void crear_proceso(char* archivo_de_instrucciones, uint16_t prioridad, int socket){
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

char* recibir_path_archivo(int socket){
    t_paquete* paquete = recibir_paquete(socket);
    size_t tamanio;
    
    memcpy(&tamanio, paquete->buffer->stream + paquete->buffer->offset, sizeof(size_t));
    paquete->buffer->offset += sizeof(size_t);

    char* path = malloc(sizeof(char) * tamanio);str

	memcpy(path,paquete->buffer->stream + paquete->buffer->offset, tamanio);
    paquete->buffer->offset += tamanio;

    free(paquete);

    return path;
}

void enviar_proceso_nuevo(t_pcb* proceso, int socket){
    t_paquete* paquete = crear_paquete(CREAR_PROCESO);
    agregar_a_paquete(paquete, proceso->PID, sizeof(uint32_t));
    agregar_a_paquete(paquete, proceso->path_proceso, proceso->tamanio_path);
    enviar_paquete(paquete, socket);
}

void bloquear_proceso(uint32_t tiempo_espera){
    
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
        case ID_CPU:
            int32_t id_cpu;
            recv(socket_cliente, &id_cpu, sizeof(int32_t), MSG_WAITALL);
            log_info(logger, "## CPU %d Conectada", id_cpu);
            atenderCPU();
        case -1:
            log_warning(logger, "Handshake inválido");
            close(socket_cliente);
            return NULL;

    }
    close(socket_cliente);
    return NULL;
}

void atenderCPU();



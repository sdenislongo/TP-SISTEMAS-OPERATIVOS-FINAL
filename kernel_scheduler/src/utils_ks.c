#include "kernelScheduler.h"

t_log* logger;
uint32_t contador_procesos = 0;

void crear_proceso(char* archivo_de_instrucciones, uint16_t prioridad){
    t_pcb* proceso = malloc(sizeof(proceso));

    proceso->PID = contador_procesos++;
    proceso->prioridad = prioridad;
    proceso->estado = NEW;
    proceso->socket_cpu = -1;
    proceso->PC = 0;
}
































void* atender_cliente(void* socket_recibido) {
    int socket_cliente = *(int*)socket_recibido;
    free(socket_recibido);
    
    int32_t tipo_modulo = handshake_servidor(socket_cliente);
    
    if (tipo_modulo == -1) {
        log_warning(logger, "Handshake inválido");
        close(socket_cliente);
        return NULL;
    }

    if (tipo_modulo == ID_IO) {
        int32_t id_io;
        recv(socket_cliente, &id_io, sizeof(int32_t), MSG_WAITALL);
        log_info(logger, "## IO %d Conectado", id_io);
    } else if (tipo_modulo == ID_CPU) {
        int32_t id_cpu;
        recv(socket_cliente, &id_cpu, sizeof(int32_t), MSG_WAITALL);
        log_info(logger, "## CPU %d Conectada", id_cpu);
        }
        

    close(socket_cliente);
    return NULL;
}


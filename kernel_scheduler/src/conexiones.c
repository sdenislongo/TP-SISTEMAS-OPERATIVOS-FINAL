#include "kernelScheduler.h"
#include <utils/utils.h>
#include <pthread.h>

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
            atender_CPU(id_cpu, socket_cliente);
        case -1:
            log_warning(logger, "Handshake inválido");
            close(socket_cliente);
            return NULL;

    }
    close(socket_cliente);
    return NULL;
}

void atender_CPU(int32_t id_cpu, int socket_cpu){
    t_paquete* tipo_syscall = recibir_paquete(socket_cpu);
    while(1){
        switch (tipo_syscall){
            case EXIT:

            case -1:
                log_warning(logger, "CPU %d desconectada", id_cpu);
                return NULL;
    }
    
}

void atender_IO(){

}

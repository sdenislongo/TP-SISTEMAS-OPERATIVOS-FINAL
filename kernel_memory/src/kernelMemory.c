#include "kernelMemory.h"

int main(int argc, char* argv[]) {

    t_config* config = config_create(argv[1]);
    char* nivel_log = config_get_string_value(config, "LOG_LEVEL");
    logger = log_create("kernel_memory.log", "KERNEL_MEMORY", true, log_level_from_string(nivel_log) );

    char* puerto = config_get_string_value(config, "PUERTO");


    int socket_servidor = iniciar_servidor(puerto);

    while(1){
        int socket_cliente = esperar_cliente(socket_servidor);
        // Por cada cliente crear un hilo

        int* socket_puntero = malloc(sizeof(int));
        *socket_puntero = socket_cliente;

        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, (void*) socket_puntero);
        pthread_detach(hilo);
    }


    log_destroy(logger);
    config_destroy(config);

    return 0;
}


void* atender_cliente(void* socket_recibido) {
    int socket_cliente = *(int*)socket_recibido;
    free(socket_recibido);
    
    int32_t tipo_modulo = handshake_servidor(socket_cliente);

    if (tipo_modulo == ID_KERNEL_SCHEDULER) {
        log_info(logger, "## Kernel Scheduler Conectado - FD del socket: %d", socket_cliente);
    } else if (tipo_modulo == ID_CPU) {
        int32_t id_cpu;
        recv(socket_cliente, &id_cpu, sizeof(int32_t), MSG_WAITALL);
        log_info(logger, "## CPU %d Conectada", id_cpu);
    } else if (tipo_modulo == ID_MEMORY_STICK) {
        int32_t tamanio;
        recv(socket_cliente, &tamanio, sizeof(int32_t), MSG_WAITALL);
        log_info(logger, "## Memory Stick de %d bytes Conectada", tamanio);
    } else if (tipo_modulo == ID_SWAP) {
        log_info(logger, "## SWAP Conectado");
    }

    close(socket_cliente);
    return NULL;
}

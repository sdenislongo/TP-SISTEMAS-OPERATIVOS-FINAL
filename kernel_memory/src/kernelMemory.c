#include "kernelMemory.h"

int main(int argc, char* argv[]) {
    //saludar("kernel_memory");
    if (argc < 2) {
        printf("Uso: ./bin/kernel_memory [Archivo Config]\n");
        return EXIT_FAILURE;
    }

    //Iniciamos el logger
    logger = log_create("kernel_memory.log", "KERNEL_MEMORY", true, LOG_LEVEL_DEBUG);
      if (logger == NULL) {
        printf("No se pudo crear el logger\n");
        return EXIT_FAILURE;
    }

    t_config* config = config_create(argv[1]);
    if (config == NULL) {
        log_error(logger, "No se pudo leer el archivo de configuración");
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    char* puerto = config_get_string_value(config, "PUERTO");

    int socket_servidor = iniciar_servidor(puerto);
    if (socket_servidor == -1) {
        log_error(logger, "No se pudo iniciar el servidor del Kernel Scheduler");
       }

    log_info(logger, "Kernel Memory escuchando en puerto %s", puerto);

    while(1){
        int socket_cliente = esperar_cliente(socket_servidor);
        // Por cada cliente crear un hilo

        int* socket_puntero = malloc(sizeof(int));
        *socket_puntero = socket_cliente;

        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, (void*) socket_puntero);
        pthread_detach(hilo);
    }

    close(socket_servidor);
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

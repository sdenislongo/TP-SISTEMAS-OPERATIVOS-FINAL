#include <utils/utils.h>
#include <pthread.h>

int main(int argc, char* argv[]) {
    saludar("kernel_memory");

    //Iniciamos el logger
    logger = log_create("kernel_memory.log", "KERNEL_MEMORY", true, LOG_LEVEL_DEBUG);

    t_config* config = config_create("kernelMemory.config");
    char* puerto = config_get_string_value(config, "PUERTO");


    int socket_servidor = iniciar_servidor(puerto);

    while(1){
        int socket_cliente = esperar_cliente(socket_servidor);
        // Por cada cliente crear un hilo
        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, (void*) &socket_cliente);
        pthread_detach(hilo);
    }


    log_destroy(logger);
    config_destroy(config);

    return 0;
}

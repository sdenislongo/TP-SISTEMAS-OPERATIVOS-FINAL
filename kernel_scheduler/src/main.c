#include <main.h>

int main(int argc, char* argv[]) {
    t_config* config = config_create("kernelScheduler.config");
    char* nivel_log = config_get_string_value(config, "LOG_LEVEL");

   
    logger = log_create("kernel_scheduler.log", "KERNEL_SCHEDULER", true, log_level_from_string(nivel_log));

    char* puerto = config_get_string_value(config, "PUERTO_KERNEL_MEMORY");
    char* ip = config_get_string_value(config, "IP_KERNEL_MEMORY");
    char* puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");

    int socket_ks_cliente = iniciar_cliente(ip, puerto);
    if (socket_ks_cliente==-1){
        abort();
    }

    bool handshake_exito = handshake_cliente(socket_ks_cliente, ID_KERNEL_SCHEDULER);

    if (handshake_exito){
        log_info(logger, "Conexión y handshake exitoso");
    }
    else{
        log_info(logger, "No se ha podido establecer la conexión y el handshake");
    }


    int socket_servidor = iniciar_servidor(puerto_escucha);

    while(1){
        int socket_cliente = esperar_cliente(socket_servidor);
        // Por cada cliente crear un hilo

        int* socket_puntero = malloc(sizeof(int));
        *socket_puntero = socket_cliente;

        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, (void*) socket_puntero);
        pthread_detach(hilo);
    }

    close(socket_ks_cliente); //Cierro la conexion

    log_destroy(logger);
    config_destroy(config);
    //Destruyo logger y config
    return 0;
}


void* atender_cliente(void* socket_recibido) {
    int socket_cliente = *(int*)socket_recibido;
    free(socket_recibido);
    
    int32_t tipo_modulo = handshake_servidor(socket_cliente);
    recv(socket_cliente, &tipo_modulo, sizeof(int32_t), MSG_WAITALL);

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


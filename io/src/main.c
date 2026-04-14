#include <utils/utils.h>
t_log* logger;


int main(int argc, char* argv[]) {
    t_config* config = config_create("io.config");
    logger = log_create("io.log", "IO", true, LOG_LEVEL_INFO);

    char* puerto_kernel_memory = config_get_string_value(config, "PUERTO_KERNEL_MEMORY");
    char* ip_kernel_memory = config_get_string_value(config, "IP_KERNEL_MEMORY");

    int socket_io_cliente = iniciar_cliente(ip_kernel_memory, puerto_kernel_memory);
    if (socket_io_cliente==-1){
        abort();
    }

    bool handshake_exito = handshake_cliente(socket_io_cliente, IO);

    if (handshake_exito){
        log_info(logger, "Conexión y handshake exitoso");
    }
    else{
        log_info(logger, "No se ha podido establecer la conexión y el handshake");
    }

    close(socket_io_cliente); //Cierro la conexion

    log_destroy(logger);
    config_destroy(config);
    //Destruyo logger y config
    return 0;
}

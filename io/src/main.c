#include <utils/utils.h>

t_log* logger;

int main(int argc, char* argv[]) {
    t_config* config = config_create("io.config");
    
    char* nivel_log = config_get_string_value(config, "LOG_LEVEL");
    
    logger = log_create("io.log", "IO", true, log_level_from_string(nivel_log));

    char* puerto_k_s = config_get_string_value(config, "PUERTO_KERNEL_SCHEDULER");
    char* ip_k_s = config_get_string_value(config, "IP_KERNEL_SCHEDULER");

    int socket_io_cliente = iniciar_cliente(ip_k_s, puerto_k_s);
    if (socket_io_cliente==-1){
        abort();
    }

    bool handshake_exito = handshake_cliente(socket_io_cliente, ID_IO);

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

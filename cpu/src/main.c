#include <utils/utils.h>

t_log* logger;

int main(int argc, char* argv[]) {

    t_config* config_cpu = config_create("cpu.config");

    t_log* logger = log_create("cpu.log", "cpu", true, mapear_nivel_de_log(config_get_string_value(config_cpu, "LOG_LEVEL")));

    int conexion_kernel_memory = iniciar_cliente(config_get_string_value(config_cpu, "IP_KERNEL_MEMORY"), config_get_string_value(config_cpu, "PUERTO_KERNEL_MEMORY"));

    if (handshake_cliente(conexion_kernel_memory, ID_CPU) == true){
        log_info(logger, "Conexion con Kernel Memory exitosa");
    } else{
        log_error(logger, "Error de conexion con Kernel Memory");
    }

    int conexion_kernel_scheduler = iniciar_cliente(config_get_string_value(config_cpu, "IP_KERNEL_SCHEDULER"), config_get_string_value(config_cpu, "PUERTO_KERNEL_SCHEDULER"));

    if (handshake_cliente(conexion_kernel_scheduler, ID_CPU) == true){
        log_info(logger, "Conexion con Kernel Scheduler exitosa");
    } else{
        log_error(logger, "Error de conexion con Kernel Scheduler");
    }

    int conexion_memory_stick = iniciar_cliente(config_get_string_value(config_cpu, "IP_MEMORY_STICK"), config_get_string_value(config_cpu, "PUERTO_MEMORY_STICK"));

    if (handshake_cliente(conexion_kernel_scheduler, ID_CPU) == true){
        log_info(logger, "Conexion con Memory Stick exitosa");
    } else{
        log_error(logger, "Error de conexion con Memory Stick");
    }

    log_destroy(logger);
    config_destroy(config_cpu);

    close(conexion_kernel_memory);
    close(conexion_kernel_scheduler);
    close(conexion_memory_stick);

    return 0;
}

#include <registrosEInstrucciones.h>

t_log* logger;

t_registros* registros; 



int main(int argc, char* argv[]) {

    registros = calloc(1, sizeof(t_registros));


    int valor = 5;

    printf("%u", registros->AX);

    set((void*)&(registros->AX), (void*)&(valor), sizeof(registros->AX));

    printf("%u", registros->AX);


    return 0;


    t_config* config_cpu = iniciar_config(argv[1]);
    
    char logname[20];
    snprintf (logname, sizeof(logname), "cpu%s.log", argv[2]);

    logger = iniciar_logger(logname, "CPU", log_level_from_string(config_get_string_value(config_cpu, "LOG_LEVEL")));

    int32_t numero_cpu = atoi(argv[2]);

        int conexion_kernel_scheduler = iniciar_cliente(config_get_string_value(config_cpu, "IP_KERNEL_SCHEDULER"), config_get_string_value(config_cpu, "PUERTO_KERNEL_SCHEDULER"));

    if (handshake_cliente(conexion_kernel_scheduler, ID_CPU) == true){
        log_info(logger, "Conexion con Kernel Scheduler exitosa");
        send(conexion_kernel_scheduler, &numero_cpu, sizeof(int32_t), 0);
    } else{
        log_error(logger, "Error de conexion con Kernel Scheduler");
    }


    int conexion_kernel_memory = iniciar_cliente(config_get_string_value(config_cpu, "IP_KERNEL_MEMORY"), config_get_string_value(config_cpu, "PUERTO_KERNEL_MEMORY"));

    if (handshake_cliente(conexion_kernel_memory, ID_CPU) == true){
        log_info(logger, "Conexion con Kernel Memory exitosa");
        send(conexion_kernel_memory, &numero_cpu, sizeof(int32_t), 0);
    } else{
        log_error(logger, "Error de conexion con Kernel Memory");
    }

    int conexion_memory_stick = iniciar_cliente(config_get_string_value(config_cpu, "IP_MEMORY_STICK"), config_get_string_value(config_cpu, "PUERTO_MEMORY_STICK"));

    if (handshake_cliente(conexion_memory_stick, ID_CPU) == true){
        log_info(logger, "Conexion con Memory Stick exitosa");
        send(conexion_memory_stick, &numero_cpu, sizeof(int32_t), 0);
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

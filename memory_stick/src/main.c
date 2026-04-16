#include <utils/utils.h>

int main(int argc, char* argv[]) {
    // Validar argumentos
    if(argc < 3){
        fprintf(stderr, "Uso: %s [ARCHIVO_CONFIG] [TAMANIO]\n", argv[0]);
        return EXIT_FAILURE;
    }
    
    //cambiamos el segundo argumento a un numero entero para usarlo como tamanio de memoria
    int tamanio = atoi(argv[2]);

    //leemos el archivo de configuracion
    t_config* config = iniciar_config(argv[1]);

    //Lee el log level del config
    char* log_level_str = config_get_string_value(config, "LOG_LEVEL");
    t_log_level log_level = mapear_nivel_de_log(log_level_str);

    logger = iniciar_logger("memory_stick.log", log_level);

    log_info(logger, "Iniciando Memory Stick...");

    //Leemos los datos de conexion del config
    char* ip_kernel_memory = config_get_string_value(config, "IP_KERNEL_MEMORY");
    char* puerto_kernel_memory = config_get_string_value(config, "PUERTO_KERNEL_MEMORY");
    char* puerto = config_get_string_value(config, "PUERTO");

    //Validamos que venga un tamanio de memoria correcto 
    if(tamanio <= 0){
        log_error(logger, "El tamanio debe ser un numero mayor a 0 \n");
        return EXIT_FAILURE;
    }   

    // Reservar memoria
    void* memoria = malloc(tamanio);

    if (memoria == NULL) {
        log_error(logger, "No se pudo reservar memoria para el Memory Stick");
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    //Lo inicializamos con ceros
    memset(memoria, 0, tamanio);
    log_info(logger, "Memoria reservada correctamente. Tamanio: %d bytes", tamanio);

    //Se conecta con el kernel_memory
    int socket_kernel_memory = iniciar_cliente(ip_kernel_memory, puerto_kernel_memory);
    if (socket_kernel_memory == -1) {
        log_error(logger, "No se pudo conectar con Kernel Memory");
        free(memoria);
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    //handshake con kernel_memory diciendo que modulo es 
    if (!handshake_cliente(socket_kernel_memory, ID_MEMORY_STICK)) {
        log_error(logger, "Fallo handshake con Kernel Memory");
        liberar_conexion(socket_kernel_memory);
        free(memoria);
        return EXIT_FAILURE;
    }
    
    //log obligatorio 
    log_info(logger, "## Conectado a Kernel Memory");

    //creamos un paquete con el tamanio del memory stick y se lo enviamos a kernel_memory
    t_paquete* paquete_tamanio = crear_paquete(OP_TAMANIO_MEMORY_STICK);
    //guardas el valor de tamanio [4][1024] lo que ocupa
    agregar_a_paquete(paquete_tamanio, &tamanio, sizeof(int));
    //serializa el paquete y lo manda por el socket al kernel_memory
    enviar_paquete(paquete_tamanio, socket_kernel_memory);
    //libera el paquete
    eliminar_paquete(paquete_tamanio);

    log_info(logger, "Tamanio enviado a Kernel Memory");

    //ahora va a actuar como servidor para las cpus
    int socket_servidor = iniciar_servidor(puerto) ;

    log_info(logger, "Esperando conexiones de CPU...");

    //entra en un loop infinito esperando clientes (cpus) y atiende sus pedidos
    while (1) {
        int socket_cpu = esperar_cliente(socket_servidor);

        if (socket_cpu == -1) {
            log_error(logger, "Error aceptando conexion");
            continue;
        }

        pthread_t hilo_cpu;
        int* socket_hilo = malloc(sizeof(int));
        *socket_hilo = socket_cpu;

        pthread_create(&hilo_cpu, NULL, atender_cpu, socket_hilo);
        pthread_detach(hilo_cpu);
    }
    return 0;
}

void* atender_cpu(void* socket_recibido) {
    int socket_cpu = *(int*)socket_recibido;
    free(socket_recibido);

    int modulo = handshake_servidor(socket_cpu);

    switch (modulo) {
        case ID_CPU:
            log_info(logger, "## CPU Conectada");
            break;

        case -1:
            log_error(logger, "Fallo el handshake con CPU");
            break;

        default:
            log_warning(logger, "Conexion rechazada: no era CPU");
            break;
    }

    liberar_conexion(socket_cpu);
    return NULL;
}

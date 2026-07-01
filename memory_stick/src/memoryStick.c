#include "memoryStick.h"
#include "operaciones.h"

t_config* memory_config = NULL;
t_log* logger = NULL;

char* ip_kernel_memory = NULL;
char* puerto_kernel_memory = NULL;
char* puerto_memory_stick = NULL;
char* log_level_str = NULL;
char* ip_memory_stick = NULL;

void* memoria = NULL;
int tamanio_memoria = 0;
int memory_delay = 0;

pthread_mutex_t mutex_memoria;

int main(int argc, char* argv[]) {
    // Validar argumentos
    if(argc < 3){
        fprintf(stderr, "Uso: %s [ARCHIVO_CONFIG] [TAMANIO]\n", argv[0]);
        return EXIT_FAILURE;
    }
    
    //cambiamos el segundo argumento a un numero entero para usarlo como tamanio de memoria
    int tamanio = atoi(argv[2]);

    //Validamos que venga un tamanio de memoria correcto 
    if(tamanio <= 0){
        fprintf(stderr, "El tamanio debe ser un numero mayor a 0\n");
        return EXIT_FAILURE;
    }   

    // Inicializar configuración y logs
    inicializar_configuracion(argv[1]);
    inicializar_logs();
    
    log_info(logger, "Iniciando Memory Stick con tamanio: %d bytes", tamanio);

    // Reservar memoria e inicializar memory stick
    inicializar_memory_stick(tamanio);

    // Conectar a Kernel Memory
    int socket_kernel_memory = conectar_a_kernel_memory();

    // Enviar tamanio de memoria a Kernel Memory
    enviar_datos_memory_stick(socket_kernel_memory);

    // Dejo un hilo escuchando si Kernel Memory quiere leer o escribir memoria
    iniciar_hilo_kernel_memory(socket_kernel_memory);

    //iniciar servidor para CPUs
    iniciar_servidor_cpus();

    //Liberar recursos al finalizar
    liberar_conexion(socket_kernel_memory);
    liberar_memory_stick();
    
    return 0;
}

void* atender_cpu(void* socket_recibido) {
    int socket_cpu = *(int*)socket_recibido;
    free(socket_recibido);

    // Verifico que quien se conecto sea realmente una CPU
    int cpu = handshake_servidor(socket_cpu);

    if (cpu == -1) {
        log_error(logger, "Fallo el handshake con CPU");
        liberar_conexion(socket_cpu);
        return NULL;
    }

    if (cpu != ID_CPU) {
        log_warning(logger, "Conexion rechazada: no era CPU");
        liberar_conexion(socket_cpu);
        return NULL;
    }

    // Recibo el ID de la CPU para poder identificarla en logs
    int id_cpu;
    recv(socket_cpu, &id_cpu, sizeof(int), MSG_WAITALL);

    log_info(logger, "## CPU %d Conectada", id_cpu);

    // Armo un nombre simple para usar en los logs
    char* nombre_cliente = string_from_format("CPU %d", id_cpu);

    // A partir de aca, CPU se atiende igual que Kernel Memory:
    // escucho si quiere leer o escribir memoria
    escuchar_pedidos_memoria(socket_cpu, nombre_cliente);

    free(nombre_cliente);

    return NULL;
}

void* atender_kernel_memory(void* socket_recibido) {
    int socket_kernel_memory = *(int*)socket_recibido;
    free(socket_recibido);

    // Kernel Memory ya esta conectado.
    // Ahora escucho si me pide leer o escribir.
    escuchar_pedidos_memoria(socket_kernel_memory, "Kernel Memory");

    return NULL;
}

void iniciar_hilo_kernel_memory(int socket_kernel_memory) {
    pthread_t hilo_kernel_memory;

    // Reservo memoria para pasarle el socket al hilo
    int* socket_hilo_kernel_memory = malloc(sizeof(int));

    if (socket_hilo_kernel_memory == NULL) {
        log_error(logger, "No se pudo reservar memoria para atender Kernel Memory");

        liberar_conexion(socket_kernel_memory);
        liberar_memory_stick();

        exit(EXIT_FAILURE);
    }

    // Guardo el socket de Kernel Memory para que lo use el hilo
    *socket_hilo_kernel_memory = socket_kernel_memory;

    // Creo un hilo que va a escuchar si Kernel Memory pide leer o escribir
    pthread_create(&hilo_kernel_memory, NULL, atender_kernel_memory, socket_hilo_kernel_memory);

    // Lo separo para no tener que esperarlo con pthread_join
    pthread_detach(hilo_kernel_memory);
}

void escuchar_pedidos_memoria(int socket_cliente, char* nombre_cliente) {
    while (1) {
        t_paquete* paquete = recibir_paquete(socket_cliente);

        if (!paquete) {
            log_info(logger, "%s desconectado", nombre_cliente);
            return;
        }

        switch (paquete->codigo_operacion) {
            case LEER_MS:
                atender_lectura_memoria(socket_cliente, paquete);
                break;

            case ESCRIBIR_MS:
                atender_escritura_memoria(socket_cliente, paquete);
                break;

            case -1:
                log_info(logger, "%s desconectado", nombre_cliente);
                return;

            default:
                log_warning(logger, "Operacion desconocida de %s", nombre_cliente);
                break;
        }
        eliminar_paquete(paquete);
    }
}

void inicializar_configuracion(char* path_config) {
    memory_config = iniciar_config(path_config);

    if(!memory_config){ 
        printf("ERROR AL ABRIR EL ARCHIVO DE CONFIG\n");
        exit(EXIT_FAILURE);
    }

    //Lee el log level del config
    log_level_str = config_get_string_value(memory_config, "LOG_LEVEL");
    memory_delay = config_get_int_value(memory_config, "MEMORY_DELAY");

    //Leemos los datos de conexion del config
    ip_kernel_memory = config_get_string_value(memory_config, "IP_KERNEL_MEMORY");
    puerto_kernel_memory = config_get_string_value(memory_config, "PUERTO_KERNEL_MEMORY");
    puerto_memory_stick = config_get_string_value(memory_config, "PUERTO_MEMORY_STICK");
    ip_memory_stick = config_get_string_value(memory_config, "IP_MEMORY_STICK");

}

void inicializar_logs() {
    logger = iniciar_logger("memory_stick.log", "MEMORY_STICK", log_level_from_string(log_level_str));

    if (!logger) {
        printf("No se pudo crear el logger\n");
        exit(EXIT_FAILURE);
    }
}

//inicializar_memory_stick(tamanio);
void inicializar_memory_stick(int tamanio) {
    tamanio_memoria = tamanio;

    memoria = malloc(tamanio_memoria);

    if (memoria == NULL) {
        log_error(logger, "No se pudo reservar memoria para el Memory Stick");
        exit(EXIT_FAILURE);
    }

    memset(memoria, 0, tamanio_memoria);

    pthread_mutex_init(&mutex_memoria, NULL);

    log_info(logger, "Memoria reservada correctamente. Tamanio: %d bytes", tamanio_memoria);
}

int conectar_a_kernel_memory(void) {
    int socket_kernel_memory = iniciar_cliente(ip_kernel_memory, puerto_kernel_memory);

    if (socket_kernel_memory == -1) {
        log_error(logger, "No se pudo conectar con Kernel Memory");
        liberar_memory_stick();
        exit(EXIT_FAILURE);
    }

    if (!handshake_cliente(socket_kernel_memory, ID_MEMORY_STICK)) {
        log_error(logger, "Fallo handshake con Kernel Memory");
        liberar_conexion(socket_kernel_memory);
        liberar_memory_stick();
        exit(EXIT_FAILURE);
    }

    log_info(logger, "## Conectado a Kernel Memory");

    return socket_kernel_memory;
}

void enviar_datos_memory_stick(int socket_kernel_memory) {
    t_paquete* paquete = crear_paquete(PAQUETE);

    uint32_t tamanio = (uint32_t)tamanio_memoria;
    uint32_t tamanio_ip = strlen(ip_memory_stick) + 1;
    uint32_t tamanio_puerto = strlen(puerto_memory_stick) + 1;

    //Mando el tamaño de memoria
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));

    //Mando el tamaño de la IP
    agregar_a_paquete(paquete, &tamanio_ip, sizeof(uint32_t));

    //Mando la IP
    agregar_a_paquete(paquete, ip_memory_stick, tamanio_ip);

    //Mando el tamaño del puerto
    agregar_a_paquete(paquete, &tamanio_puerto, sizeof(uint32_t));

    //Mando el puerto
    agregar_a_paquete(paquete, puerto_memory_stick, tamanio_puerto);

    enviar_paquete(paquete, socket_kernel_memory);
    eliminar_paquete(paquete);

    log_info(logger, "Datos enviados a Kernel Memory - Tamanio: %u - IP: %s - Puerto: %s", tamanio, ip_memory_stick, puerto_memory_stick);
}

void iniciar_servidor_cpus(void) {
    int socket_servidor = iniciar_servidor(puerto_memory_stick);

    if (socket_servidor == -1) {
        log_error(logger, "No se pudo iniciar el servidor para CPUs");
        liberar_memory_stick();
        exit(EXIT_FAILURE);
    }

    log_info(logger, "Esperando conexiones de CPU...");

    while (1) {
        int socket_cpu = esperar_cliente(socket_servidor);

        if (socket_cpu == -1) {
            log_error(logger, "Error aceptando conexion");
            continue;
        }

        // Crear hilo para atender CPU
        pthread_t hilo_cpu;
        int* socket_hilo = malloc(sizeof(int));

        if (socket_hilo == NULL) {
            log_error(logger, "No se pudo reservar memoria para socket CPU");
            liberar_conexion(socket_cpu);
            continue;
        }

        *socket_hilo = socket_cpu;

        pthread_create(&hilo_cpu, NULL, atender_cpu, socket_hilo);
        pthread_detach(hilo_cpu);
    }
}

void liberar_memory_stick(void) {
    if (memoria != NULL) {
        free(memoria);
        memoria = NULL;
    }

    pthread_mutex_destroy(&mutex_memoria);

    if (memory_config != NULL) {
        config_destroy(memory_config);
        memory_config = NULL;
    }

    if (logger != NULL) {
        log_destroy(logger);
        logger = NULL;
    }
}
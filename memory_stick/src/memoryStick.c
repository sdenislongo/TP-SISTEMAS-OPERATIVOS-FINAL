#include <utils/utils.h>
#include "memoryStick.h"

int main(int argc, char* argv[]) {
    // Validar argumentos
    if(argc < 3){
        fprintf(stderr, "Uso: %s [ARCHIVO_CONFIG] [TAMANIO]\n", argv[0]);
        return EXIT_FAILURE;
    }
    
    //cambiamos el segundo argumento a un numero entero para usarlo como tamanio de memoria
    uint32_t tamanio = atoi(argv[2]);
    
    //Validamos que venga un tamanio de memoria correcto 
    if(tamanio <= 0){
        fprintf(stderr, "El tamanio debe ser un numero mayor a 0\n");
        return EXIT_FAILURE;
    }   

    // Inicializar configuración y logs
    inicializar_configuracion(argv[1]);
    inicializar_logs();
    
    log_info(logger, "Iniciando Memory Stick con tamanio: %d bytes", tamanio);

    // Reservar memoria
    void* memoria = inicializar_memory_stick(tamanio);

    //Se conecta con el kernel_memory
    int socket_kernel_memory = iniciar_cliente(ip_kernel_memory, puerto_kernel_memory);
    if (socket_kernel_memory == -1) {
        log_error(logger, "No se pudo conectar con Kernel Memory");
        free(memoria);
        config_destroy(memory_config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    //handshake con kernel_memory diciendo que modulo es 
    if (!handshake_cliente(socket_kernel_memory, ID_MEMORY_STICK)) {
        log_error(logger, "Fallo handshake con Kernel Memory");
        liberar_conexion(socket_kernel_memory);
        free(memoria);
        config_destroy(memory_config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }
    
    //log obligatorio 
    log_info(logger, "## Conectado a Kernel Memory");

    // Enviar tamaño a Kernel Memory
    enviar_tamanio_memory_stick(socket_kernel_memory, tamanio);
    
    log_info(logger, "Tamanio enviado a Kernel Memory");

    //ahora va a actuar como servidor para las cpus
    int socket_servidor = iniciar_servidor(puerto);
    if (socket_servidor == -1) {
        log_error(logger, "No se pudo iniciar el servidor para CPUs");
        liberar_conexion(socket_kernel_memory);
        free(memoria);
        config_destroy(memory_config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    log_info(logger, "Esperando conexiones de CPU...");

    //entra en un loop infinito esperando clientes (cpus) y atiende sus pedidos
    while (1) {
        int socket_cpu = esperar_cliente(socket_servidor);

        if (socket_cpu == -1) {
            log_error(logger, "Error aceptando conexion");
            continue;
        }

        // Crear hilo para atender CPU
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
            // Recibir el ID de CPU
            int id_cpu;
            recv(socket_cpu, &id_cpu, sizeof(int), MSG_WAITALL);
            log_info(logger, "## CPU %d Conectada", id_cpu);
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

void inicializar_configuracion(char* path_config) {
    memory_config = iniciar_config(path_config);

    if(!memory_config){ 
        printf("ERROR AL ABRIR EL ARCHIVO DE CONFIG\n");
        exit(EXIT_FAILURE);
    }

    //Lee el log level del config
    log_level_str = config_get_string_value(memory_config, "LOG_LEVEL");
    
    //Leemos los datos de conexion del config
    ip_kernel_memory = config_get_string_value(memory_config, "IP_KERNEL_MEMORY");
    puerto_kernel_memory = config_get_string_value(memory_config, "PUERTO_KERNEL_MEMORY");
    puerto = config_get_string_value(memory_config, "PUERTO");

}

void inicializar_logs() {
    logger = iniciar_logger("memory_stick.log", "MEMORY_STICK", log_level_from_string(log_level_str));

    if (!logger) {
        printf("No se pudo crear el logger\n");
        exit(EXIT_FAILURE);
    }
}

//inicializar_memory_stick(tamanio);
void* inicializar_memory_stick(uint32_t tamanio) {
    void* memoria = malloc(tamanio);

    if (memoria == NULL) {
        log_error(logger, "No se pudo reservar memoria para el Memory Stick");
        exit(EXIT_FAILURE);
    }

    memset(memoria, 0, tamanio);
    log_info(logger, "Memoria reservada correctamente. Tamanio: %d bytes", tamanio);

    return memoria;
}

void enviar_tamanio_memory_stick(int socket_kernel_memory, uint32_t tamanio) {
    t_paquete* paquete = crear_paquete(PAQUETE);
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));
    enviar_paquete(paquete, socket_kernel_memory);
    eliminar_paquete(paquete);

    log_info(logger, "Tamanio enviado a Kernel Memory: %d", tamanio);
}
#include "kernelScheduler.h"

/*t_log* logger;

t_queue* cola_new;
t_queue* cola_ready; // Utilizo cola, ya que solo usare FIFO y RR (FIFO con timer)
t_list* lista_exec; // Utilizo lista para saber cual es el que debo sacar segun la CPU
t_list* lista_block;

t_queue* cola_cpus_libres;
sem_t sem_cpus_libres; 
pthread_mutex_t mutex_cpus_libres;

uint32_t contador_procesos = 0;*/

int main(int argc, char* argv[]) {
    if (argc < 3) {
        printf("Uso: ./bin/kernel_scheduler [Archivo Config] [Path Proceso Inicial]\n");
        return EXIT_FAILURE;
    }

    char* path_config = argv[1];
    char* path_proceso_inicial = argv[2];

    t_config* config = config_create(path_config);
        if (config == NULL) {
        printf("No se pudo cargar el archivo de configuración\n");
        return EXIT_FAILURE;
    }   
    char* nivel_log = config_get_string_value(config, "LOG_LEVEL");
    logger = log_create("kernel_scheduler.log", "KERNEL_SCHEDULER", true, log_level_from_string(nivel_log));
    //para saber que path de proceso inicial 
    log_info(logger, "Path del proceso inicial: %s", path_proceso_inicial);

//--------------------Handshake entre kernel scheduler y kernel memory ------------------------------------------------

    char* puerto = config_get_string_value(config, "PUERTO_KERNEL_MEMORY");
    char* ip = config_get_string_value(config, "IP_KERNEL_MEMORY");
    char* puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");

    int socket_ks_cliente = iniciar_cliente(ip, puerto);
    if (socket_ks_cliente == -1) {
        log_error(logger, "No se pudo conectar a Kernel Memory");
        log_destroy(logger);
        config_destroy(config);
        return EXIT_FAILURE;
    }

    bool handshake_exito = handshake_cliente(socket_ks_cliente, ID_KERNEL_SCHEDULER);

    if (handshake_exito) {
        log_info(logger, "## Conectado a Kernel Memory");
    } else {
        log_error(logger, "Handshake rechazado por Kernel Memory");
        close(socket_ks_cliente);
        log_destroy(logger);
        config_destroy(config);
        return EXIT_FAILURE;
    }

    int socket_servidor = iniciar_servidor(puerto_escucha);
       if (socket_servidor == -1) {
        log_error(logger, "No se pudo iniciar el servidor del Kernel Scheduler");
       }

// ------------Inicio de Kernel Scheduler -----------------------------------------------------------------------

    cola_new = queue_create();
    cola_ready = queue_create();
    lista_block = list_create();
    lista_exec = list_create();

    cola_cpus_libres = queue_create();
    sem_init(&sem_cpus_libres, 0, 0);
    pthread_mutex_init(&mutex_cpus_libres, NULL);

    crear_proceso(path_proceso_inicial, 0, socket_ks_cliente);
    pasar_new_ready();

    while(1){
        int socket_cliente = esperar_cliente(socket_servidor);
        // Por cada cliente crear un hilo

        if (socket_cliente == -1) {
            log_warning(logger, "Error al aceptar un cliente");
            continue;
        }

        int* socket_puntero = malloc(sizeof(int));
        *socket_puntero = socket_cliente;

        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, (void*) socket_puntero);
        pthread_detach(hilo);
    }

    close(socket_ks_cliente); //Cierro la conexion
    close(socket_servidor); //Cierro el socket del servidor
    log_destroy(logger);
    config_destroy(config);
    queue_destroy_and_destroy_elements(cola_new, free);
    //Destruyo logger y config
    return 0;
}



#include "kernelMemory.h"
#include "operaciones.h"
#include "funciones.h"


int main(int argc, char* argv[]) {
    //saludar("kernel_memory");
    if (argc < 2) {
        printf("Uso: ./bin/kernel_memory [Archivo Config]\n");
        return EXIT_FAILURE;
    }

    //Iniciamos el logger
    logger = log_create("kernel_memory.log", "KERNEL_MEMORY", true, LOG_LEVEL_DEBUG);
      if (logger == NULL) {
        printf("No se pudo crear el logger\n");
        return EXIT_FAILURE;
    }

    t_config* config = config_create(argv[1]);
    if (config == NULL) {
        log_error(logger, "No se pudo leer el archivo de configuración");
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    char* puerto         = config_get_string_value(config, "PUERTO");
    path_pseudocodigos     = config_get_string_value(config, "SCRIPTS_BASEPATH");
    instruction_delay_ms = config_get_int_value(config, "INSTRUCTION_DELAY");


    lista_procesos = list_create();
    pthread_mutex_init(&mutex_procesos, NULL);

    lista_memory_sticks = list_create();
    pthread_mutex_init(&mutex_memory_sticks, NULL);

    tabla_huecos = list_create();
    pthread_mutex_init(&mutex_huecos, NULL);

    memoria_total = 0;
    memoria_libre_total = 0;
    proxima_base_global = 0;



    int socket_servidor = iniciar_servidor(puerto);
    if (socket_servidor == -1) {
        log_error(logger, "No se pudo iniciar el servidor del Kernel Memory");
        pthread_mutex_destroy(&mutex_procesos);
        pthread_mutex_destroy(&mutex_memory_sticks);
        pthread_mutex_destroy(&mutex_huecos);
        list_destroy(lista_procesos);
        list_destroy(lista_memory_sticks);
        list_destroy(tabla_huecos);
        config_destroy(config);
        log_destroy(logger);
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    log_info(logger, "Kernel Memory escuchando en puerto %s", puerto);

    while(1){
        int socket_cliente = esperar_cliente(socket_servidor);
        // Por cada cliente crear un hilo

        int* socket_puntero = malloc(sizeof(int));
        *socket_puntero = socket_cliente;

        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, (void*) socket_puntero);
        pthread_detach(hilo);
    }

    pthread_mutex_destroy(&mutex_procesos);
    pthread_mutex_destroy(&mutex_memory_sticks);
    pthread_mutex_destroy(&mutex_huecos);
    list_destroy_and_destroy_elements(lista_procesos, (void*)liberar_proceso);
    list_destroy_and_destroy_elements(lista_memory_sticks, free);
    list_destroy_and_destroy_elements(tabla_huecos, free);
    close(socket_servidor);
    log_destroy(logger);
    config_destroy(config);

    return 0;
}

//------------------funciones---------------------------------------


void* atender_cliente(void* socket_recibido) {
    int socket_cliente = *(int*)socket_recibido;
    free(socket_recibido);
    
    int32_t tipo_modulo = handshake_servidor(socket_cliente);

    if (tipo_modulo == ID_KERNEL_SCHEDULER) {
        log_info(logger, "## Kernel Scheduler Conectado - FD del socket: %d", socket_cliente);
        atender_kernel_scheduler(socket_cliente);

    } else if (tipo_modulo == ID_CPU) {
        int32_t id_cpu;
        recv(socket_cliente, &id_cpu, sizeof(int32_t), MSG_WAITALL);
        log_info(logger, "## CPU %d Conectada", id_cpu);
        atender_cpu(socket_cliente, id_cpu);

    } else if (tipo_modulo == ID_MEMORY_STICK) {
        int32_t tamanio;
        recv(socket_cliente, &tamanio, sizeof(int32_t), MSG_WAITALL);
        log_info(logger, "## Memory Stick de %d bytes Conectada", tamanio);
        atender_memory_stick(socket_cliente);

    } else if (tipo_modulo == ID_SWAP) {
        log_info(logger, "## SWAP Conectado");
        atender_swap(socket_cliente);
    }

    close(socket_cliente);
    return NULL;
}

void atender_kernel_scheduler(int socket_cliente) {
    while (1) {
        t_paquete* paquete = recibir_paquete(socket_cliente);
        if (!paquete) {
            log_warning(logger, "Kernel Scheduler desconectado");
            break;
        }

        switch (paquete->codigo_operacion) {
            case CREAR_PROCESO: op_crear_proceso(socket_cliente, paquete); break;
            case ESPACIO_LIBRE: op_espacio_libre(socket_cliente, paquete); break;
            case LECTURA_STDOUT:      op_leer_memoria(socket_cliente, paquete);      break;
            case ESCRITURA_STDIN:  op_escribir_memoria(socket_cliente, paquete);  break;
            case MEM_ALLOC: op_mem_alloc(socket_cliente, paquete); break; //Nuevo segmento
            case MEM_FREE: op_mem_free(socket_cliente, paquete); break; //Eliminación de un segmento
            case FINALIZAR_PROCESO: op_finalizar_proceso(socket_cliente, paquete); break;
            case SUSPENDER_PROCESO: ; break;//Para mas adelante
            case DES_SUSPENDER_PROCESO: ; break;//Para mas adelante
            default:
                log_warning(logger, "Operación desconocida del KS: %d", paquete->codigo_operacion);
                break;
        }
        eliminar_paquete(paquete);
    }
    
}


void atender_cpu(int socket_cliente, int32_t id_cpu) {
    while (1) {
        t_paquete* paquete = recibir_paquete(socket_cliente);
        if (!paquete) {
            log_warning(logger, "CPU %d desconectada", id_cpu);
            break;
        }
        

        switch (paquete->codigo_operacion) {
            case FETCH_INSTRUCCION: op_fetch_instruccion(socket_cliente, paquete); break;
            case PEDIR_CONTEXTO:    op_pedir_contexto(socket_cliente, paquete);    break;
            case GUARDAR_CONTEXTO:  op_guardar_contexto(socket_cliente, paquete);  break;
            //case MOV_IN:      op_leer_memoria(socket_cliente, paquete);      break;
            default:
                log_warning(logger, "Operación desconocida de CPU %d: %d", id_cpu, paquete->codigo_operacion);
                break;
        }
        eliminar_paquete(paquete);
    }
    
}

void atender_memory_stick(int socket_cliente) {
    while (1) {
        t_paquete* paquete = recibir_paquete(socket_cliente);
        if (!paquete) {
            log_warning(logger, "Memory Stick desconectado");
            break;
        }
        eliminar_paquete(paquete);
    }
    close(socket_cliente);
}

void atender_swap(int socket_cliente) {
   while (1) {
        t_paquete* paquete = recibir_paquete(socket_cliente);
        if (!paquete) {
            log_warning(logger, "SWAP desconectado");
            break;
        }
        eliminar_paquete(paquete);
    }
    close(socket_cliente);
}


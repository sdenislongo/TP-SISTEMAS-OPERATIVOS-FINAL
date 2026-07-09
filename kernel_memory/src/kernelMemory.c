#include "kernelMemory.h"
#include "operaciones.h"
#include "funciones.h"


t_log* logger;
char*   path_pseudocodigos;
int     instruction_delay_ms;
char*  log_level_str;
uint32_t memoria_total;
uint32_t memoria_libre_total;
uint32_t proxima_base_global;
t_list* lista_procesos;
pthread_mutex_t mutex_procesos;
t_list* lista_memory_sticks;
pthread_mutex_t mutex_memory_sticks;
t_list* tabla_huecos;
pthread_mutex_t mutex_huecos;
int socket_kernel_scheduler;
pthread_mutex_t mutex_socket_ks;
char* allocation_strategy;
pthread_mutex_t mutex_memoria;
pthread_mutex_t mutex_compactacion;
pthread_cond_t  cond_compactacion;
int             compaction_delay_ms;
uint32_t segment_max_size;
t_list*          lista_sockets_cpu;
pthread_mutex_t  mutex_sockets_cpu;
t_list*          tabla_swap;
pthread_mutex_t  mutex_swap;
int              socket_swap;
uint32_t         swap_block_size;
uint32_t         swap_total_size;
t_list*          lista_bloques_libres_swap;
pthread_mutex_t  mutex_bloques_swap;
pthread_mutex_t mutex_socket_swap;

bool cpus_desalojadas;


int main(int argc, char* argv[]) {
    //saludar("kernel_memory");
    if (argc < 2) {
        printf("Uso: ./bin/kernel_memory [Archivo Config]\n");
        return EXIT_FAILURE;
    }


    t_config* config = config_create(argv[1]);
    if (config == NULL) {
        log_error(logger, "No se pudo leer el archivo de configuración");
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    log_level_str = config_get_string_value(config, "LOG_LEVEL");

    //Iniciamos el logger
    logger = log_create("kernel_memory.log", "KERNEL_MEMORY", true, log_level_from_string(log_level_str));
      if (logger == NULL) {
        printf("No se pudo crear el logger\n");
        return EXIT_FAILURE;
    }

    char* puerto         = config_get_string_value(config, "PUERTO");
    path_pseudocodigos     = config_get_string_value(config, "SCRIPTS_BASEPATH");
    instruction_delay_ms = config_get_int_value(config, "INSTRUCTION_DELAY");
    allocation_strategy = config_get_string_value(config, "ALLOCATION_STRATEGY");
    compaction_delay_ms = config_get_int_value(config, "COMPACTION_DELAY");
    segment_max_size = config_get_int_value(config, "SEGMENT_MAX_SIZE");


    lista_procesos = list_create();
    pthread_mutex_init(&mutex_procesos, NULL);

    lista_memory_sticks = list_create();
    pthread_mutex_init(&mutex_memory_sticks, NULL);

    tabla_huecos = list_create();
    pthread_mutex_init(&mutex_huecos, NULL);

    socket_kernel_scheduler = -1;
    pthread_mutex_init(&mutex_socket_ks, NULL);

    lista_sockets_cpu = list_create();
    pthread_mutex_init(&mutex_sockets_cpu, NULL);

    pthread_mutex_init(&mutex_memoria, NULL);
    pthread_mutex_init(&mutex_compactacion, NULL);
    pthread_cond_init(&cond_compactacion, NULL);

    tabla_swap = list_create();
    lista_bloques_libres_swap = list_create();
    pthread_mutex_init(&mutex_swap, NULL);
    pthread_mutex_init(&mutex_bloques_swap, NULL);
    pthread_mutex_init(&mutex_socket_swap, NULL);

    memoria_total = 0;
    memoria_libre_total = 0;
    proxima_base_global = 0;

    cpus_desalojadas = false;




    int socket_servidor = iniciar_servidor(puerto);
    if (socket_servidor == -1) {
        log_error(logger, "No se pudo iniciar el servidor del Kernel Memory");
        pthread_mutex_destroy(&mutex_procesos);
        pthread_mutex_destroy(&mutex_memory_sticks);
        pthread_mutex_destroy(&mutex_huecos);
        pthread_mutex_destroy(&mutex_socket_ks);
        pthread_mutex_destroy(&mutex_memoria);
        pthread_mutex_destroy(&mutex_compactacion);
        pthread_cond_destroy(&cond_compactacion);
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
    pthread_mutex_destroy(&mutex_socket_ks);
    pthread_mutex_destroy(&mutex_memoria);
    pthread_mutex_destroy(&mutex_compactacion);
    pthread_cond_destroy(&cond_compactacion);
    list_destroy_and_destroy_elements(lista_procesos, (void*)liberar_proceso);
    list_destroy_and_destroy_elements(lista_memory_sticks, destruir_memory_stick);
    list_destroy_and_destroy_elements(tabla_huecos, free);
    close(socket_servidor);
    log_destroy(logger);
    config_destroy(config);

    return 0;
}

//------------------atenciones de módulos---------------------------------------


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
        t_paquete* paquete = recibir_paquete(socket_cliente);
        int offset = 0;

        if (!paquete) {
            log_error(logger, "Error al recibir información del Memory Stick");
            close(socket_cliente);
        return;
        }

        uint32_t tamanio;
        memcpy(&tamanio, paquete->buffer->stream + offset, sizeof(uint32_t));
        offset += sizeof(uint32_t);

        uint32_t len_ip;
        memcpy(&len_ip, paquete->buffer->stream + offset, sizeof(uint32_t));
        offset += sizeof(uint32_t);
        char* ip = malloc(len_ip);
        memcpy(ip, paquete->buffer->stream + offset, len_ip);
        offset += len_ip;

        uint32_t len_puerto;
        memcpy(&len_puerto, paquete->buffer->stream + offset, sizeof(uint32_t));
        offset += sizeof(uint32_t);
        char* puerto = malloc(len_puerto);
        memcpy(puerto, paquete->buffer->stream + offset, len_puerto);

        eliminar_paquete(paquete);
        
        log_info(logger, "## Memory Stick de %d bytes Conectada", tamanio);
        atender_memory_stick(socket_cliente, tamanio, ip, puerto);

    } else if (tipo_modulo == ID_SWAP) {
        log_info(logger, "## SWAP Conectado");
        atender_swap(socket_cliente);
    }

    close(socket_cliente);
    return NULL;
}

void atender_kernel_scheduler(int socket_cliente) {

    pthread_mutex_lock(&mutex_socket_ks);
    socket_kernel_scheduler = socket_cliente;
    pthread_mutex_unlock(&mutex_socket_ks);

    while (1) {
        t_paquete* paquete = recibir_paquete(socket_cliente);
        if (!paquete) {
            log_warning(logger, "Kernel Scheduler desconectado");
            break;
        }

        switch (paquete->codigo_operacion) {
            case CREAR_PROCESO: op_crear_proceso(socket_cliente, paquete); break;
            case LECTURA_STDOUT: op_leer_memoria(socket_cliente, paquete);      break;
            case ESCRITURA_STDIN:  op_escribir_memoria(socket_cliente, paquete);  break;
            case MEM_ALLOC: op_mem_alloc(socket_cliente, paquete); break; //Nuevo segmento
            case MEM_FREE: op_mem_free(socket_cliente, paquete); break; //Eliminación de un segmento
            case FINALIZAR_PROCESO: op_finalizar_proceso(socket_cliente, paquete); break;
            case CPUS_DESALOJADAS: 
                pthread_mutex_lock(&mutex_compactacion);
                cpus_desalojadas = true;
                pthread_cond_signal(&cond_compactacion);
                pthread_mutex_unlock(&mutex_compactacion);
                break;
            case SUSPENDER_PROCESO: op_suspender_proceso(socket_cliente, paquete); break;
            case DES_SUSPENDER_PROCESO: op_des_suspender_proceso(socket_cliente, paquete); break;//Para mas adelante
            default:
                log_warning(logger, "Operación desconocida del KS: %d", paquete->codigo_operacion);
                break;
        }
        eliminar_paquete(paquete);
    }
    
}


void atender_cpu(int socket_cliente, int32_t id_cpu) {

     // Registrar el socket de esta CPU
    int* sock_ptr = malloc(sizeof(int));
    *sock_ptr = socket_cliente;
    pthread_mutex_lock(&mutex_sockets_cpu);
    list_add(lista_sockets_cpu, sock_ptr);
    pthread_mutex_unlock(&mutex_sockets_cpu);

    // Mandar segment_max_size
    t_paquete* config_paquete = crear_paquete(TAM_MAX);
    agregar_a_paquete(config_paquete, &segment_max_size, sizeof(uint32_t));
    enviar_paquete(config_paquete, socket_cliente);
    eliminar_paquete(config_paquete);

    // Mandar lista de MS actual
    enviar_lista_ms(socket_cliente);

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
            default:
                log_warning(logger, "Operación desconocida de CPU %d: %d", id_cpu, paquete->codigo_operacion);
                break;
        }
        eliminar_paquete(paquete);
    }

    // Al desconectarse, sacar el socket de la lista
    pthread_mutex_lock(&mutex_sockets_cpu);
    list_remove_element(lista_sockets_cpu, sock_ptr);
    free(sock_ptr);
    pthread_mutex_unlock(&mutex_sockets_cpu);
}


void atender_memory_stick(int socket_cliente, uint32_t tamanio, char* ip, char* puerto) {


    t_memory_stick* ms = malloc(sizeof(t_memory_stick));

    pthread_mutex_lock(&mutex_memoria);
    pthread_mutex_lock(&mutex_memory_sticks);

    ms->id = list_size(lista_memory_sticks);
    ms->socket = socket_cliente;
    ms->base_global = proxima_base_global;
    ms->tamanio = tamanio;
    ms->ip = ip;
    ms->puerto = puerto;

    //Fijarse si esta bien esto del ip y puerto

    list_add(lista_memory_sticks, ms);

    proxima_base_global += tamanio;

    memoria_total += tamanio;

    memoria_libre_total += tamanio;

    pthread_mutex_unlock(&mutex_memory_sticks);

    // Nuevo hueco libre generado por el stick

    t_hueco* hueco = malloc(sizeof(t_hueco));

    hueco->base = ms->base_global;

    hueco->tamanio = tamanio;

    pthread_mutex_lock(&mutex_huecos);

    list_add(tabla_huecos, hueco);

    consolidar_huecos(tabla_huecos);

    pthread_mutex_unlock(&mutex_huecos);
    pthread_mutex_unlock(&mutex_memoria);

    log_info(logger, "## Memory Stick %d conectado - Base: %u - Tamaño: %u", ms->id, ms->base_global, ms->tamanio);

    // Avisar al Kernel Scheduler que hay más memoria disponible
    pthread_mutex_lock(&mutex_socket_ks);
    t_paquete* aviso = crear_paquete(NUEVA_MEMORIA);
    agregar_a_paquete(aviso, &ms->tamanio, sizeof(uint32_t));
    agregar_a_paquete(aviso, &memoria_total, sizeof(uint32_t));
    agregar_a_paquete(aviso, &memoria_libre_total, sizeof(uint32_t));
    enviar_paquete(aviso, socket_kernel_scheduler);
    eliminar_paquete(aviso);
    pthread_mutex_unlock(&mutex_socket_ks);

    // Notificar a todas las CPUs el nuevo MS
    pthread_mutex_lock(&mutex_sockets_cpu);
    for (int i = 0; i < list_size(lista_sockets_cpu); i++) {
        int* socket_cpu = list_get(lista_sockets_cpu, i);
        uint32_t len_ip     = strlen(ms->ip) +1;
        uint32_t len_puerto = strlen(ms->puerto) +1;

        t_paquete* aviso = crear_paquete(LISTA_MS);
        uint32_t cant_ms = 1;
        agregar_a_paquete(aviso, &cant_ms, sizeof(uint32_t));
        agregar_a_paquete(aviso, &ms->id, sizeof(uint32_t));
        agregar_a_paquete(aviso, &ms->base_global, sizeof(uint32_t));
        agregar_a_paquete(aviso, &ms->tamanio, sizeof(uint32_t));
        agregar_a_paquete(aviso, &len_ip, sizeof(uint32_t));
        agregar_a_paquete(aviso, ms->ip, len_ip);
        agregar_a_paquete(aviso, &len_puerto, sizeof(uint32_t));
        agregar_a_paquete(aviso, ms->puerto, len_puerto);
        enviar_paquete(aviso, *socket_cpu);
        eliminar_paquete(aviso);
    }
    pthread_mutex_unlock(&mutex_sockets_cpu);

    while (1) {

        t_paquete* paquete = recibir_paquete(socket_cliente);

        if (!paquete) {

            log_warning(logger, "Memory Stick %d desconectado - memoria corrupta", ms->id);

            // Avisar al Kernel Scheduler que la memoria quedó corrupta

            pthread_mutex_lock(&mutex_memory_sticks);
            list_remove_element(lista_memory_sticks, ms);
            pthread_mutex_unlock(&mutex_memory_sticks);

            pthread_mutex_lock(&mutex_socket_ks);
            t_paquete* aviso = crear_paquete(MEMORIA_CORRUPTA);
            enviar_paquete(aviso, socket_kernel_scheduler);
            eliminar_paquete(aviso);
            pthread_mutex_unlock(&mutex_socket_ks);

            free(ms->ip);
            free(ms->puerto);
            free(ms);
            break;
        }
        eliminar_paquete(paquete);
    }

}



void atender_swap(int socket_cliente) {

    // Recibir block_size y swap_file_size del SWAP
    t_paquete* paquete = recibir_paquete(socket_cliente);
    if (!paquete) {
        log_error(logger, "Error al recibir info del SWAP");
        close(socket_cliente);
        return;
    }

    int offset = 0;
    memcpy(&swap_block_size, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(&swap_total_size, paquete->buffer->stream + offset, sizeof(uint32_t));
    eliminar_paquete(paquete);

    // Guardar socket del SWAP
    socket_swap = socket_cliente;


    // Inicializar lista de bloques libres
    uint32_t cant_bloques = swap_total_size / swap_block_size;
    pthread_mutex_lock(&mutex_bloques_swap);
    for (int i = 0; i < cant_bloques; i++) {
        uint32_t* bloque = malloc(sizeof(uint32_t));
        *bloque = i;
        list_add(lista_bloques_libres_swap, bloque);
    }
    pthread_mutex_unlock(&mutex_bloques_swap);

    log_info(logger, "## SWAP Conectado - Block Size: %u - Total: %u", swap_block_size, swap_total_size);
    
    while (1) {
        t_paquete* paquete = recibir_paquete(socket_cliente);
        if (!paquete) {
            log_warning(logger, "SWAP desconectado");
            break;
        }
        eliminar_paquete(paquete);
    }
}


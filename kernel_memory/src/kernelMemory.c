#include "kernelMemory.h"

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


    int socket_servidor = iniciar_servidor(puerto);
    if (socket_servidor == -1) {
        log_error(logger, "No se pudo iniciar el servidor del Kernel Scheduler");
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
    list_destroy_and_destroy_elements(lista_procesos, (void*)liberar_proceso);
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
            //case MOV_OUT:  op_escribir_memoria(socket_cliente, paquete);  break;
            //case COPY_MEM: op_escribir_memoria(socket_cliente, paquete);  break;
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

// ─── operaciones ─────────────────────────────────────────────────────────────

void op_crear_proceso(int socket_cliente, t_paquete* paquete) {
    
    int offset = 0;

    // Leer PID

    uint32_t pid;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    // Leer path relativo
    int tam_path = paquete->buffer->size - offset;
    char* path_relativo = malloc(tam_path + 1);
    memcpy(path_relativo, paquete->buffer->stream + offset, tam_path);
    path_relativo[tam_path] = '\0';


    // Construir path absoluto
    char path_absoluto[512];
    snprintf(path_absoluto, sizeof(path_absoluto), "%s/%s", path_pseudocodigos, path_relativo);
    free(path_relativo);

    t_list* instrucciones = cargar_instrucciones(path_absoluto);
    if (!instrucciones) {
        log_error(logger, "## PID: %d - No se pudo cargar: %s", pid, path_absoluto);
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    t_proceso_km* nuevo = malloc(sizeof(t_proceso_km));
    nuevo->PID             = pid;
    nuevo->instrucciones   = instrucciones;
    nuevo->tabla_segmentos = list_create();
    memset(&nuevo->registros, 0, sizeof(t_registros));

    pthread_mutex_lock(&mutex_procesos);
    list_add(lista_procesos, nuevo);
    pthread_mutex_unlock(&mutex_procesos);

    log_info(logger, "## PID: %d - Proceso Creado", pid);

    t_paquete* resp = crear_paquete(MEMORIA_OK);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}

void op_fetch_instruccion(int socket_cliente, t_paquete* paquete) {
    
    int offset = 0;


    // Leer PID

    uint32_t pid;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    // Leer PC
    
    uint32_t pc;
    memcpy(&pc, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);


    if (instruction_delay_ms > 0)
        usleep(instruction_delay_ms * 1000);


    pthread_mutex_lock(&mutex_procesos);
    

    t_proceso_km* proc = buscar_proceso(pid);

    if (!proc || pc >= (uint32_t)list_size(proc->instrucciones)) {
        pthread_mutex_unlock(&mutex_procesos);
        log_error(logger, "## PID: %d - PC %u fuera de rango", pid, pc);
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);  //capaz usar otro codigo de error como INSTRUCCION_INVALIDA
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    char* instruccion = strdup(list_get(proc->instrucciones, pc));
    pthread_mutex_unlock(&mutex_procesos);

    log_info(logger, "## PID: %d - Obtener instrucción: %u - Instrucción: %s", pid, pc, instruccion);

    t_paquete* resp = crear_paquete(INSTRUCCION_RESP);
    agregar_a_paquete(resp, instruccion, strlen(instruccion) + 1);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
    free(instruccion);
}

void op_pedir_contexto(int socket_cliente, t_paquete* paquete) {
    
    int offset = 0;

    
    uint32_t pid;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);


    t_registros copia;

    pthread_mutex_lock(&mutex_procesos);

    t_proceso_km* proc = buscar_proceso(pid);

    if (!proc) {
        pthread_mutex_unlock(&mutex_procesos);
        log_error(logger, "## PID: %d - No encontrado para pedir contexto", pid);
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    copia = proc->registros;

    pthread_mutex_unlock(&mutex_procesos);

    t_paquete* resp = crear_paquete(CONTEXTO_RESP);
    serializar_registros(resp, &copia);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}

void op_guardar_contexto(int socket_cliente, t_paquete* paquete) {
    
    int offset = 0;

    // Leer PID
    
    uint32_t pid;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    // Deserializar registros
    t_registros regs = deserializar_registros(paquete, &offset);


    pthread_mutex_lock(&mutex_procesos);
    t_proceso_km* proc = buscar_proceso(pid);
    if (proc) proc->registros = regs;
    pthread_mutex_unlock(&mutex_procesos);

    t_paquete* resp = crear_paquete(proc ? MEMORIA_OK : HANDSHAKE_FAIL);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}

void op_leer_memoria(int socket_cliente, t_paquete* paquete) {
    
    

    t_paquete* resp = crear_paquete(MEMORIA_OK);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}

void op_escribir_memoria(int socket_cliente, t_paquete* paquete) {
    


    t_paquete* resp = crear_paquete(MEMORIA_OK);
    
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}

void op_espacio_libre(int socket_cliente, t_paquete* paquete) {
    uint32_t espacio_mock = 999999;

    t_paquete* resp = crear_paquete(MEMORIA_OK);
    agregar_a_paquete(resp, &espacio_mock, sizeof(uint32_t));
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}


void op_finalizar_proceso(int socket_cliente, t_paquete* paquete){
    int offset = 0;

    uint32_t pid;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    pthread_mutex_lock(&mutex_procesos);

    bool encontrado = false;

    for (int i = 0; i < list_size(lista_procesos); i++) {

        t_proceso_km* proc = list_get(lista_procesos, i);

        if (proc->PID == pid) {

            list_remove(lista_procesos, i);
            liberar_proceso(proc);
            encontrado = true;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_procesos);

    if (!encontrado) {

        log_error(logger, "## PID: %d - No encontrado para finalizar", pid);

        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);

        return;
    }

    log_info(logger, "## PID: %d - Proceso Finalizado", pid);
    t_paquete* resp = crear_paquete(MEMORIA_OK);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}



void op_mem_alloc(int socket_cliente, t_paquete* paquete){
    int offset = 0;

    uint32_t pid;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    uint32_t id_segmento;
    memcpy(&id_segmento, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    uint32_t tamanio;
    memcpy(&tamanio, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    pthread_mutex_lock(&mutex_procesos);

    t_proceso_km* proc = buscar_proceso(pid);

    if (!proc) {
        pthread_mutex_unlock(&mutex_procesos);

        log_error(logger, "## PID: %d - Proceso inexistente para MEM_ALLOC", pid);

        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    t_segmento* nuevo_segmento = malloc(sizeof(t_segmento));

    nuevo_segmento->id_segmento = id_segmento;

    // MOCK para checkpoint 2
    nuevo_segmento->base = 0;

    nuevo_segmento->limite = tamanio;

    list_add(proc->tabla_segmentos, nuevo_segmento);

    pthread_mutex_unlock(&mutex_procesos);

    log_info(logger, "## PID: %d - Segmento Creado %d - Tamaño: %u", pid, id_segmento, tamanio );

    t_paquete* resp = crear_paquete(MEMORIA_OK);

    agregar_a_paquete(resp, &nuevo_segmento->base, sizeof(uint32_t));
    agregar_a_paquete(resp, &nuevo_segmento->limite, sizeof(uint32_t));

    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);


    //NO VERSION FINAL, REQUIERE DE MEMORY STICKS

}


void op_mem_free(int socket_cliente, t_paquete* paquete){
    int offset = 0;

    uint32_t pid;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    uint32_t id_segmento;
    memcpy(&id_segmento, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    pthread_mutex_lock(&mutex_procesos);

    t_proceso_km* proc = buscar_proceso(pid);

    if (!proc) {

        pthread_mutex_unlock(&mutex_procesos);

        log_error(logger, "## PID: %d - MEM_FREE sobre proceso inexistente", pid);

        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);

        return;
    }

    bool encontrado = false;

    for (int i = 0; i < list_size(proc->tabla_segmentos); i++) {

        t_segmento* seg = list_get(proc->tabla_segmentos, i);

        if (seg->id_segmento == id_segmento) {

            list_remove(proc->tabla_segmentos, i);

            free(seg);

            encontrado = true;

            break;
        }
    }

    pthread_mutex_unlock(&mutex_procesos);

    if (!encontrado) {

        log_error(logger, "## PID: %d - Segmento %d inexistente", pid, id_segmento);

        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);

        return;
    }

    log_info(logger, "## PID: %d - Segmento Eliminado %d", pid, id_segmento );

    t_paquete* resp = crear_paquete(MEMORIA_OK);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);


    //NO VERSION FINAL, IMPLEMENTACION MAS ADELANTE
}

// ─── helpers ─────────────────────────────────────────────────────────────────

t_proceso_km* buscar_proceso(uint32_t pid) {
    int cantidad = list_size(lista_procesos);

    for (int i = 0; i < cantidad; i++) {
        t_proceso_km* p = list_get(lista_procesos, i);
        if (p->PID == pid) return p;
    }
    return NULL;
}

t_list* cargar_instrucciones(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) {
        log_error(logger, "No se pudo abrir: %s", path);
        return NULL;
    }

    t_list* instrucciones = list_create();
    char linea[256];

    while (fgets(linea, sizeof(linea), f)) {
        linea[strcspn(linea, "\n")] = '\0';
        if (strlen(linea) == 0) continue;
        list_add(instrucciones, strdup(linea));
    }

    fclose(f);
    return instrucciones;
}

void liberar_proceso(t_proceso_km* p) {
    list_destroy_and_destroy_elements(p->instrucciones,    free);
    list_destroy_and_destroy_elements(p->tabla_segmentos,  free);
    free(p);
}

void serializar_registros(t_paquete* paquete, t_registros* regs) {
    agregar_a_paquete(paquete, &regs->PC,  sizeof(uint32_t));
    agregar_a_paquete(paquete, &regs->AX,  sizeof(uint8_t));
    agregar_a_paquete(paquete, &regs->BX,  sizeof(uint8_t));
    agregar_a_paquete(paquete, &regs->CX,  sizeof(uint8_t));
    agregar_a_paquete(paquete, &regs->DX,  sizeof(uint8_t));
    agregar_a_paquete(paquete, &regs->EAX, sizeof(uint32_t));
    agregar_a_paquete(paquete, &regs->EBX, sizeof(uint32_t));
    agregar_a_paquete(paquete, &regs->ECX, sizeof(uint32_t));
    agregar_a_paquete(paquete, &regs->EDX, sizeof(uint32_t));
    agregar_a_paquete(paquete, &regs->SI,  sizeof(uint32_t));
    agregar_a_paquete(paquete, &regs->DI,  sizeof(uint32_t));
}

t_registros deserializar_registros(t_paquete* paquete, int* offset) {
    t_registros regs;


    #define LEER_REGISTRO(campo, tipo)                                              \
        memcpy(&regs.campo, paquete->buffer->stream + *offset, sizeof(tipo));       \
        *offset += sizeof(tipo);

    LEER_REGISTRO(PC,  uint32_t)
    LEER_REGISTRO(AX,  uint8_t)
    LEER_REGISTRO(BX,  uint8_t)
    LEER_REGISTRO(CX,  uint8_t)
    LEER_REGISTRO(DX,  uint8_t)
    LEER_REGISTRO(EAX, uint32_t)
    LEER_REGISTRO(EBX, uint32_t)
    LEER_REGISTRO(ECX, uint32_t)
    LEER_REGISTRO(EDX, uint32_t)
    LEER_REGISTRO(SI,  uint32_t)
    LEER_REGISTRO(DI,  uint32_t)

    #undef LEER_REGISTRO

    return regs;
}





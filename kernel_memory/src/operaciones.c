#include "operaciones.h"
#include "funciones.h"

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
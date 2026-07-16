#include "operaciones.h"
#include "funciones.h"

void op_crear_proceso(int socket_cliente, t_paquete* paquete) {
    
    int offset = 0;

    // Leer PID

    uint32_t pid;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    uint32_t len_path;
    memcpy(&len_path, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    // Leer path relativo
    char* path_relativo = malloc(len_path);
    memcpy(path_relativo, paquete->buffer->stream + offset, len_path);


    // Construir path absoluto
    char path_absoluto[512];
    snprintf(path_absoluto, sizeof(path_absoluto), "%s/%s", path_pseudocodigos, path_relativo);
    free(path_relativo);

    t_list* instrucciones = cargar_instrucciones(path_absoluto);
    if (!instrucciones) {
        log_error(logger, "## PID: %d - No se pudo cargar: %s", pid, path_absoluto);
        t_paquete* resp = crear_paquete(MEMORIA_NO_OK);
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


    if (instruction_delay_ms > 0){
        usleep(instruction_delay_ms * 1000);
    }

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

    t_registros copia_registros = proc->registros;

    uint32_t cant_segmentos = list_size(proc->tabla_segmentos);
    t_segmento* copia_segmentos = malloc(sizeof(t_segmento) * cant_segmentos);

    for (int i = 0; i < cant_segmentos; i++) {
        t_segmento* seg = list_get(proc->tabla_segmentos, i);
        copia_segmentos[i] = *seg;
    }

    pthread_mutex_unlock(&mutex_procesos);
    t_paquete* resp = crear_paquete(CONTEXTO_RESP);
    serializar_registros(resp, &copia_registros);

    agregar_a_paquete(resp, &cant_segmentos, sizeof(uint32_t));

    for (int i = 0; i < cant_segmentos; i++) {
        agregar_a_paquete(resp, &copia_segmentos[i], sizeof(t_segmento));
    }

    free(copia_segmentos);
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
    int offset = 0;

    uint32_t pid;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    uint32_t dir_fisica;
    memcpy(&dir_fisica, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    uint32_t tamanio_a_leer;
    memcpy(&tamanio_a_leer, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    
    pthread_mutex_lock(&mutex_memoria);
    pthread_mutex_lock(&mutex_procesos);

    t_proceso_km* proc = buscar_proceso(pid);

    if (!proc) {
        pthread_mutex_unlock(&mutex_memoria);
        pthread_mutex_unlock(&mutex_procesos);
        log_error(logger, "## PID: %u - No encontrado para lectura STDOUT", pid);
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    t_segmento* seg = buscar_segmento(proc, dir_fisica);

    if (!seg) {
        pthread_mutex_unlock(&mutex_memoria);
        pthread_mutex_unlock(&mutex_procesos);
        log_error(logger, "## Dirección inválida, no existe segmento en esa dirrección");
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);

        return;
    }

    if(dir_fisica + tamanio_a_leer > seg->base + seg->limite){
        pthread_mutex_unlock(&mutex_memoria);
        pthread_mutex_unlock(&mutex_procesos);
        log_error(logger, "## Lectura STDOUT excede los límites del segmento");
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    void* buffer = leer_de_memoria(dir_fisica, tamanio_a_leer);
    pthread_mutex_unlock(&mutex_procesos);
    pthread_mutex_unlock(&mutex_memoria);

    if (!buffer) {
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    log_info(logger, "## PID: %u - Lectura - Dir. Física: %u - Tamaño: %u", pid, dir_fisica, tamanio_a_leer);
    t_paquete* lectura = crear_paquete(LECTURA_STDOUT);
    agregar_a_paquete(lectura, &pid, sizeof(uint32_t));
    agregar_a_paquete(lectura, &tamanio_a_leer, sizeof(uint32_t));
    agregar_a_paquete(lectura, buffer, tamanio_a_leer);
    free(buffer);
    enviar_paquete(lectura, socket_cliente);
    eliminar_paquete(lectura);
}



void op_escribir_memoria(int socket_cliente, t_paquete* paquete) {
    int offset = 0;

    uint32_t pid;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    uint32_t dir_fisica;
    memcpy(&dir_fisica, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    uint32_t tamanio_a_escribir;
    memcpy(&tamanio_a_escribir, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    void* datos_a_escribir = paquete->buffer->stream + offset;
    
    pthread_mutex_lock(&mutex_memoria);
    pthread_mutex_lock(&mutex_procesos);

    t_proceso_km* proc = buscar_proceso(pid);
    if (!proc) {
        pthread_mutex_unlock(&mutex_procesos);
        pthread_mutex_unlock(&mutex_memoria);
        log_error(logger, "## PID: %u - No encontrado para escritura STDIN", pid);
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    t_segmento* seg = buscar_segmento(proc, dir_fisica);

    if (!seg) {
        pthread_mutex_unlock(&mutex_procesos);
        pthread_mutex_unlock(&mutex_memoria);
        log_error(logger, "## Dirección inválida, no existe segmento en esa dirección");
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    // Verificar que no se excede el límite del segmento
    if (dir_fisica + tamanio_a_escribir > seg->base + seg->limite) {
        pthread_mutex_unlock(&mutex_procesos);
        pthread_mutex_unlock(&mutex_memoria);
        log_error(logger, "## Escritura STDIN excede los límites del segmento");
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    pthread_mutex_unlock(&mutex_procesos);

    // Escribir en los Memory Sticks
    if (!escribir_en_memoria(dir_fisica, datos_a_escribir, tamanio_a_escribir)) {
        pthread_mutex_unlock(&mutex_memoria);

        log_error(logger, "## PID: %u - Error escribiendo memoria - Dir. Física: %u - Tamaño: %u", pid, dir_fisica, tamanio_a_escribir);

        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    pthread_mutex_unlock(&mutex_memoria);

    log_info(logger, "## PID: %u - Escritura - Dir. Física: %u - Tamaño: %u", pid, dir_fisica, tamanio_a_escribir);

    t_paquete* resp = crear_paquete(MEMORIA_OK);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}



void op_finalizar_proceso(int socket_cliente, t_paquete* paquete){
    int offset = 0;

    uint32_t pid;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    pthread_mutex_lock(&mutex_memoria);
    pthread_mutex_lock(&mutex_procesos);

    t_proceso_km* proc = buscar_proceso(pid);

    if (!proc) {
        pthread_mutex_unlock(&mutex_procesos);
        pthread_mutex_unlock(&mutex_memoria);
        log_error(logger, "## PID: %u - No encontrado para finalizar", pid);
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    // Liberar cada segmento → crear huecos y actualizar memoria libre
    pthread_mutex_lock(&mutex_huecos);
    for (int i = 0; i < list_size(proc->tabla_segmentos); i++) {
        t_segmento* seg = list_get(proc->tabla_segmentos, i);

        t_hueco* hueco = malloc(sizeof(t_hueco));
        hueco->base = seg->base;
        hueco->tamanio = seg->limite;
        list_add(tabla_huecos, hueco);

        memoria_libre_total += seg->limite;
    }

    consolidar_huecos(tabla_huecos);
    pthread_mutex_unlock(&mutex_huecos);

    // Eliminar el proceso de la lista y liberar todas sus estructuras
    list_remove_element(lista_procesos, proc);
    liberar_proceso(proc);

    pthread_mutex_unlock(&mutex_procesos);
    pthread_mutex_unlock(&mutex_memoria);

    log_info(logger, "## PID: %u - Proceso Finalizado", pid);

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

    if (tamanio > segment_max_size) {

        log_error(logger, "## PID: %u - MEM_ALLOC rechazado. Tamaño solicitado: %u - Máximo permitido: %u", pid, tamanio, segment_max_size);

        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);

        return;
    }

    // Tomamos mutex_memoria para bloquear otras asignaciones/liberaciones
    pthread_mutex_lock(&mutex_memoria);
    pthread_mutex_lock(&mutex_procesos);

    t_proceso_km* proc = buscar_proceso(pid);

    if (!proc) {
        pthread_mutex_unlock(&mutex_procesos);
        pthread_mutex_unlock(&mutex_memoria);
        log_error(logger, "## PID: %u - Proceso inexistente para MEM_ALLOC", pid);
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    // Buscar hueco
    pthread_mutex_lock(&mutex_huecos);
    t_hueco* hueco = buscar_hueco(tamanio);

    if (hueco) {
        // Hay hueco contiguo → asignar
        t_segmento* seg = malloc(sizeof(t_segmento));
        seg->id_segmento = id_segmento;
        seg->base        = hueco->base;
        seg->limite      = tamanio;

        hueco->base    += tamanio;
        hueco->tamanio -= tamanio;
        if (hueco->tamanio == 0) {
            list_remove_element(tabla_huecos, hueco);
            free(hueco);
        }
        pthread_mutex_unlock(&mutex_huecos);

        list_add(proc->tabla_segmentos, seg);
        pthread_mutex_unlock(&mutex_procesos);

        memoria_libre_total -= tamanio;
        pthread_mutex_unlock(&mutex_memoria);

        log_info(logger, "## PID: %u - Segmento Creado %u - Tamaño: %u", pid, id_segmento, tamanio);

        t_paquete* resp = crear_paquete(MEMORIA_OK);
        agregar_a_paquete(resp, &seg->base,   sizeof(uint32_t));
        agregar_a_paquete(resp, &seg->limite, sizeof(uint32_t));
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);

    } else if (memoria_libre_total >= tamanio) {
        // No hay hueco contiguo pero hay espacio total → compactar

        pthread_mutex_unlock(&mutex_huecos);
        pthread_mutex_unlock(&mutex_procesos);
        // mutex_memoria sigue tomado para bloquear otros alloc/free

        // Avisar al KS que necesitamos compactar
        pthread_mutex_lock(&mutex_socket_ks);
        t_paquete* aviso = crear_paquete(INICIAR_COMPACTACION);
        enviar_paquete(aviso, socket_kernel_scheduler);
        eliminar_paquete(aviso);
        pthread_mutex_unlock(&mutex_socket_ks);

        // Esperar confirmación del KS de que desalojó las CPUs
        t_paquete* confirmacion = recibir_paquete(socket_cliente);

        if (!confirmacion) {
            pthread_mutex_unlock(&mutex_memoria);
            log_error(logger, "## Kernel Scheduler desconectado durante la compactacion");
            return;
        }

        if (confirmacion->codigo_operacion != CPUS_DESALOJADAS) {
            log_error(logger, "## Se esperaba CPUS_DESALOJADAS y se recibio la operacion %d", confirmacion->codigo_operacion);
            eliminar_paquete(confirmacion);
            pthread_mutex_unlock(&mutex_memoria);

            t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
            enviar_paquete(resp, socket_cliente);
            eliminar_paquete(resp);
            return;
        }

        eliminar_paquete(confirmacion);

        // Compactar
        log_info(logger, "## Inicio de compactación");
        usleep(compaction_delay_ms * 1000);
        if (!compactar_memoria()) {
            pthread_mutex_unlock(&mutex_memoria);

            log_error(logger, "## Error durante compactación - Memoria corrupta");

            pthread_mutex_lock(&mutex_socket_ks);
            t_paquete* aviso_corrupcion = crear_paquete(MEMORIA_CORRUPTA);
            enviar_paquete(aviso_corrupcion, socket_kernel_scheduler);
            eliminar_paquete(aviso_corrupcion);
            pthread_mutex_unlock(&mutex_socket_ks);

            return;
        }
        log_info(logger, "## Fin de compactación");

        // Avisar al KS que terminó
        pthread_mutex_lock(&mutex_socket_ks);
        t_paquete* fin = crear_paquete(FIN_COMPACTACION);
        enviar_paquete(fin, socket_kernel_scheduler);
        eliminar_paquete(fin);
        pthread_mutex_unlock(&mutex_socket_ks);

        // Buscar hueco después de compactar
        pthread_mutex_lock(&mutex_huecos);
        t_hueco* hueco_nuevo = buscar_hueco(tamanio);

        if (!hueco_nuevo) {
            pthread_mutex_unlock(&mutex_huecos);
            pthread_mutex_unlock(&mutex_memoria);
            log_error(logger, "## PID: %u - Sin hueco después de compactar", pid);
            t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
            enviar_paquete(resp, socket_cliente);
            eliminar_paquete(resp);
            return;
        }

        t_segmento* seg = malloc(sizeof(t_segmento));
        seg->id_segmento = id_segmento;
        seg->base        = hueco_nuevo->base;
        seg->limite      = tamanio;

        hueco_nuevo->base    += tamanio;
        hueco_nuevo->tamanio -= tamanio;
        if (hueco_nuevo->tamanio == 0) {
            list_remove_element(tabla_huecos, hueco_nuevo);
            free(hueco_nuevo);
        }
        pthread_mutex_unlock(&mutex_huecos);

        pthread_mutex_lock(&mutex_procesos);
        proc = buscar_proceso(pid); // re-buscar porque puede haber desaparecido
        if (!proc) {
            pthread_mutex_unlock(&mutex_procesos);
            pthread_mutex_unlock(&mutex_memoria);
            free(seg);
            log_error(logger, "## PID: %u - Proceso desapareció durante compactación", pid);
            t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
            enviar_paquete(resp, socket_cliente);
            eliminar_paquete(resp);
            return;
        }
        list_add(proc->tabla_segmentos, seg);
        pthread_mutex_unlock(&mutex_procesos);

        memoria_libre_total -= tamanio;
        pthread_mutex_unlock(&mutex_memoria);

        log_info(logger, "## PID: %u - Segmento Creado %u - Tamaño: %u", pid, id_segmento, tamanio);

        pthread_mutex_lock(&mutex_socket_ks);
        t_paquete* resp = crear_paquete(MEMORIA_OK);
        agregar_a_paquete(resp, &seg->base,   sizeof(uint32_t));
        agregar_a_paquete(resp, &seg->limite, sizeof(uint32_t));
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        pthread_mutex_unlock(&mutex_socket_ks);

    } else {
        // No hay espacio suficiente
        pthread_mutex_unlock(&mutex_huecos);
        pthread_mutex_unlock(&mutex_procesos);
        pthread_mutex_unlock(&mutex_memoria);
        log_error(logger, "## PID: %u - Sin espacio para segmento de tamaño %u", pid, tamanio);
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
    }

}


void op_mem_free(int socket_cliente, t_paquete* paquete){
    int offset = 0;

    uint32_t pid;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    uint32_t id_segmento;
    memcpy(&id_segmento, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    pthread_mutex_lock(&mutex_memoria);
    pthread_mutex_lock(&mutex_procesos);

    t_proceso_km* proc = buscar_proceso(pid);

    if (!proc) {
        pthread_mutex_unlock(&mutex_procesos);
        pthread_mutex_unlock(&mutex_memoria);
        log_error(logger, "## PID: %u - Proceso inexistente para MEM_FREE", pid);
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    // Buscar el segmento en la tabla del proceso
    t_segmento* seg = NULL;
    int indice = -1;

    for (int i = 0; i < list_size(proc->tabla_segmentos); i++) {

        t_segmento* s = list_get(proc->tabla_segmentos, i);

        if (s->id_segmento == id_segmento) {
            seg = s;
            indice = i;
            break;
        }
    }

    if (!seg) {
        pthread_mutex_unlock(&mutex_procesos);
        pthread_mutex_unlock(&mutex_memoria);
        log_error(logger, "## PID: %u - Segmento %u inexistente", pid, id_segmento);
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    // Guardar base y limite antes de liberar
    uint32_t base_liberada   = seg->base;
    uint32_t tamanio_liberado = seg->limite;

    // Eliminar el segmento de la tabla del proceso
    list_remove(proc->tabla_segmentos, indice);
    free(seg);

    pthread_mutex_unlock(&mutex_procesos);

    // Crear un nuevo hueco con el espacio liberado
    t_hueco* hueco = malloc(sizeof(t_hueco));
    hueco->base    = base_liberada;
    hueco->tamanio = tamanio_liberado;

    pthread_mutex_lock(&mutex_huecos);
    list_add(tabla_huecos, hueco);
    consolidar_huecos(tabla_huecos);
    pthread_mutex_unlock(&mutex_huecos);

    // Actualizar memoria libre
    memoria_libre_total += tamanio_liberado;

    pthread_mutex_unlock(&mutex_memoria);

    log_info(logger, "## PID: %u - Segmento %u eliminado - Tamaño liberado: %u", pid, id_segmento, tamanio_liberado);

    t_paquete* resp = crear_paquete(MEMORIA_OK);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);

}


void op_suspender_proceso(int socket_cliente, t_paquete* paquete){
    int offset = 0;

    uint32_t pid;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    pthread_mutex_lock(&mutex_memoria);
    pthread_mutex_lock(&mutex_procesos);

    t_proceso_km* proc = buscar_proceso(pid);
    if (!proc) {
        pthread_mutex_unlock(&mutex_procesos);
        pthread_mutex_unlock(&mutex_memoria);
        log_error(logger, "## PID: %u - No encontrado para suspender", pid);
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    // Calcular bloques totales necesarios para todos los segmentos
    uint32_t bloques_necesarios = 0;
    for (int i = 0; i < list_size(proc->tabla_segmentos); i++) {
        t_segmento* seg = list_get(proc->tabla_segmentos, i);
        bloques_necesarios += (seg->limite + swap_block_size - 1) / swap_block_size;
    }

    // Tomar el mutex y verificar + reservar bloques
    pthread_mutex_lock(&mutex_bloques_swap);

    if (list_size(lista_bloques_libres_swap) < bloques_necesarios) {
        pthread_mutex_unlock(&mutex_bloques_swap);
        pthread_mutex_unlock(&mutex_procesos);
        pthread_mutex_unlock(&mutex_memoria);
        log_error(logger, "## PID: %u - No hay suficiente espacio en SWAP", pid);
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    // Reservar todos los bloques necesarios de una vez
    t_list* bloques_reservados = list_create();
    for (int i = 0; i < bloques_necesarios; i++) {
        uint32_t* nro_bloque = list_remove(lista_bloques_libres_swap, 0);
        list_add(bloques_reservados, nro_bloque);
    }

    pthread_mutex_unlock(&mutex_bloques_swap);

    t_list* segmentos_swap_temporales = list_create();
    bool error_swap = false;

    // Mover de a 1 segmento al SWAP
    for (int i = 0; i < list_size(proc->tabla_segmentos) && !error_swap; i++){
        t_segmento* seg = list_get(proc->tabla_segmentos, i);

        uint32_t cant_bloques = (seg->limite + swap_block_size - 1) / swap_block_size;

        // Crear entrada en tabla_swap temporal
        t_segmento_swap* seg_swap = malloc(sizeof(t_segmento_swap));
        seg_swap->pid = pid;
        seg_swap->id_segmento = seg->id_segmento;
        seg_swap->tamanio = seg->limite;
        seg_swap->bloques = list_create();

        list_add(segmentos_swap_temporales, seg_swap);

        void* buffer = leer_de_memoria(seg->base, seg->limite);

        if (!buffer) {
            log_error(logger, "## PID: %u - Error leyendo memoria para suspender segmento %u", pid, seg->id_segmento);
            error_swap = true;
            break;
        }

        // Escribir de a 1 bloque en el SWAP
        for (uint32_t j = 0; j < cant_bloques; j++){
            uint32_t* nro_bloque = list_remove(bloques_reservados, 0);
            list_add(seg_swap->bloques, nro_bloque);

            // Calcular cuantos bytes van en este bloque
            uint32_t bytes_offset  = j * swap_block_size;
            uint32_t bytes_a_escribir = (seg->limite - bytes_offset < swap_block_size) ? seg->limite - bytes_offset : swap_block_size;
            
            // Armar buffer del tamaño de un bloque (rellenar con 0 si es el ultimo)
            void* bloque_buffer = calloc(1, swap_block_size);
            memcpy(bloque_buffer, (char*)buffer + bytes_offset, bytes_a_escribir);

            // Mandar al SWAP
            pthread_mutex_lock(&mutex_socket_swap);
            t_paquete* pedido = crear_paquete(ESCRIBIR_BLOQUE);
            agregar_a_paquete(pedido, nro_bloque,   sizeof(uint32_t));
            agregar_a_paquete(pedido, bloque_buffer, swap_block_size);
            enviar_paquete(pedido, socket_swap);
            eliminar_paquete(pedido);

            // Esperar confirmacion
            t_paquete* resp_swap = recibir_paquete(socket_swap);
            pthread_mutex_unlock(&mutex_socket_swap);

            if (!resp_swap || resp_swap->codigo_operacion != MEMORIA_OK) {
                log_error(logger, "## PID: %u - Error escribiendo bloque %u en SWAP", pid, *nro_bloque);

                if (resp_swap) {
                    eliminar_paquete(resp_swap);
                }

                free(bloque_buffer);
                error_swap = true;
                break;
            }

            eliminar_paquete(resp_swap);
            free(bloque_buffer);

            log_info(logger, "## Escritura del bloque: %u", *nro_bloque);
        }

        free(buffer);
    }

    if (error_swap) {
        pthread_mutex_lock(&mutex_bloques_swap);

        while (list_size(bloques_reservados) > 0) {
            uint32_t* nro_bloque = list_remove(bloques_reservados, 0);
            list_add(lista_bloques_libres_swap, nro_bloque);
        }

        for (int i = 0; i < list_size(segmentos_swap_temporales); i++) {
            t_segmento_swap* seg_swap = list_get(segmentos_swap_temporales, i);

            while (list_size(seg_swap->bloques) > 0) {
                uint32_t* nro_bloque = list_remove(seg_swap->bloques, 0);
                list_add(lista_bloques_libres_swap, nro_bloque);
            }
        }

        pthread_mutex_unlock(&mutex_bloques_swap);

        list_destroy(bloques_reservados);

        while (list_size(segmentos_swap_temporales) > 0) {
            t_segmento_swap* seg_swap = list_remove(segmentos_swap_temporales, 0);
            list_destroy(seg_swap->bloques);
            free(seg_swap);
        }

        list_destroy(segmentos_swap_temporales);

        pthread_mutex_unlock(&mutex_procesos);
        pthread_mutex_unlock(&mutex_memoria);

        log_error(logger, "## PID: %u - No se pudo suspender el proceso por error de SWAP", pid);

        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    list_destroy(bloques_reservados);

    // Agregar a tabla_swap recien cuando todo el SWAP salio bien
    pthread_mutex_lock(&mutex_swap);

    while (list_size(segmentos_swap_temporales) > 0) {
        t_segmento_swap* seg_swap = list_remove(segmentos_swap_temporales, 0);
        list_add(tabla_swap, seg_swap);
    }

    pthread_mutex_unlock(&mutex_swap);
    list_destroy(segmentos_swap_temporales);

    // Liberar los segmentos de memoria una vez copiados todos
    for (int i = 0; i < list_size(proc->tabla_segmentos); i++) {
        t_segmento* seg = list_get(proc->tabla_segmentos, i);

        uint32_t base_liberada   = seg->base;
        uint32_t tamanio_liberado = seg->limite;

        t_hueco* hueco = malloc(sizeof(t_hueco));
        hueco->base    = base_liberada;
        hueco->tamanio = tamanio_liberado;

        pthread_mutex_lock(&mutex_huecos);
        list_add(tabla_huecos, hueco);
        consolidar_huecos(tabla_huecos);
        pthread_mutex_unlock(&mutex_huecos);

        memoria_libre_total += tamanio_liberado;
    }

    // Vaciar la tabla de segmentos del proceso (ya estan en SWAP)
    list_destroy_and_destroy_elements(proc->tabla_segmentos, free);
    proc->tabla_segmentos = list_create();

    pthread_mutex_unlock(&mutex_procesos);
    pthread_mutex_unlock(&mutex_memoria);

    log_info(logger, "## PID: %u - Proceso Suspendido", pid);

    t_paquete* resp = crear_paquete(MEMORIA_OK);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}


void op_des_suspender_proceso(int socket_cliente, t_paquete* paquete){
    int offset = 0;

    uint32_t pid;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    pthread_mutex_lock(&mutex_memoria);
    pthread_mutex_lock(&mutex_procesos);                //CAPAZ CONVIENE ACHICAR SECCION CRITICA, ES IMPORTANTE ESO

    t_proceso_km* proc = buscar_proceso(pid);
    if (!proc) {
        pthread_mutex_unlock(&mutex_procesos);
        pthread_mutex_unlock(&mutex_memoria);
        log_error(logger, "## PID: %u - No encontrado para des-suspender", pid);
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    // Buscar todos los segmentos del proceso en tabla_swap
    pthread_mutex_lock(&mutex_swap);
    t_list* segs_swap_proceso = list_create();
    for (int i = 0; i < list_size(tabla_swap); i++) {
        t_segmento_swap* seg_swap = list_get(tabla_swap, i);
        if (seg_swap->pid == pid) {
            list_add(segs_swap_proceso, seg_swap);
        }
    }
    pthread_mutex_unlock(&mutex_swap);

    // Verificar y reservar huecos para todos los segmentos
    t_list* huecos_reservados = list_create(); // lista de t_hueco* ya asignados
    bool hay_espacio = true;

    pthread_mutex_lock(&mutex_huecos);
    for (int i = 0; i < list_size(segs_swap_proceso); i++) {
        t_segmento_swap* seg_swap = list_get(segs_swap_proceso, i);
        t_hueco* hueco = buscar_hueco(seg_swap->tamanio);

        if (!hueco) {
            hay_espacio = false;
            break;
        }

        // Reservar el hueco: crear uno nuevo con lo que se va a usar
        // y actualizar el hueco original
        t_hueco* hueco_reservado = malloc(sizeof(t_hueco));
        hueco_reservado->base    = hueco->base;
        hueco_reservado->tamanio = seg_swap->tamanio;

        // Reducir o eliminar el hueco original
        hueco->base    += seg_swap->tamanio;
        hueco->tamanio -= seg_swap->tamanio;
        if (hueco->tamanio == 0) {
            list_remove_element(tabla_huecos, hueco);
            free(hueco);
        }

        list_add(huecos_reservados, hueco_reservado);
    }

    if (!hay_espacio) {
        // Devolver todos los huecos reservados a la tabla
        for (int i = 0; i < list_size(huecos_reservados); i++) {
            t_hueco* h = list_get(huecos_reservados, i);
            list_add(tabla_huecos, h);
        }
        
        consolidar_huecos(tabla_huecos);
        
        pthread_mutex_unlock(&mutex_huecos);
        pthread_mutex_unlock(&mutex_procesos);
        pthread_mutex_unlock(&mutex_memoria);
        list_destroy(huecos_reservados);
        list_destroy(segs_swap_proceso);
        log_error(logger, "## PID: %u - No hay espacio para des-suspender", pid);
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    pthread_mutex_unlock(&mutex_huecos);

    // Restaurar cada segmento
    for (int i = 0; i < list_size(segs_swap_proceso); i++){
        t_segmento_swap* seg_swap = list_get(segs_swap_proceso, i);

        // Leer todos los bloques del segmento desde SWAP
        void* buffer = calloc(1, seg_swap->tamanio);
        uint32_t bytes_leidos = 0;

        for (int j = 0; j < list_size(seg_swap->bloques); j++){
            uint32_t* nro_bloque = list_get(seg_swap->bloques, j);

            pthread_mutex_lock(&mutex_socket_swap);
            t_paquete* pedido = crear_paquete(LEER_BLOQUE);
            agregar_a_paquete(pedido, nro_bloque, sizeof(uint32_t));
            enviar_paquete(pedido, socket_swap);
            eliminar_paquete(pedido);

            t_paquete* resp_swap = recibir_paquete(socket_swap);
            pthread_mutex_unlock(&mutex_socket_swap);

            if (!resp_swap || resp_swap->codigo_operacion != MEMORIA_OK) {
                if (resp_swap) eliminar_paquete(resp_swap);
                free(buffer);
                pthread_mutex_lock(&mutex_huecos);

                while (list_size(huecos_reservados) > 0) {
                    t_hueco* h = list_remove(huecos_reservados, 0);
                    list_add(tabla_huecos, h);
                }

                consolidar_huecos(tabla_huecos);
                pthread_mutex_unlock(&mutex_huecos);

                list_destroy(segs_swap_proceso);
                list_destroy(huecos_reservados);
                pthread_mutex_unlock(&mutex_procesos);
                pthread_mutex_unlock(&mutex_memoria);
                log_error(logger, "## Error leyendo bloque %u del SWAP al des-suspender. Estado inconsistente, el proceso quedó parcialmente restaurado", *nro_bloque);
                t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                return;
            }

            // Calcular cuántos bytes van en este bloque
            uint32_t bytes_en_bloque = (seg_swap->tamanio - bytes_leidos < swap_block_size)
                                        ? seg_swap->tamanio - bytes_leidos
                                        : swap_block_size;

            memcpy((char*)buffer + bytes_leidos, resp_swap->buffer->stream, bytes_en_bloque);
            eliminar_paquete(resp_swap);
            bytes_leidos += bytes_en_bloque;
        }

        //Usar huecos previamente reservados
        t_hueco* hueco_reservado = list_remove(huecos_reservados, 0);

        t_segmento* seg = malloc(sizeof(t_segmento));
        seg->id_segmento = seg_swap->id_segmento;
        seg->base        = hueco_reservado->base;
        seg->limite      = seg_swap->tamanio;

        // Escribir el segmento en memoria principal
        if (!escribir_en_memoria(seg->base, buffer, seg->limite)) {
            free(buffer);
            free(seg);

            pthread_mutex_lock(&mutex_huecos);
            list_add(tabla_huecos, hueco_reservado);

            while (list_size(huecos_reservados) > 0) {
                t_hueco* h = list_remove(huecos_reservados, 0);
                list_add(tabla_huecos, h);
            }

            consolidar_huecos(tabla_huecos);
            pthread_mutex_unlock(&mutex_huecos);

            list_destroy(segs_swap_proceso);
            list_destroy(huecos_reservados);

            pthread_mutex_unlock(&mutex_procesos);
            pthread_mutex_unlock(&mutex_memoria);

            log_error(logger, "## PID: %u - Error escribiendo segmento %u al des-suspender", pid, seg_swap->id_segmento);

            t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
            enviar_paquete(resp, socket_cliente);
            eliminar_paquete(resp);
            return;
        }

        free(buffer);
        free(hueco_reservado);

        // Agregar el segmento a la tabla del proceso
        list_add(proc->tabla_segmentos, seg);
        memoria_libre_total -= seg->limite;

        // Liberar los bloques de SWAP
        pthread_mutex_lock(&mutex_bloques_swap);
        while (list_size(seg_swap->bloques) > 0) {
            uint32_t* nro_bloque = list_remove(seg_swap->bloques, 0);
            list_add(lista_bloques_libres_swap, nro_bloque);
        }
        pthread_mutex_unlock(&mutex_bloques_swap);

        // Eliminar de tabla_swap
        pthread_mutex_lock(&mutex_swap);
        list_remove_element(tabla_swap, seg_swap);
        list_destroy(seg_swap->bloques);
        free(seg_swap);
        pthread_mutex_unlock(&mutex_swap);

        log_info(logger, "## PID: %u - Segmento %u restaurado desde SWAP", pid, seg->id_segmento);
    }

    list_destroy(segs_swap_proceso);
    list_destroy(huecos_reservados);

    pthread_mutex_unlock(&mutex_procesos);
    pthread_mutex_unlock(&mutex_memoria);

    log_info(logger, "## PID: %u - Proceso Des-suspendido, reestaurado en memoria", pid);

    t_paquete* resp = crear_paquete(MEMORIA_OK);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}

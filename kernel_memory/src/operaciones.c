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


    if (instruction_delay_ms > 0){
        usleep(instruction_delay_ms);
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



void op_leer_memoria(int socket_cliente, t_paquete* paquete) {   //Operacion de STDOUT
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

    t_paquete* lectura = crear_paquete(LECTURA_STDOUT);
    agregar_a_paquete(lectura, buffer, tamanio_a_leer);
    free(buffer);
    enviar_paquete(lectura, socket_cliente);
    eliminar_paquete(lectura);
}



void op_escribir_memoria(int socket_cliente, t_paquete* paquete) {   //FALTA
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
    escribir_en_memoria(dir_fisica, datos_a_escribir, tamanio_a_escribir);

    pthread_mutex_unlock(&mutex_memoria);

    log_info(logger, "## PID: %u - Escritura - Dir. Física: %u - Tamaño: %u", pid, dir_fisica, tamanio_a_escribir);

    t_paquete* resp = crear_paquete(MEMORIA_OK);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}

void op_espacio_libre(int socket_cliente, t_paquete* paquete) {     //FALTA   (CREO QUE NO ES NECESARIA, era para el checkpoint 2)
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

    // Buscamos el proceso con el mutex tomado para que no desaparezca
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
        pthread_mutex_lock(&mutex_compactacion);
        pthread_cond_wait(&cond_compactacion, &mutex_compactacion);
        pthread_mutex_unlock(&mutex_compactacion);

        // Compactar
        log_info(logger, "## Inicio de compactación");
        usleep(compaction_delay_ms);
        compactar_memoria();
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

        t_paquete* resp = crear_paquete(MEMORIA_OK);
        agregar_a_paquete(resp, &seg->base,   sizeof(uint32_t));
        agregar_a_paquete(resp, &seg->limite, sizeof(uint32_t));
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);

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
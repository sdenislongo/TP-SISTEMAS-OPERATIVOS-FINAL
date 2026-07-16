#include "funciones.h"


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
        linea[strcspn(linea, "\r\n")] = '\0';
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


void consolidar_huecos(t_list* tabla_huecos) {
    if (list_size(tabla_huecos) <= 1){
        return;
    }
    bool hubo_cambios;

    do {
        hubo_cambios = false;

        for (int i = 0; i < list_size(tabla_huecos) - 1; i++) {

            t_hueco* h1 = list_get(tabla_huecos, i);

            for (int j = i + 1; j < list_size(tabla_huecos); j++) {

                t_hueco* h2 = list_get(tabla_huecos, j);

                // h1 seguido de h2
                if (h1->base + h1->tamanio == h2->base) {

                    h1->tamanio += h2->tamanio;
                    list_remove(tabla_huecos, j);
                    free(h2);
                    hubo_cambios = true;
                    break;
                }

                // h2 seguido de h1
                if (h2->base + h2->tamanio == h1->base) {

                    h2->tamanio += h1->tamanio;
                    list_remove(tabla_huecos, i);
                    free(h1);
                    hubo_cambios = true;
                    break;
                }
            }
            if (hubo_cambios)
                break;
        }
    } while (hubo_cambios);
}



t_hueco* buscar_hueco(uint32_t tamanio) {
    t_hueco* elegido = NULL;

    for (int i = 0; i < list_size(tabla_huecos); i++) {
        t_hueco* h = list_get(tabla_huecos, i);
        if (h->tamanio < tamanio) continue;  //Continue salta a la siguiente iteración

        if (!elegido) {
            elegido = h;
            continue;
        }

        if (strcmp(allocation_strategy, "BEST") == 0) {
            // Best Fit: el más chico que entre
            if (h->tamanio < elegido->tamanio){
                elegido = h;
            }
        } else {
            // Worst Fit: el más grande
            if (h->tamanio > elegido->tamanio){
                elegido = h;
            }
        }
    }
    return elegido;
}


uint32_t espacio_libre_total() {
    uint32_t total = 0;
    for (int i = 0; i < list_size(tabla_huecos); i++) {
        t_hueco* h = list_get(tabla_huecos, i);
        total += h->tamanio;
    }
    return total;
}

bool comparar_base(void* a, void* b) {
    t_segmento* s1 = (t_segmento*)a;
    t_segmento* s2 = (t_segmento*)b;
    return s1->base < s2->base;
}



bool compactar_memoria() {
    uint32_t cursor = 0;

    pthread_mutex_lock(&mutex_procesos);
    pthread_mutex_lock(&mutex_huecos);

    // Primero recolecto todos los segmentos de todos los procesos
    t_list* todos_los_segmentos = list_create();
    for (int i = 0; i < list_size(lista_procesos); i++) {
        t_proceso_km* proc = list_get(lista_procesos, i);
        for (int j = 0; j < list_size(proc->tabla_segmentos); j++) {
            list_add(todos_los_segmentos, list_get(proc->tabla_segmentos, j));
        }
    }

    // Ordenar por base de menor a mayor
    list_sort(todos_los_segmentos, (void*)comparar_base);

    // Ahora compactar en orden correcto
    for (int i = 0; i < list_size(todos_los_segmentos); i++) {
        t_segmento* seg = list_get(todos_los_segmentos, i);
        if (seg->base != cursor) {
            if (!mover_segmento(seg->base, cursor, seg->limite)) {
                log_error(logger, "Error compactando segmento desde base %u hacia base %u", seg->base, cursor);
                list_destroy(todos_los_segmentos);
                pthread_mutex_unlock(&mutex_huecos);
                pthread_mutex_unlock(&mutex_procesos);
                return false;
            }
            seg->base = cursor;
        }
        cursor += seg->limite;
    }

    list_destroy(todos_los_segmentos); // solo destruir la lista, no los elementos

    // Reconstruir tabla de huecos
    list_destroy_and_destroy_elements(tabla_huecos, free);
    tabla_huecos = list_create();

    if (cursor < memoria_total) {
        t_hueco* hueco = malloc(sizeof(t_hueco));
        hueco->base    = cursor;
        hueco->tamanio = memoria_total - cursor;
        list_add(tabla_huecos, hueco);
    }
    pthread_mutex_unlock(&mutex_huecos);
    pthread_mutex_unlock(&mutex_procesos);
    return true;
}


// Mueve datos de una base a otra en los Memory Sticks
bool mover_segmento(uint32_t base_origen, uint32_t base_destino, uint32_t tamanio) {
    // Leer del origen
    void* buffer = leer_de_memoria(base_origen, tamanio);

    if (!buffer){
        log_error(logger, "Error al leer segmento desde base %u", base_origen);
        return false;
    }

    // Escribir en el destino
    if (!escribir_en_memoria(base_destino, buffer, tamanio)) {
        log_error(logger, "Error al escribir segmento en base %u", base_destino);
        free(buffer);
        return false;
    }

    free(buffer);
    return true;
}


// Devuelve el Memory Stick al que pertenece una dirección física global
t_memory_stick* buscar_memory_stick(uint32_t dir_fisica_global) {
    for (int i = 0; i < list_size(lista_memory_sticks); i++) {

        t_memory_stick* ms = list_get(lista_memory_sticks, i);

        uint32_t inicio = ms->base_global;
        uint32_t fin    = inicio + ms->tamanio;

        if (dir_fisica_global >= inicio && dir_fisica_global < fin) {
            return ms;
        }
    }
    return NULL;
}

t_segmento* buscar_segmento(t_proceso_km* proc, uint32_t dir_fisica){   //Para op_leer_memoria y op_ecribir_memoria
    for(int i = 0; i < list_size(proc->tabla_segmentos); i++){
        t_segmento* seg = list_get(proc->tabla_segmentos, i);

        uint32_t inicio = seg->base;
        uint32_t fin    = inicio + seg->limite;

        if(inicio <= dir_fisica && dir_fisica < fin){
            return seg;
        }
    }
    return NULL;
}



void* leer_de_memoria(uint32_t base_global, uint32_t tamanio) {
    void* buffer = malloc(tamanio);
    uint32_t bytes_leidos = 0;

    while (bytes_leidos < tamanio) {
        uint32_t dir_actual = base_global + bytes_leidos;

        pthread_mutex_lock(&mutex_memory_sticks);

        t_memory_stick* ms = buscar_memory_stick(dir_actual);

        if (!ms) {
            pthread_mutex_unlock(&mutex_memory_sticks);
            log_error(logger, "No se encontró Memory Stick para dirección %u", dir_actual);
            free(buffer);
            return NULL;
        }

        int socket_ms = ms->socket;
        uint32_t base_ms = ms->base_global;
        uint32_t tamanio_ms = ms->tamanio;
        int id_ms = ms->id;

        pthread_mutex_unlock(&mutex_memory_sticks);

        // Dirección local dentro del MS
        uint32_t dir_local = dir_actual - base_ms;

        // Cuántos bytes puedo leer de este MS sin pasarme
        uint32_t bytes_disponibles = tamanio_ms - dir_local;
        uint32_t bytes_a_leer = (tamanio - bytes_leidos < bytes_disponibles) ? tamanio - bytes_leidos : bytes_disponibles;

        // Mandar pedido de lectura al MS
        t_paquete* pedido = crear_paquete(LEER_MS);
        agregar_a_paquete(pedido, &dir_local,    sizeof(uint32_t));
        agregar_a_paquete(pedido, &bytes_a_leer, sizeof(uint32_t));
        enviar_paquete(pedido, socket_ms);
        eliminar_paquete(pedido);

        // Recibir respuesta
        t_paquete* respuesta = recibir_paquete(socket_ms);
        if (!respuesta || respuesta->codigo_operacion != MEMORIA_OK) {
            log_error(logger, "Error al leer del Memory Stick %d", id_ms);
            free(buffer);
            return NULL;
        }

        if (respuesta->buffer->size != bytes_a_leer){
            log_error(logger, "Error al leer tamaño del Memory Stick %d", id_ms);
            eliminar_paquete(respuesta);
            free(buffer);
            return NULL;
        }

        memcpy((char*)buffer + bytes_leidos, respuesta->buffer->stream, bytes_a_leer);
        eliminar_paquete(respuesta);

        bytes_leidos += bytes_a_leer;
    }

    return buffer;
}



bool escribir_en_memoria(uint32_t base_destino, void* datos, uint32_t tamanio) {
    uint32_t bytes_escritos = 0;

    while (bytes_escritos < tamanio) {
        uint32_t dir_actual = base_destino + bytes_escritos;

        pthread_mutex_lock(&mutex_memory_sticks);
        t_memory_stick* ms = buscar_memory_stick(dir_actual);
        

        if (!ms) {
            pthread_mutex_unlock(&mutex_memory_sticks);
            log_error(logger, "No se encontró Memory Stick para dirección %u", dir_actual);
            return false;
        }

        int socket_ms = ms->socket;
        int id_ms = ms->id;
        uint32_t base_ms = ms->base_global;
        uint32_t tamanio_ms = ms->tamanio;

        pthread_mutex_unlock(&mutex_memory_sticks);

        uint32_t dir_local = dir_actual - base_ms;

        uint32_t bytes_disponibles = tamanio_ms - dir_local;
        uint32_t bytes_a_escribir = (tamanio - bytes_escritos < bytes_disponibles)
                                    ? tamanio - bytes_escritos
                                    : bytes_disponibles;

        // Mandar pedido de escritura al MS
        t_paquete* pedido = crear_paquete(ESCRIBIR_MS);
        agregar_a_paquete(pedido, &dir_local,       sizeof(uint32_t));
        agregar_a_paquete(pedido, &bytes_a_escribir, sizeof(uint32_t));
        agregar_a_paquete(pedido, (char*)datos + bytes_escritos, bytes_a_escribir);
        enviar_paquete(pedido, socket_ms);
        eliminar_paquete(pedido);

        // Recibir confirmación
        t_paquete* respuesta = recibir_paquete(socket_ms);
        if (!respuesta || respuesta->codigo_operacion != MEMORIA_OK) {
            log_error(logger, "Error al escribir en Memory Stick %d", id_ms);
            if (respuesta) eliminar_paquete(respuesta);
            return false;
        }
        eliminar_paquete(respuesta);

        bytes_escritos += bytes_a_escribir;
    }

    return true;
}


void enviar_lista_ms(int socket_cpu) {
    t_paquete* paquete = crear_paquete(LISTA_MS);

    pthread_mutex_lock(&mutex_memory_sticks);
    uint32_t cant_ms = list_size(lista_memory_sticks);
    agregar_a_paquete(paquete, &cant_ms, sizeof(uint32_t));

    for (int i = 0; i < cant_ms; i++) {
        t_memory_stick* ms = list_get(lista_memory_sticks, i);
        uint32_t len_ip     = strlen(ms->ip) +1;
        uint32_t len_puerto = strlen(ms->puerto) +1;

        agregar_a_paquete(paquete, &ms->id,          sizeof(int));
        agregar_a_paquete(paquete, &ms->base_global, sizeof(uint32_t));
        agregar_a_paquete(paquete, &ms->tamanio,     sizeof(uint32_t));
        agregar_a_paquete(paquete, &len_ip,          sizeof(uint32_t));
        agregar_a_paquete(paquete, ms->ip,           len_ip);
        agregar_a_paquete(paquete, &len_puerto,      sizeof(uint32_t));
        agregar_a_paquete(paquete, ms->puerto,       len_puerto);

    }
    pthread_mutex_unlock(&mutex_memory_sticks);

    enviar_paquete(paquete, socket_cpu);
    eliminar_paquete(paquete);
}

void destruir_memory_stick(void* elem) {
    t_memory_stick* ms = elem;

    free(ms->ip);
    free(ms->puerto);
    free(ms);
}

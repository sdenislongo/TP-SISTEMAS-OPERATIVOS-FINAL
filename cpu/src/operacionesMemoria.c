#include "operacionesMemoria.h"
#include <math.h>


segfaultcheck* mmu(uint32_t dir_logica, uint32_t bytes){

    segfaultcheck* returnvalue = malloc(sizeof(segfaultcheck*));
    returnvalue->hubo_segfault = false;
    returnvalue->direccion_fisica = 0;

    NUM_SEGMENTO_COMPARACION = floor(dir_logica / TAM_MAX_SEGMENTO);
    uint32_t desplazamiento_segmento = dir_logica % TAM_MAX_SEGMENTO;

    pthread_mutex_lock(&mutex_lista_segmentos);
    t_segmento* segmento = list_find(lista_de_segmentos, encontrar_segmento);
    pthread_mutex_unlock(&mutex_lista_segmentos);
    if(segmento == NULL){
        segfault("Segmento Inexistente");
        returnvalue->hubo_segfault = true;
        return returnvalue;
    }
    
    uint32_t dir_fisica = segmento->base + desplazamiento_segmento;
    returnvalue->direccion_fisica = dir_fisica;

    char strdir[20];
    char strreason[50];
    char* strsegfault = malloc(70);
    strcpy(strsegfault, "Acceso fuera del limite en ");

    if(dir_fisica > segmento->limite + segmento->base){
        snprintf(strdir, sizeof(strdir), "%d", dir_fisica);
        strsegfault = strcat(strreason, strdir);
        segfault(strsegfault);
        returnvalue->hubo_segfault = true;
    }
    else if (dir_fisica + bytes > segmento->limite + segmento->base){
        snprintf(strdir, sizeof(strdir), "%d", (dir_fisica + bytes));
        strsegfault = strcat(strreason, strdir);
        segfault(strsegfault);
        returnvalue->hubo_segfault = true;
    }
    return returnvalue;
}

bool encontrar_segmento(void* elem){
    t_segmento* seg = elem;
    return seg->id_segmento == NUM_SEGMENTO_COMPARACION;
    }


void segfault(char* str){
    log_error(logger, "## PID: %d - SEGMENTATION FAULT - %s", PID, str);
}

t_memory_stick* buscar_memory_stick(uint32_t dir_fisica_global) {
    pthread_mutex_lock(&mutex_lista_memoria);
    for (int i = 0; i < list_size(lista_de_memory_sticks); i++) {

        t_memory_stick* ms = list_get(lista_de_memory_sticks, i);

        uint32_t inicio = ms->base_global;
        uint32_t fin    = inicio + ms->tamanio;

        if (dir_fisica_global >= inicio && dir_fisica_global < fin) {
            return ms;
        }
    }
    pthread_mutex_unlock(&mutex_lista_memoria);
    return NULL;
}

void* leer_de_memoria(uint32_t base_global, uint32_t tamanio) {
    void* buffer = malloc(tamanio);
    uint32_t bytes_leidos = 0;

    while (bytes_leidos < tamanio) {
        uint32_t dir_actual = base_global + bytes_leidos;

        t_memory_stick* ms = buscar_memory_stick(dir_actual);

        if (!ms) {
            log_error(logger, "No se encontró Memory Stick para dirección %u", dir_actual);
            free(buffer);
            return NULL;
        }

        int socket_ms = ms->socket;
        uint32_t base_ms = ms->base_global;
        uint32_t tamanio_ms = ms->tamanio;
        int id_ms = ms->id;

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
        if (!respuesta) {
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

        t_memory_stick* ms = buscar_memory_stick(dir_actual);
    
        if (!ms) {
            log_error(logger, "No se encontró Memory Stick para dirección %u", dir_actual);
            return;
        }

        int socket_ms = ms->socket;
        int id_ms = ms->id;
        uint32_t base_ms = ms->base_global;
        uint32_t tamanio_ms = ms->tamanio;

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
        if (!respuesta) {
            log_error(logger, "Error al escribir en Memory Stick %d", id_ms);
            return false;
        }
        eliminar_paquete(respuesta);

        bytes_escritos += bytes_a_escribir;
    }
    return true;
}


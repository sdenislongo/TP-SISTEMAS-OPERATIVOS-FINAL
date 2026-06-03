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
            if (h->tamanio < elegido->tamanio)
                elegido = h;
        } else {
            // Worst Fit: el más grande
            if (h->tamanio > elegido->tamanio)
                elegido = h;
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



void compactar_memoria() {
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
            mover_segmento(seg->base, cursor, seg->limite);
            seg->base = cursor;
        }
        cursor += seg->limite;
    }

    list_destroy(todos_los_segmentos); // solo destruir la lista, no los elementos

    // Reconstruir tabla de huecos
    pthread_mutex_lock(&mutex_huecos);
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
}


// Mueve datos de una base a otra en los Memory Sticks
void mover_segmento(uint32_t base_origen, uint32_t base_destino, uint32_t tamanio) {
    // Leer del origen
    void* buffer = malloc(tamanio);
    leer_de_memoria(base_origen, tamanio, buffer);
    // Escribir en el destino
    escribir_en_memoria(base_destino, tamanio, buffer);
    free(buffer);
}
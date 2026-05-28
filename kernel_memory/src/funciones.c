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
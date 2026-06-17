#include "operacionesMemoria.h"
#include <math.h>
#include <string.h>


segfaultcheck* mmu(uint32_t dir_logica, uint32_t bytes){

    segfaultcheck* returnvalue;
    returnvalue->hubo_segfault = false;
    returnvalue->direccion_fisica = 0;

    uint32_t num_segmento = floor(dir_logica / TAM_MAX_SEGMENTO);
    uint32_t desplazamiento_segmento = dir_logica % TAM_MAX_SEGMENTO;

    bool encontrar_segmento(void* elem){
    t_segmento* seg = elem;
    return seg->id_segmento == num_segmento;
    }

    t_segmento* segmento = list_find(lista_de_segmentos, encontrar_segmento);
    if(segmento == NULL){
        segfault("Segmento Inexistente");
        returnvalue->hubo_segfault = true;
        return returnvalue;
    }
    
    uint32_t dir_fisica = segmento->base + desplazamiento_segmento;
    returnvalue->direccion_fisica = dir_fisica;

    char strdir[16];
    char strreason[50];
    char* strsegfault;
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


void segfault(char* str){
    exit_syscall();
    log_error(logger, "## PID: %d - SEGMENTATION FAULT - %s", PID, str);
}

void desalojar_cpu(){
    desalojada = true;
}

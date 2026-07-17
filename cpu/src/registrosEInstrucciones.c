#include "registrosEInstrucciones.h"
#include "operacionesMemoria.h"


void set(void *reg, const void* valor, size_t size){
    switch(size){
        case 1:
            *(uint8_t*)reg = *(uint8_t*)valor;
            break;
        case 4:
            *(uint32_t*)reg = *(uint32_t*)valor;
            break;
    }

}

void sum(void *reg_destino, void *reg_origen, size_t size_destino, size_t size_origen){
    switch(size_destino){
        case 1:
            switch(size_origen){
                case 1:
                    *(uint8_t*)reg_destino = *(uint8_t*)reg_destino + *(uint8_t*)reg_origen;
                    break;
                case 4:
                    *(uint8_t*)reg_destino = *(uint8_t*)reg_destino + *(uint32_t*)reg_origen; //podría explotar
                    break;
    }
            break;
        case 4:
            switch(size_origen){
                case 1:
                    *(uint32_t*)reg_destino = *(uint32_t*)reg_destino + *(uint8_t*)reg_origen;
                    break;
                case 4:
                    *(uint32_t*)reg_destino = *(uint32_t*)reg_destino + *(uint32_t*)reg_origen; 
                    break;
    }
            break;
    }
}

void sub(void *reg_destino, void *reg_origen, size_t size_destino, size_t size_origen){
    switch(size_destino){
        case 1:
            switch(size_origen){
                case 1:
                    *(uint8_t*)reg_destino = *(uint8_t*)reg_destino - *(uint8_t*)reg_origen;
                    break;
                case 4:
                    *(uint8_t*)reg_destino = *(uint8_t*)reg_destino - *(uint32_t*)reg_origen; //podría explotar
                    break;
    }
            break;
        case 4:
            switch(size_origen){
                case 1:
                    *(uint32_t*)reg_destino = *(uint32_t*)reg_destino - *(uint8_t*)reg_origen;
                    break;
                case 4:
                    *(uint32_t*)reg_destino = *(uint32_t*)reg_destino - *(uint32_t*)reg_origen;
                    break;
    }
            break;
    }
}

void jnz(void *reg, size_t size, uint32_t instruccion){
    switch(size){
        case 1:
            if(*(uint8_t*) reg != 0){
                registros->PC = instruccion;
            }
            break;
        case 4:
            if(*(uint32_t*) reg != 0){
                registros->PC = instruccion;
            }
            break;  
    }
}

void mutex(void *nombre, size_t size, op_code operacion){
    t_paquete* paquete = crear_paquete(operacion);
    agregar_a_paquete(paquete, &size, sizeof(uint32_t));
    agregar_a_paquete(paquete, nombre, size);
    enviar_paquete(paquete, conexion_kernel_scheduler);
    eliminar_paquete(paquete);
}

bool io(void* regdirlogica, size_t sizedir, void* regtamanio, size_t sizetamanio, op_code operacion){
    t_paquete* paquete = crear_paquete(operacion);
    uint32_t bytes = 0;
    switch(sizetamanio){
            case 1:{
                bytes = *(uint8_t*)regtamanio;
                break;
            }
            case 4:{
                bytes = *(uint32_t*)regtamanio;
                break;
            }
        }
    switch(sizedir){
        case 1:{
            uint8_t* dirlogica = regdirlogica;
            uint32_t conversion_a_32 = *dirlogica;
            segfaultcheck* dir_fisica_8 = mmu(conversion_a_32, bytes);
            if (dir_fisica_8->hubo_segfault){
                exit_syscall("SEGMENTATION FAULT");
                free (dir_fisica_8);
                eliminar_paquete(paquete);
                return true;
            }
            agregar_a_paquete(paquete, &dir_fisica_8->direccion_fisica, sizeof(uint32_t));
            free (dir_fisica_8);
            break;}
        case 4:{
            uint32_t* dirlogica32 = regdirlogica;
            segfaultcheck* dir_fisica_32 = mmu(*dirlogica32, bytes);
            if (dir_fisica_32->hubo_segfault){
                exit_syscall("SEGMENTATION FAULT");
                free (dir_fisica_32);
                eliminar_paquete(paquete);
                return true;
            }
            agregar_a_paquete(paquete, &dir_fisica_32->direccion_fisica, sizeof(uint32_t));
            free (dir_fisica_32);
            break;}
    }
    switch(sizetamanio){
        case 1:{
            uint8_t* tamanio = regtamanio;
            uint32_t loquesemanda = *tamanio;
            agregar_a_paquete(paquete, &loquesemanda, sizeof(uint32_t));
            break;}
        case 4:{
            uint32_t* tamanio32 = regtamanio;
            agregar_a_paquete(paquete, tamanio32, sizeof(uint32_t));
            break;}
    }
    enviar_paquete(paquete, conexion_kernel_scheduler);
    eliminar_paquete(paquete);
    return false;
}

void mem_alloc(uint32_t idsegmento, uint32_t tamaniosegmento){
    t_paquete* paquete = crear_paquete(MEM_ALLOC);
    agregar_a_paquete(paquete, &idsegmento, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamaniosegmento, sizeof(uint32_t));
    enviar_paquete(paquete, conexion_kernel_scheduler);
    eliminar_paquete(paquete);
}

void mem_free(uint32_t idsegmento){
    t_paquete* paquete = crear_paquete(MEM_FREE);
    agregar_a_paquete(paquete, &idsegmento, sizeof(uint32_t));
    enviar_paquete(paquete, conexion_kernel_scheduler);
    eliminar_paquete(paquete);
}

void sleep_syscall(uint32_t time){
    t_paquete* paquete = crear_paquete(SLEEP);
    agregar_a_paquete(paquete, &time, sizeof(uint32_t));
    enviar_paquete(paquete, conexion_kernel_scheduler);
    eliminar_paquete(paquete);
}

void exit_syscall(char* razon){
    t_paquete* paquete = crear_paquete(EXIT);
    uint32_t longitud_string_razon = strlen(razon) + 1;
    agregar_a_paquete(paquete, &longitud_string_razon, sizeof(uint32_t));
    agregar_a_paquete(paquete, razon, longitud_string_razon);
    enviar_paquete(paquete, conexion_kernel_scheduler);
    eliminar_paquete(paquete);
}

void init_proc(void* nombrearchivo, size_t sizenombre, uint32_t prioridad){
    t_paquete* paquete = crear_paquete(INIT_PROC);
    agregar_a_paquete(paquete, &sizenombre, sizeof(uint32_t));
    agregar_a_paquete(paquete, nombrearchivo, sizenombre);
    agregar_a_paquete(paquete, &prioridad, sizeof(uint32_t));
    enviar_paquete(paquete, conexion_kernel_scheduler);
    eliminar_paquete(paquete);
}

bool mov_in(void *reg, size_t size){
    segfaultcheck* dir_fisica = mmu(registros->SI, size);
    if (dir_fisica->hubo_segfault){
        exit_syscall("SEGMENTATION FAULT");
        free (dir_fisica);
        return true;
    }
    int desplazamiento = 0;
    switch(size){
        case 1:{
            uint8_t* buffer_lectura8 = (uint8_t*) leer_de_memoria(dir_fisica->direccion_fisica, 1);
            if (buffer_lectura8 == NULL){
                free(dir_fisica);
                return true;
            }
            *(uint8_t*) reg = *buffer_lectura8;
            for(int tam = 1; tam>0; tam--){
            log_info(logger, "PID: %u - Acción: LEER - Dirección Física: %u - Valor: %hhu", PID, dir_fisica->direccion_fisica + desplazamiento, *((uint8_t*)buffer_lectura8 + desplazamiento));
            desplazamiento++;
            }
            free(buffer_lectura8);
            break;}
        case 4:{
            uint32_t* buffer_lectura32 = (uint32_t*) leer_de_memoria(dir_fisica->direccion_fisica, 4);
            if (buffer_lectura32 == NULL){
                free(dir_fisica);
                return true;
            }
            *(uint32_t*) reg = *buffer_lectura32;
            for(int tam = 4; tam>0; tam--){
            log_info(logger, "PID: %u - Acción: LEER - Dirección Física: %u - Valor: %hhu", PID, dir_fisica->direccion_fisica + desplazamiento, *((uint8_t*)buffer_lectura32 + desplazamiento));
            desplazamiento++;
            }
            free(buffer_lectura32);
            break;}
    }
    free(dir_fisica);
    return false;
}

bool mov_out(void *reg, size_t size){
    segfaultcheck* dir_fisica = mmu(registros->DI, size);
    if (dir_fisica->hubo_segfault){
        exit_syscall("SEGMENTATION FAULT");
        free (dir_fisica);
        return true;
    }
    int desplazamiento = 0;
    switch(size){
        case 1:{
            if (!escribir_en_memoria(dir_fisica->direccion_fisica, reg, 1)){
                free (dir_fisica);
                return true;
            }
            for(int tam = 1; tam>0; tam--){
            log_info(logger, "PID: %u - Acción: ESCRIBIR - Dirección Física: %u - Valor: %hhu", PID, dir_fisica->direccion_fisica + desplazamiento, *((uint8_t*)reg + desplazamiento));
            desplazamiento++;
            }
            free(dir_fisica);
            break;}
        case 4:{
            if (!escribir_en_memoria(dir_fisica->direccion_fisica, reg, 4)){
                free (dir_fisica);
                return true;
            }
            for(int tam = 4; tam>0; tam--){
            log_info(logger, "PID: %u - Acción: ESCRIBIR - Dirección Física: %u - Valor: %hhu", PID, dir_fisica->direccion_fisica + desplazamiento, *((uint8_t*)reg + desplazamiento));
            desplazamiento++;
            }
            free (dir_fisica);
            break;}
    }
    return false;
}


bool copy_mem(void *reg, size_t size){
    segfaultcheck* dir_fisica_leer = NULL;
    segfaultcheck* dir_fisica_escribir = NULL;
    switch(size){

        case 1:{
    dir_fisica_leer = mmu(registros->SI, *(uint8_t*)reg);
    if (dir_fisica_leer->hubo_segfault){
        exit_syscall("SEGMENTATION FAULT");
        free(dir_fisica_leer);
        return true;
    }

    dir_fisica_escribir = mmu(registros->DI, *(uint8_t*)reg);
    if (dir_fisica_escribir->hubo_segfault){
        exit_syscall("SEGMENTATION FAULT");
        free(dir_fisica_escribir);
        free(dir_fisica_leer);
        return true;
    }
    break;}

        case 4:{
    dir_fisica_leer = mmu(registros->SI, *(uint32_t*)reg);
    if (dir_fisica_leer->hubo_segfault){
        exit_syscall("SEGMENTATION FAULT");
        free(dir_fisica_leer);
        return true;
    }

    dir_fisica_escribir = mmu(registros->DI, *(uint32_t*)reg);
    if (dir_fisica_escribir->hubo_segfault){
        exit_syscall("SEGMENTATION FAULT");
        free(dir_fisica_escribir);
        free(dir_fisica_leer);
        return true;
    }
    break;}
    }

    bool exploto = false;
    int desplazamiento = 0;
    void* buffer_escritura = NULL;
    switch(size){
        case 1:{
            buffer_escritura = leer_de_memoria(dir_fisica_leer->direccion_fisica, *(uint8_t*)reg);
            if (buffer_escritura == NULL){
                exploto = true;
                break;
            }
            for(int tam = *(uint8_t*)reg; tam>0; tam--){
            
            log_info(logger, "PID: %u - Acción: LEER - Dirección Física: %u - Valor: %hhu", PID, dir_fisica_leer->direccion_fisica + desplazamiento, *(char*)buffer_escritura+desplazamiento);
            desplazamiento++;
            }
            if (!escribir_en_memoria(dir_fisica_escribir->direccion_fisica, buffer_escritura, *(uint8_t*)reg)){
                exploto = true;
                break;
            }
            for(int tam = *(uint8_t*)reg; tam>0; tam--){
           
            log_info(logger, "PID: %u - Acción: ESCRIBIR - Dirección Física: %u - Valor: %hhu", PID, dir_fisica_escribir->direccion_fisica + desplazamiento, *(char*)buffer_escritura+desplazamiento);
            desplazamiento++;
            }
            break;}
        case 4:{
            buffer_escritura = leer_de_memoria(dir_fisica_leer->direccion_fisica, *(uint32_t*)reg);
            if (buffer_escritura == NULL){
                exploto = true;
                break;
            }
            for(int tam = *(uint32_t*)reg; tam>0; tam--){
            
            log_info(logger, "PID: %u - Acción: LEER - Dirección Física: %u - Valor: %hhu", PID, dir_fisica_leer->direccion_fisica + desplazamiento, *(char*)buffer_escritura+desplazamiento);
            desplazamiento++;
            }
            if (!escribir_en_memoria(dir_fisica_escribir->direccion_fisica, buffer_escritura, *(uint32_t*)reg)){
                exploto = true;
                break;
            }
            for(int tam = *(uint32_t*)reg; tam>0; tam--){
            
            log_info(logger, "PID: %u - Acción: ESCRIBIR - Dirección Física: %u - Valor: %hhu", PID, dir_fisica_escribir->direccion_fisica + desplazamiento, *(char*)buffer_escritura+desplazamiento);
            desplazamiento++;
            }
            break;}
    }
    free(dir_fisica_leer);
    free(dir_fisica_escribir);
    if (buffer_escritura != NULL) free(buffer_escritura);
    return exploto;

}


#include <registrosEInstrucciones.h>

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

void mutex(void *nombre, size_t size, op_code operacion, int conexion_kernel_scheduler){
    t_paquete* paquete = crear_paquete(operacion);
    agregar_a_paquete(paquete, &size, sizeof(uint32_t));
    agregar_a_paquete(paquete, nombre, size);
    enviar_paquete(paquete, conexion_kernel_scheduler);
    eliminar_paquete(paquete);
}

void io(void* regdirlogica, size_t sizedir, void* regtamanio, size_t sizetamanio, op_code operacion, int conexion_kernel_scheduler){
    t_paquete* paquete = crear_paquete(operacion);
    switch(sizedir){
        case 1:{
            uint8_t* dirlogica = regdirlogica;
            uint32_t loquesemanda = *dirlogica;
            agregar_a_paquete(paquete, &loquesemanda, sizeof(uint32_t));
            break;}
        case 4:{
            uint32_t* dirlogica32 = regdirlogica;
            agregar_a_paquete(paquete, dirlogica32, sizeof(uint32_t));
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
            agregar_a_paquete(paquete, *tamanio32, sizeof(uint32_t));
            break;}
    }
    enviar_paquete(paquete, conexion_kernel_scheduler);
    eliminar_paquete(paquete);
}

void mem_alloc(uint32_t idsegmento, uint32_t tamaniosegmento, int conexion_kernel_scheduler){
    t_paquete* paquete = crear_paquete(MEM_ALLOC);
    agregar_a_paquete(paquete, &idsegmento, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamaniosegmento, sizeof(uint32_t));
    enviar_paquete(paquete, conexion_kernel_scheduler);
    eliminar_paquete(paquete);
}

void mem_free(uint32_t idsegmento, int conexion_kernel_scheduler){
    t_paquete* paquete = crear_paquete(MEM_FREE);
    agregar_a_paquete(paquete, &idsegmento, sizeof(uint32_t));
    enviar_paquete(paquete, conexion_kernel_scheduler);
    eliminar_paquete(paquete);
}

void sleep_syscall(uint32_t time, int conexion_kernel_scheduler){
    t_paquete* paquete = crear_paquete(SLEEP);
    agregar_a_paquete(paquete, &time, sizeof(uint32_t));
    enviar_paquete(paquete, conexion_kernel_scheduler);
    eliminar_paquete(paquete);
}

void exit_syscall(int conexion_kernel_scheduler){
    t_paquete* paquete = crear_paquete(EXIT);
    enviar_paquete(paquete, conexion_kernel_scheduler);
    eliminar_paquete(paquete);
}

void init_proc(void* nombrearchivo, size_t sizenombre, uint32_t prioridad, int conexion_kernel_scheduler){
    t_paquete* paquete = crear_paquete(INIT_PROC);
    agregar_a_paquete(paquete, &sizenombre, sizeof(uint32_t));
    agregar_a_paquete(paquete, nombrearchivo, sizenombre);
    agregar_a_paquete(paquete, &prioridad, sizeof(uint32_t));
    enviar_paquete(paquete, conexion_kernel_scheduler);
    eliminar_paquete(paquete);
}



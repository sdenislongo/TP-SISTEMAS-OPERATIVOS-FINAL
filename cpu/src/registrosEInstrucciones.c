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

void noop(){
    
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


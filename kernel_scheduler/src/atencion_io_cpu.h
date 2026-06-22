#ifndef ATENCION_IO_CPU_H
#define ATENCION_IO_CPU_H

#include "utils/utils.h"

typedef struct {
    tipo_de_io tipo;       // SLEEP, STDIN, STDOUT
    uint32_t pid;
    uint32_t milisegundos;   // para SLEEP
    uint32_t tamanio;        // para STDIN/STDOUT
    uint32_t direccion_logica;
    char* cadena;            // para STDOUT
} t_pedido_io;


extern pthread_mutex_t mutex_cola_io;
extern sem_t sem_hay_io_en_cola; 
extern t_queue* cola_io;

#endif
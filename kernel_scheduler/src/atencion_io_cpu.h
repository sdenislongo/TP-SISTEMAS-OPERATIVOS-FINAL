#ifndef ATENCION_IO_CPU_H
#define ATENCION_IO_CPU_H

#include "utils/utils.h"

extern pthread_mutex_t mutex_cola_io;
extern sem_t sem_hay_io_en_cola; 
extern t_queue* cola_io;

#endif
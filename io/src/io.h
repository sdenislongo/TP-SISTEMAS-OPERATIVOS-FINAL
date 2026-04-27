#ifndef IO_H
#define IO_H

#include "utils/utils.h"

void inicializar_config(char* path_config);
void inicializar_logger();

void atender_stdin(int* size_entrada, int socket);
void atender_stdout();
void atender_sleep();

void *serializar_paquete_stdin_io(t_paquete *paquete, int bytes)

#endif
#ifndef IO_H
#define IO_H

#include "utils/utils.h"

void inicializar_config(char* path_config);
void inicializar_logger();

void atender_stdin();
void atender_stdout();
void atender_sleep();

#endif
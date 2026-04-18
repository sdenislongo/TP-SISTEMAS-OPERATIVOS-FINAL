#ifndef SWAP_MAIN_H
#define SWAP_MAIN_H

#include <utils/utils.h>

/*--------------VARIABLES GLOBALES------------ */
t_log* logger;
t_config* swap_config;

char* ip_kernel_memory;
char* puerto_kernel_memory;
char* log_level_str;

/*--------------FUNCIONES------------ */
void iniciar_swap_config(char* pathconf);
t_log* iniciar_swap_logger(char* log_level_str);

#endif // SWAP_MAIN_H
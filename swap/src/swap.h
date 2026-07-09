#ifndef SWAP_MAIN_H
#define SWAP_MAIN_H

#include <utils/utils.h>

/*--------------VARIABLES GLOBALES------------ */
extern t_log* logger;
extern t_config* swap_config;
extern char* ip_kernel_memory;
extern char* puerto_kernel_memory;
extern char* log_level_str;
extern char* swap_file_path;
extern uint32_t cantidad_bloques;
extern uint32_t swap_file_size;
extern uint32_t block_size;
extern FILE* swap_file;
extern pthread_mutex_t  mutex_swap_file;


/*--------------FUNCIONES------------ */
void iniciar_swap_config(char* pathconf);
t_log* iniciar_swap_logger(char* log_level_str);
void op_leer_bloque(int socket_km, t_paquete* paquete);
void op_escribir_bloque(int socket_km, t_paquete* paquete);


#endif
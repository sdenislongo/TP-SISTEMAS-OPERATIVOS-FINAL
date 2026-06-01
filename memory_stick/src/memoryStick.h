#ifndef MEMORY_STICK_MAIN_H
#define MEMORY_STICK_MAIN_H

#include <utils/utils.h>

/*--------------VARIABLES GLOBALES------------ */
t_config* memory_config;
char* ip_kernel_memory;
char* puerto_kernel_memory;
char* puerto;
char* log_level_str;
t_log* logger;

void inicializar_configuracion(char* path_config);
void inicializar_logs();
void* inicializar_memory_stick(uint32_t tamanio);
void enviar_tamanio_memory_stick(int socket_kernel_memory, uint32_t tamanio);
void* atender_cpu(void* socket_recibido);

#endif // MEMORY_STICK_MAIN_H`
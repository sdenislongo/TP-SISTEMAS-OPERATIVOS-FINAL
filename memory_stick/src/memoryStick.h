#ifndef MEMORY_STICK_MAIN_H
#define MEMORY_STICK_MAIN_H

#include <utils/utils.h>

//--------------VARIABLES GLOBALES------------ 
extern t_config* memory_config;
extern t_log* logger;

extern char* ip_kernel_memory;
extern char* puerto_kernel_memory;
extern char* puerto_memory_stick;
extern char* log_level_str;
extern char* ip_memory_stick;

extern void* memoria;
extern int tamanio_memoria;
extern int memory_delay;

extern pthread_mutex_t mutex_memoria;

//--------------FUNCIONES-------------------

void* atender_kernel_memory(void* socket_recibido);

void escuchar_pedidos_memoria(int socket_cliente, char* nombre_cliente);

void inicializar_configuracion(char* path_config);

void inicializar_logs(void);

void inicializar_memory_stick(int tamanio);

int conectar_a_kernel_memory(void);

void enviar_datos_memory_stick(int socket_kernel_memory);

void iniciar_servidor_cpus(void);

void* atender_cpu(void* socket_recibido);

void liberar_memory_stick(void);

void iniciar_hilo_kernel_memory(int socket_kernel_memory);

#endif // MEMORY_STICK_MAIN_H
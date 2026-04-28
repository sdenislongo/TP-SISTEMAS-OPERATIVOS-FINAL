#ifndef IO_H
#define IO_H

#include "utils/utils.h"

extern t_log* logger;
extern t_config* config;
extern char* nivel_log;
extern char* puerto_k_s;
extern char* ip_k_s;

void inicializar_config(char* path_config);
void inicializar_logger();

void atender_stdin(uint32_t pid, uint32_t cantidad_caracteres, int socket);
void atender_stdout(uint32_t pid, char* cadena, int socket);
void atender_sleep(uint32_t pid, uint32_t milisegundos, int socket);

void *serializar_paquete_stdin_io(t_paquete *paquete, int bytes);

#endif
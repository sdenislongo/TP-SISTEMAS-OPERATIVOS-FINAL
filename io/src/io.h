#ifndef IO_H
#define IO_H

#include "utils/utils.h"

extern t_log* logger;
extern t_config* config;
extern char* nivel_log;
extern char* puerto_k_s;
extern char* ip_k_s;
extern tipo_de_io tipo_io;

// Esto es para el STDIN, esto es lo que debe envíar el Kernel Scheduler al IO -----
typedef struct {
    uint32_t pid;
    uint32_t cantidad_caracteres;
}t_datos_stdin;

typedef struct {
    uint32_t pid;
    uint32_t tamanio;
    char* cadena;
}t_datos_stdout;

typedef struct {
    uint32_t pid;
    uint32_t milisegundos;
}t_datos_sleep;

void inicializar_config(char* path_config);
void inicializar_logger();

void atender_stdin(uint32_t pid, uint32_t cantidad_caracteres, int socket);
void atender_stdout(uint32_t pid, char* cadena, int socket);
void atender_sleep(uint32_t pid, uint32_t milisegundos, int socket);

tipo_de_io transformar_string_a_enum_io(char* tipo);

#endif
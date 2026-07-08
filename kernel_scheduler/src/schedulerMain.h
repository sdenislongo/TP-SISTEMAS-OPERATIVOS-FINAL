#ifndef SCHEDULER_MAIN_H
#define SCHEDULER_MAIN_H

#include "utils/utils.h"

// ------------------ Variables globales -----------------------

extern t_config* config;
extern t_log* logger;

extern char* archivo_config;
extern char* path_proceso_inicial;

extern int socket_km_servidor;
extern int socket_servidor;

extern bool hay_compactacion;
extern bool finalizo_compactacion;

// ------------------ Funciones -----------------------

void validarArgumentos(int argc, char* argv[]);

void inicializarScheduler(void);

void conexionKernelMemory(void);

void iniciarServidorScheduler(void);

void aceptar_cliente(void);

void* atender_cliente(void* socket_recibido);

#endif
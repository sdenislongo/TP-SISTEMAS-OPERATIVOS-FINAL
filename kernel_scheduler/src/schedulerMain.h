#ifndef MAIN_H
#define MAIN_H

#include utils/utils.h
#include procesos.h
#include planificador.h 

// ------------------Variables globales-----------------------
extern t_config* config;
extern t_log* logger;

extern char* path_config;
extern char* path_proceso_inicial;

extern int socket_ks_cliente;
extern int socket_servidor;

//------------------Funciones-----------------------
void validarArgumentos(int argc, char* argv[]);

void inicializarScheduler(void);

void conexionKernelMemory(void);

void iniciarServidorScheduler(void);

void* atender_cliente(void* arg);



void crear_proceso(char* path, uint32_t tamanio_path, int socket);


#endif
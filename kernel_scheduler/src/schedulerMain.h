#ifndef MAIN_H
#define MAIN_H

#include "utils/utils.h"
#include "procesos.h"
#include "planificador.h"

// ------------------Variables globales-----------------------

extern t_config* config;
extern t_log* logger;

extern char* archivo_config;
extern char* path_proceso_inicial;

extern int socket_km_servidor;
extern int socket_servidor;


//------------------Funciones-----------------------

void validarArgumentos(int argc, char* argv[]);

void inicializarScheduler(void);

void conexionKernelMemory(void);

void iniciarServidorScheduler(void);

void aceptar_cliente(void);

void* atender_cliente(void* socket_recibido);


// Funciones para recibir paquetes especificos

void deserializar_cadena(void* stream, char** cadena);
void deserializar_numero(void* stream, uint32_t* numero);
void verificar_paquete(t_paquete* paquete_recibido, op_code codigo_esperado, uint32_t pid_actual)

#endif
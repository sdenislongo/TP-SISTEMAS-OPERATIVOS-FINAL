#ifndef UTILS
#define UTILS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/socket.h>
#include <commons/log.h>
#include <commons/config.h>
#include <netdb.h>
#include <errno.h>
#include <pthread.h>

// Codigos de identificacion de modulos
typedef enum {
    ID_KERNEL_MEMORY, //0
    ID_KERNEL_SCHEDULER, //1
    ID_MEMORY_STICK, //2
    ID_CPU, //3
    ID_IO, //4
    ID_SWAP, //5
    HANDSHAKE_OK, //6, si se agregan más cosas a este enum, haganlo antes del handshake
    HANDSHAKE_FAIL, //7
} op_code;

bool handshake_cliente(int socket_cliente, op_code codigo_modulo);

int handshake_servidor(int socket_servidor);

int iniciar_cliente(char* ip, char* port);

int iniciar_servidor(char* puerto);

int esperar_cliente(int socket_servidor);

t_log_level mapear_nivel_de_log(const char* logstring);

extern t_log* logger;

#endif

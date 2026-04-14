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

// Codigos de identificacion de modulos
#define KERNEL_SCHEDULER 1
#define CPU 2
#define MEMORY_STICK 3
#define SWAP 4

bool handshake_cliente(int socket_cliente);

void handshake_servidor(int socket_servidor);

int iniciar_cliente(char* ip, char* port);

int iniciar_servidor(char* puerto);

int esperar_cliente(int socket_servidor);

extern t_log* logger;

#endif

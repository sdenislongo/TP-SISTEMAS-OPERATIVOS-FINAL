#ifndef UTILS
#define UTILS

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/socket.h>
#include <commons/log.h>
#include <commons/config.h>
#include <netdb.h>

bool handshake_cliente(int socket_cliente);

void handshake_servidor(int socket_servidor);

int iniciar_cliente(char* ip, char* port);

int iniciar_servidor(char* puerto);

int esperar_cliente(int socket_servidor);

extern t_log* logger;

#endif

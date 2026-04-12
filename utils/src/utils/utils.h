#ifndef UTILS
#define UTILS

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/socket.h>
#include <commons/log.h>
#include <netdb.h>

bool handshake(int fd_conexion);

int crearConexionCliente(char* ip, char* port);

#endif

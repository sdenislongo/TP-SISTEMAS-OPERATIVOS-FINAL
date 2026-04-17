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
#include <stdbool.h>
#include <commons/collections/list.h>

extern t_log* logger;

/*------------------------ENUMS--------------------------- */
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
    MENSAJE,
    PAQUETE,
} op_code;

/*---------------------STRUCTS--------------------------- */
typedef struct {
    int size;
    void* stream;
} t_buffer;

typedef struct {
    op_code codigo_operacion;
    t_buffer* buffer;
} t_paquete;

/*------------------------FUNCTIONS--------------------------- */
bool handshake_cliente(int socket_cliente, op_code codigo_modulo);

int handshake_servidor(int socket_servidor);

int iniciar_cliente(char* ip, char* port);

int iniciar_servidor(char* puerto);

int esperar_cliente(int socket_servidor);

void liberar_conexion(int socket_cliente);

t_log_level mapear_nivel_de_log(const char* logstring);

t_log* iniciar_logger(char* archivo_log, char* nombre_proceso, t_log_level level);

t_config* iniciar_config(char *nombreconfig);

t_paquete* crear_paquete(void);

void crear_buffer(t_paquete* paquete);

void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio);

void* serializar_paquete(t_paquete* paquete, int bytes);

void enviar_paquete(t_paquete* paquete, int socket_cliente);

void eliminar_paquete(t_paquete* paquete);

t_paquete* recibir_paquete(int socket_cliente);

void* recibir_buffer(int* size, int socket_cliente);

int recibir_operacion(int socket_cliente);


#endif

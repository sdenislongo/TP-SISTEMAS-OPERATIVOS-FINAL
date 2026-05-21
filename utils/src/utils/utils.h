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
#include <commons/collections/queue.h>
#include <readline/readline.h>
#include <semaphore.h>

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
    // Operaciones KS -> KM o CPU (sobre procesos)
    CREAR_PROCESO,
    FINALIZAR_NUEVO_PCB,
    EXEC_PROCESO,
    BLOCK_PROCESO,
    // Operaciones CPU -> KM
    FETCH_INSTRUCCION,
    PEDIR_CONTEXTO,
    GUARDAR_CONTEXTO,
    // Operaciones genéricas de memoria
    LEER_MEMORIA,
    ESCRIBIR_MEMORIA,
    ESPACIO_LIBRE,
    // Respuestas KM
    MEMORIA_OK,
    INSTRUCCION_RESP,
    CONTEXTO_RESP,
    // Operaciones KS <-> IO
    DATA_IO,
    IO_FINALIZADA,
    TIPO_IO,
    // Instrucciones CPU
    NOOP,
    SET,
    MOV_IN,
    MOV_OUT,
    SUM,
    SUB,
    JNZ,
    // Syscalls CPU -> KS
    COPY_MEM,
    MUTEX_CREATE,
    MUTEX_LOCK,
    MUTEX_UNLOCK,
    MEM_ALLOC,
    MEM_FREE,
    SLEEP,
    STDOUT,
    STDIN,
    INIT_PROC,
    EXIT,
} op_code;

typedef enum {
    IO_STDIN,
    IO_STDOUT,
    IO_SLEEP
} tipo_de_io; //Esto recibe el kernel scheduler por parte del modulo de IO para saber que tipo de IO maneja

/*---------------------STRUCTS--------------------------- */
typedef struct {
    uint32_t size;
    uint32_t offset; // Desplazamiento dentro del payload
    void* stream;
} t_buffer;

typedef struct {
    op_code codigo_operacion;
    t_buffer* buffer;
} t_paquete;

// Esto es para el STDIN, esto es lo que debe envíar el Kernel Scheduler al IO -----
typedef struct {
    uint32_t pid;
    uint32_t cantidad_caracteres;
}t_datos_stdin;

typedef struct {
    uint32_t pid;
    size_t tamanio;
    char* cadena;
}t_datos_stdout;

typedef struct {
    uint32_t pid;
    uint32_t milisegundos;
}t_datos_sleep;

typedef struct{
    uint32_t PC;
    uint8_t AX;
    uint8_t BX;
    uint8_t CX;
    uint8_t DX;
    uint32_t EAX;
    uint32_t EBX;
    uint32_t ECX;
    uint32_t EDX;
    uint32_t SI;
    uint32_t DI;
}t_registros;

// --------------------------------------------------------------------------------

/*------------------------FUNCTIONS--------------------------- */
bool handshake_cliente(int socket_cliente, op_code codigo_modulo);

int handshake_servidor(int socket_servidor);

int iniciar_cliente(char* ip, char* port);

int iniciar_servidor(char* puerto);

int esperar_cliente(int socket_servidor);

void liberar_conexion(int socket_cliente);

t_log* iniciar_logger(char* archivo_log, char* nombre_proceso, t_log_level level);

t_config* iniciar_config(char *nombreconfig);

void crear_buffer(t_paquete* paquete);

t_paquete* crear_paquete(op_code tipo);

void agregar_a_paquete(t_paquete* paquete, void* valor, uint32_t tamanio);

void* serializar_paquete(t_paquete* paquete, uint32_t bytes);

void enviar_paquete(t_paquete* paquete, int socket_cliente);

void eliminar_paquete(t_paquete* paquete);

t_paquete* recibir_paquete(int socket_cliente);

void* recibir_buffer(int* size, int socket_cliente);

int recibir_operacion(int socket_cliente);


#endif

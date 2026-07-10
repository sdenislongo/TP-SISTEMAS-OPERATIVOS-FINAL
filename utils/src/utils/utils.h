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
#include <commons/string.h>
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
    HANDSHAKE_OK, //6, si se agregan más cosas a este enum, haganlo dsp del handshake
    HANDSHAKE_FAIL, //7
    MENSAJE,
    PAQUETE,
    // Operaciones KS -> KM o CPU (sobre procesos)
    CREAR_PROCESO,
    FINALIZAR_PROCESO,
    EXEC_PROCESO,
    BLOCK_PROCESO,
    SUSPENDER_PROCESO,
    DES_SUSPENDER_PROCESO,
    CPUS_DESALOJADAS,
    DESALOJO_CPU,
    MUTEX_NO_BLOQUEADO,
    INTERRUPTION_ACK,
    SYSCALL_OK,
    // Operaciones CPU -> KM
    FETCH_INSTRUCCION,
    PEDIR_CONTEXTO,
    GUARDAR_CONTEXTO,
    TAM_MAX,
    LISTA_MS,
    // Operaciones genéricas de memoria
    LEER_MEMORIA,
    ESCRIBIR_MEMORIA,
    ESPACIO_LIBRE,
    LECTURA_STDOUT,
    ESCRITURA_STDIN,
    // Respuestas KM
    MEMORIA_CORRUPTA,
    NUEVA_MEMORIA,
    MEMORIA_OK,
    MEMORIA_NO_OK,
    INSTRUCCION_RESP,
    CONTEXTO_RESP,
    INICIAR_COMPACTACION,
    FIN_COMPACTACION,
    LEER_MS,
    ESCRIBIR_MS,
    LEER_BLOQUE,    // KM -> SWAP: leer un bloque
    ESCRIBIR_BLOQUE, // KM -> SWAP: escribir un bloque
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
    COPY_MEM,
    // Syscalls CPU -> KS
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
    IO_SLEEP,
    FAIL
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

typedef struct {
    uint32_t id_segmento;
    uint32_t base; // Dirección física global
    uint32_t limite; //tamaño del segmento, a partir de la base
} t_segmento;

typedef struct {
    int id;
    uint32_t base_global; // Inicio dentro de la memoria global
    uint32_t tamanio;
    char* ip;
    char* puerto;
    int socket;
} t_memory_stick;

// --------------------------------------------------------------------------------

void deserializar_cadena(void** stream, char** cadena);
void deserializar_numero(void** stream, uint32_t* numero);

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

bool enviar_paquete(t_paquete* paquete, int socket_cliente);
ssize_t send_all(int socket, void *buf, size_t n);

void verificar_paquete(t_paquete* paquete_recibido, op_code codigo_esperado);

void eliminar_paquete(t_paquete* paquete);

t_paquete* recibir_paquete(int socket_cliente);
ssize_t recv_all(int socket, void *buf, size_t n);

void* recibir_buffer(int* size, int socket_cliente);

int recibir_operacion(int socket_cliente);


#endif

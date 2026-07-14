#ifndef ESTRUCTURAS_H
#define ESTRUCTURAS_H

#include "utils/utils.h"

typedef enum {
    ESTADO_NEW,
    ESTADO_READY,
    ESTADO_EXEC,
    ESTADO_BLOCK,
    ESTADO_SUSP_BLOCK,
    ESTADO_SUSP_READY,
    ESTADO_EXIT,
    NO_STATE,
} estado_proceso;

typedef struct {
    uint32_t PID;                   // Identificador asignado por KS
    uint16_t prioridad_original;    // Prioridad usada por el planificador
    uint16_t prioridad_actual;      // Prioridad cambiada, por si hay herencia de prioridades
    estado_proceso estado;          // Estado actual del proceso
    int socket_cpu;                 // CPU asignada,o es -1 si no tiene
    char* path_proceso;             // path del proceso
    size_t tamanio_path;            // Tamaño del path del proceso
    pthread_mutex_t mutex_estado;   // Mutex para proteger el acceso al estado del proceso
    uint64_t instante_suspendido_ms; // Timestamp de cuando entro a SUSP. BLOCK, para desempate en mediano plazo
    bool desalojo_en_curso;          // false en crear_pcb
    bool desalojo_por_compactacion;   // false en crear_pcb
    bool requiere_replanificar;
}t_pcb;

typedef struct {
    uint32_t pid;
    int socket_cpu;
} t_quantum_rr;

typedef struct {
    tipo_de_io tipo;       // SLEEP, STDIN, STDOUT
    t_pcb* proceso;
    uint32_t milisegundos;   // para SLEEP
    uint32_t tamanio;        // para STDIN/STDOUT
    uint32_t direccion_logica;
    char* cadena;            // para STDOUT
} t_pedido_io;

typedef struct{
    char* nombre;
    int valor;
    t_list* lista; // Es una lista porque necesito acceder a ella por la inversion de prioridades
    t_pcb* proceso_act;
}pseudo_mutex_t;

#endif

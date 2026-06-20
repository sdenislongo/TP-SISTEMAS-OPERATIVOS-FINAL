#ifndef PLANIFICADOR_H
#define PLANIFICADOR_H

#include "utils/utils.h"
#include "estructuras.h"

extern bool esCMN;

//----------Colas y Listas--------------------

extern t_queue* cola_new;
extern t_queue** cola_ready;

extern t_list* lista_exec;
extern t_list* lista_block;

// Cola de CPUs libres
extern t_queue* cola_cpus_libres;

// Cola de IO
extern t_queue* cola_io;

// Lista de pseudo mutex
extern t_list* lista_pseudo_mutex;

extern t_queue* cola_susp_ready; // Utilizo una cola, para saber cual proceso es el siguiente en pasar a ready cuando se libere su evento en la CPU 
extern t_list* lista_susp_block; // Utilizo lista, para saber cual proceso termino de esperar su evento en la CPU y esta suspendido

//-----------Mutex---------------------
extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_exec;
extern pthread_mutex_t mutex_block;

extern pthread_mutex_t mutex_cpus_libres;
extern pthread_mutex_t mutex_cola_io;
extern pthread_mutex_t mutex_lista_pseudo_mutex;

//-----------Semáforos---------------------
extern sem_t sem_new;
extern sem_t sem_ready;
extern sem_t sem_cpus_libres;
extern sem_t sem_hay_io_en_cola; 

extern pthread_mutex_t mutex_cola_io;
extern sem_t sem_hay_io_en_cola; 
extern t_queue* cola_io;

extern sem_t sem_finalizo_io_stdin;
extern sem_t sem_finalizo_io_stdout;
extern sem_t sem_finalizo_io_sleep;

// ------------------ Funciones de inicialización -----------------------

void inicializar_estructuras_planificador(void);

void iniciar_hilos_planificadores(void);

// ------------------ Funciones de planificación -----------------------

void* planificador_largo_plazo(void* arg);

void* planificador_corto_plazo(void* arg);

void planificar_FIFO(uint16_t prioridad);

void planificar_RR(uint16_t prioridad);

int planificar_CMN(void);

// ------------------ Manejo de colas y estados -----------------------

void agregar_new(t_pcb* proceso);

void agregar_ready(t_pcb* proceso);

t_pcb* sacar_de_ready(uint16_t prioridad);

void pasar_ready_a_exec(t_pcb* proceso, int socket_cpu);

void pasar_block_a_ready(t_pcb* proceso);

void pasar_exec_a_block(t_pcb* proceso);

void pasar_exec_a_ready(t_pcb* proceso)

// ------------------ Envío a CPU -----------------------

void enviar_proceso_a_cpu(t_pcb* proceso, int socket_cpu);

// ------------------ Round Robin -----------------------

void iniciar_quantum_rr(t_pcb* proceso);

void* controlar_quantum_rr(void* arg);

void enviar_interrupcion_fin_quantum(uint32_t pid, int socket_cpu);

bool proceso_sigue_en_exec(uint32_t pid, int socket_cpu);

#endif

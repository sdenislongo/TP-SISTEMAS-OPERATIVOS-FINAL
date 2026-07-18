#ifndef PLANIFICADOR_H
#define PLANIFICADOR_H

#include "utils/utils.h"
#include "estructuras.h"

extern bool esCMN;

extern int cantidad_colas_ready;
extern char** algoritmos_colas_CMN;

//----------Colas y Listas--------------------

extern t_queue* cola_new;
extern t_queue** cola_ready;

extern t_list* lista_exec;
extern t_list* lista_block;

//----------------------CPUs Libres----------------------

// Cola de CPUs libres
extern t_queue* cola_cpus_libres;
extern pthread_mutex_t mutex_cpus_libres;
extern sem_t sem_cpus_libres;

//----------------------IO----------------------
// Cola de IO
extern t_queue* cola_io_stdin;
extern t_queue* cola_io_stdout;
extern t_queue* cola_io_sleep;

extern pthread_mutex_t mutex_cola_io_stdin;
extern pthread_mutex_t mutex_cola_io_stdout;
extern pthread_mutex_t mutex_cola_io_sleep;

extern sem_t sem_hay_io_stdin_en_cola; 
extern sem_t sem_hay_io_stdout_en_cola;
extern sem_t sem_hay_io_sleep_en_cola; 

extern sem_t sem_finalizo_io_stdin;
extern sem_t sem_finalizo_io_stdout;
extern sem_t sem_finalizo_io_sleep;

// Permiso para planificar: arranca en 1 (habilitado). La compactacion lo toma
// con sem_wait antes de desalojar CPUs y lo devuelve con sem_post al terminar.
extern sem_t sem_puede_planificar;

// Lista de pseudo mutex
extern t_list* lista_pseudo_mutex;

extern t_list* lista_susp_ready; // Procesos suspendidos que ya pueden volver a READY si hay memoria
extern t_list* lista_susp_block; // Procesos bloqueados que fueron suspendidos por timeout
extern pthread_mutex_t mutex_suspension; // Protege lista_susp_ready y lista_susp_block

//-----------Mutex---------------------
extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_exec;
extern pthread_mutex_t mutex_block;
extern pthread_mutex_t mutex_lista_pseudo_mutex;

//-----------Semáforos---------------------
extern sem_t sem_new;
extern sem_t sem_ready;

// ------------------ Funciones de inicialización -----------------------

void inicializar_estructuras_planificador(void);

void iniciar_hilos_planificadores(void);

// ------------------ Manejo de colas y estados -----------------------

void agregar_new(t_pcb* proceso);

void agregar_ready(t_pcb* proceso);

t_pcb* sacar_de_ready(uint16_t prioridad);

//------------------------------------Cambios Estados ------------------

void pasar_ready_a_exec(t_pcb* proceso, int socket_cpu);

void pasar_exec_a_block(t_pcb* proceso);

void pasar_block_a_ready(t_pcb* proceso);

void pasar_exec_a_ready(t_pcb* proceso);

void pasar_block_a_susp_block(t_pcb* proceso);

void pasar_susp_block_a_susp_ready(t_pcb* proceso);

void pasar_susp_ready_a_ready(t_pcb* proceso);

void cambiar_de_cola_ready(t_pcb* proceso);

// ------------------ Envío a CPU -----------------------

void enviar_proceso_a_cpu(t_pcb* proceso, int socket_cpu);

bool desalojar_para_replanificar(t_pcb* proceso);

void agregar_ready_al_frente(t_pcb* proceso);

void pasar_exec_al_frente_de_ready(t_pcb* proceso);

#endif

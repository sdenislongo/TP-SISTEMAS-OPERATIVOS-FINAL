#ifndef PLANIFICADOR_H
#define PLANIFICADOR_H

#include "utils/utils.h"
#include "schedulerMain.h"
#include "procesos.h"

//---------STURCTS----------------
typedef struct {
    t_pcb* proceso;
    t_cpu* cpu;
} t_quantum;

//----------Colas y Listas
extern t_queue* cola_new;
extern t_queue* cola_ready; // Utilizo cola, ya que solo usare FIFO y RR (FIFO con timer)

extern t_queue* cola_susp_ready; // Utilizo cola, ya que solo usare FIFO y RR (FIFO con timer)
extern t_list* lista_susp_block; // Utilizo lista, para saber cual proceso termino de esperar su evento en la CPU y esta suspendido

extern t_list* lista_exec; // Utilizo lista para saber cual es el que debo sacar segun la CPU
extern t_list* lista_block; // Utilizo una lista, para saber cual proceso termino de esperar su evento en la CPU

/*extern t_list* lista_cpus_libres;
extern t_config* config_kernel;*/

//-----------Mutex y Semaforos---------------------
extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_exec;
extern pthread_mutex_t mutex_block;
extern pthread_mutex_t mutex_susp_ready;
extern pthread_mutex_t mutex_susp_block;
//extern pthread_mutex_t mutex_cpus_libres;


extern sem_t sem_new;
extern sem_t sem_ready;
extern sem_t sem_susp_ready;
//extern sem_t sem_cpus_libres;   

//------------------Funciones Largo Plazo-----------------------
void iniciar_planificadores(void);

void inicializar_planificador(void);

void agregar_new(t_pcb* proceso);

void agregar_ready(t_pcb* proceso);

void* planificador_largo_plazo(void* arg);

void* planificador_corto_plazo(void* arg);

void planificar_FIFO(void);

void planificar_RR(void);

void pasar_ready_a_exec(t_pcb* proceso, int socket_cpu);

void pasar_block_a_ready(t_pcb* proceso);

t_pcb* sacar_de_ready(void);

void iniciar_quantum_rr(t_pcb* proceso);

void* controlar_quantum_rr(void* arg);

void enviar_interrupcion_fin_quantum(t_pcb* proceso);


#endif 
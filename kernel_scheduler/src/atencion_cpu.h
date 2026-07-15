#ifndef ATENCION_CPU_H
#define ATENCION_CPU_H

#include "utils/utils.h"
#include "mutex.h"
#include <stdint.h>
#include <stddef.h>

extern t_queue* cola_cpus_libres;
extern sem_t sem_cpus_libres; 
extern pthread_mutex_t mutex_cpus_libres;
extern sem_t sem_ack_compactacion;
extern pthread_mutex_t mutex_mem_alloc;
 

// Funciones de atención de clientes
int atender_CPU(int32_t id_cpu, int socket_cpu);
void agregar_cpu_libre(int socket_cpu);
void notificar_syscall_ok(int socket_cpu);

// Funciones de atención de syscalls
void atender_exit(t_pcb* proceso);
void atender_iniciar_proceso(t_pcb* proceso, char* path_instrucciones, uint32_t prioridad);
void atender_sleep(t_pcb* proceso_solicitante, uint32_t milisegundos);
void atender_stdout(t_pcb* proceso_solicitante, uint32_t tamanio_a_leer, uint32_t direccion_logica);
void atender_stdin(t_pcb* proceso_solicitante, uint32_t tamanio_a_leer, uint32_t direccion_logica);
int atender_mem_alloc(t_pcb* proceso_solicitante, uint32_t id_segmento, uint32_t tamanio);
int atender_mem_free(t_pcb* proceso_solicitante, uint32_t id_segmento);
void atender_creacion_mutex(t_pcb* proceso, char* nombre_mutex);
void atender_lock_mutex(char* nombre_mutex, t_pcb* proceso, int cpu);
//bool atender_lock_mutex(char* nombre_mutex, t_pcb* proceso);
void atender_unlock_mutex(char* nombre_mutex, t_pcb* proceso);

// Funciones auxiliares
void setear_herencia_de_prioridades(pseudo_mutex_t* mutex, t_pcb* proceso);
void quitear_herencia_de_prioridades(t_pcb* proceso);

int obtener_cpu_libre(void);
void devolver_cpu_libre(int socket_cpu);
void agregar_cpu_libre(int socket_cpu);

void liberar_cpu_por_syscall(t_pcb* proceso, bool es_bloqueante);

#endif // ATENCION_CPU_H
#ifndef OPERACIONESPAQUETES
#define OPERACIONESPAQUETES

#include "utils/utils.h"

extern t_registros* registros;
extern uint32_t PID;
extern int conexion_kernel_scheduler;
extern int conexion_kernel_memory;
extern t_queue* cola_interrupts;
extern pthread_mutex_t mutex_cola_interrupts;
extern pthread_mutex_t mutex_lista_memoria;
extern pthread_mutex_t mutex_lista_segmentos;
extern pthread_mutex_t mutex_estado_cpu;
extern t_list* lista_de_segmentos;
extern t_list* lista_de_memory_sticks; 
extern uint32_t TAM_MAX_SEGMENTO;
extern uint32_t numero_cpu;
extern t_paquete* instruccion_fetch;
extern sem_t semaforo_fetch;
extern sem_t semaforo_pedir_contexto;
extern sem_t semaforo_guardar_contexto;
extern sem_t semaforo_interrupciones;
extern bool desalojada;

void desalojar_cpu();

void alojar_cpu();

void desempaquetar_contexto(t_paquete* paquete);

char* desempaquetar_instruccion(t_paquete* paquete);

void guardar_contexto();

void pedir_contexto();

void actualizar_contexto(t_paquete* elcontexto);

void* recibir_interrupts(void* puntero_kernel_scheduler);

void enviar_acknowledgement();

bool check_interrupts();

void atender_interrupts(t_paquete* paquete_interrupt);

void context_switch(t_paquete* paquete_interrupt);

void recibir_pid_inicial();

void recibir_tam_max_seg();

void* atender_paquetes_km(void* puntero_kernel_memory);

void actualizar_lista_ms(t_paquete* lista_ms);

void desempaquetar_lista_ms(t_paquete* lista_ms);

#endif
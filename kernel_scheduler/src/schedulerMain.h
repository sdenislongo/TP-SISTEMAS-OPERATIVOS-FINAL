#ifndef MAIN_H
#define MAIN_H

// Variables globales

extern t_log* logger;
extern uint32_t contador_nuevoPCBs;

extern t_queue* cola_new;
extern t_queue* cola_ready; // Utilizo cola, ya que solo usare FIFO y RR (FIFO con timer)
extern t_list* lista_exec; // Utilizo lista para saber cual es el que debo sacar segun la CPU
extern t_list* lista_block; // Utilizo una lista, para saber cual proceso termino de esperar su evento en la CPU

void* atender_cliente(void* arg);
void atenderCPU();
void crear_proceso(char* archivo_de_instrucciones, uint32_t prioridad, int socket);
void pasar_new_ready();



#endif
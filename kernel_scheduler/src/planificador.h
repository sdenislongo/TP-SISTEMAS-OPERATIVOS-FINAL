#ifndef PLANIFICADOR_H
#define PLANIFICADOR_H

extern t_queue* cola_new;
extern t_queue* cola_ready; // Utilizo cola, ya que solo usare FIFO y RR (FIFO con timer)
extern t_list* lista_exec; // Utilizo lista para saber cual es el que debo sacar segun la CPU
extern t_list* lista_block; // Utilizo una lista, para saber cual proceso termino de esperar su evento en la CPU

void pasar_new_ready();
#endif 
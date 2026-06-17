#ifndef OPERACIONES_H
#define OPERACIONES_H

#include "kernelMemory.h"

void op_crear_proceso(int socket_cliente, t_paquete* paquete);
void op_fetch_instruccion(int socket_cliente, t_paquete* paquete);
void op_pedir_contexto(int socket_cliente, t_paquete* paquete);
void op_guardar_contexto(int socket_cliente, t_paquete* paquete);
void op_leer_memoria(int socket_cliente, t_paquete* paquete);
void op_escribir_memoria(int socket_cliente, t_paquete* paquete);
void op_mem_alloc(int socket_cliente, t_paquete* paquete);
void op_mem_free(int socket_cliente, t_paquete* paquete);
void op_finalizar_proceso(int socket_cliente, t_paquete* paquete);
void op_suspender_proceso(int socket_cliente, t_paquete* paquete);
void op_des_suspender_proceso(int socket_cliente, t_paquete* paquete);

#endif
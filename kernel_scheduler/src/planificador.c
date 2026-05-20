#include "kernelScheduler.h"

// Funciones para procesos (planificadores) -------------------------------------------------



void pasar_new_ready(){
    t_pcb* proceso = queue_pop(cola_new);
    
    proceso->estado = READY;

    log_info(logger, "## (%d) Pasa del estado NEW al estado READY");
    queue_push(cola_ready, proceso);
}

void ejecutar_proceso(int socket_cpu_donde_ejecuta){
    t_pcb* proceso = queue_pop(cola_ready);

    t_paquete* paquete = crear_paquete(EXEC_PROCESO);

    agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));
    enviar_paquete(paquete, socket_cpu_donde_ejecuta);
    eliminar_paquete(paquete);
    list_add(lista_exec, proceso);

    log_info(logger, "## (%d) Pasa del estado READY al estado EXEC", proceso->PID);
    proceso->estado = EXEC;
    proceso->socket_cpu = socket_cpu_donde_ejecuta; // Se le asigna el socket donde esta ejecutando el proceso

}

pasar_exec_block(int socket_cpu){
    t_pcb* proceso_a_bloquear = buscar_PCB_ejecutando_en_cpu(socket_cpu);
    list_remove_element(lista_exec, proceso_a_bloquear);

    log_info(logger, "## (%d) Pasa del estado EXEC al estado BLOCK", proceso->PID);
    proceso_a_bloquear->estado = BLOCK;
    proceso_a_bloquear->socket_cpu = -1;
    
    list_add(lista_block, proceso_a_bloquear);
}



// Funciones auxiliares para otras --------------------------------------------------------

void enviar_proceso_nuevo(t_pcb* proceso, int socket_kernel_memory){ // Esto se llama en la funcion de crear proceso
    t_paquete* paquete = crear_paquete(CREAR_PROCESO);
    agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));
    agregar_a_paquete(paquete, proceso->path_proceso, proceso->tamanio_path);
    enviar_paquete(paquete, socket_kernel_memory);
    eliminar_paquete(paquete);
}









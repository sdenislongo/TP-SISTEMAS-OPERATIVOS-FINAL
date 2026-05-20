#include "kernelScheduler.h"

void* atender_cliente(void* socket_recibido) {
    int socket_cliente = *(int*)socket_recibido;
    free(socket_recibido);
    
    int32_t tipo_modulo = handshake_servidor(socket_cliente);

    switch (tipo_modulo){
        case ID_IO:
            int32_t id_io;
            recv(socket_cliente, &id_io, sizeof(int32_t), MSG_WAITALL);
            log_info(logger, "## IO %d Conectado", id_io);
            atender_IO();
            break;
        case ID_CPU:
            int32_t id_cpu;
            recv(socket_cliente, &id_cpu, sizeof(int32_t), MSG_WAITALL);
            log_info(logger, "## CPU %d Conectada", id_cpu);
            atender_CPU(id_cpu, socket_cliente);
            break;
        case -1:
            log_warning(logger, "Handshake inválido");
            close(socket_cliente);
            break;
        }
    close(socket_cliente);
    return NULL;
}


void atender_CPU(int32_t id_cpu, int socket_cpu){
    agregar_cpu_libre(socket_cpu);
    
    // Como se cuando el CPU comenzo a ejecutar 

    /*
    ALEJANDRO
    PASAME
    COMO
    ME
    VAS
    A
    PASAR
    LOS
    PARAMETROS
    DE
    SYSCALLS
    */
    
    /*
    memcpy(tam, stream, sizeof(size_t));
    stream += sizeof(size_t);
    memcpy(&(datos->pid), stream, sizeof(uint32_t));
    stream += sizeof(uint32_t);

    memcpy(tam, stream, sizeof(size_t));
    stream += sizeof(size_t);
    memcpy(&(datos->cantidad_caracteres), stream, sizeof(uint32_t));
    stream += sizeof(uint32_t);
    */

    while(1){
        t_paquete* syscall = recibir_paquete(socket_cpu);
        op_code tipo_syscall = syscall->codigo_operacion;

        size_t* tam = malloc(sizeof(size_t));

        t_pcb* proceso_actual = buscar_proceso_en_cpu(lista_exec, socket_cpu);

        switch (tipo_syscall){ //En los casos donde se bloquee o finalice el proceso, deberan haber funciones del planificador que lo hagan
            case EXIT:{
                atender_exit(socket_cpu);
                agregar_cpu_libre(socket_cpu);
                break;
            }
            case INIT_PROC:{
                atender_iniciar_proceso(path_instrucciones, prioridad);
                break;
            }
            case SLEEP:{
                atender_sleep(milisegundos);
                // SE DEBE BLOQUEAR PROCESO
                agregar_cpu_libre(socket_cpu); // CHECKPOINT 2 
                break;
            }
            case STDOUT:{
                atender_stdout(tamanio_a_leer, direccion_logica);
                // SE DEBE BLOQUEAR PROCESO
                agregar_cpu_libre(socket_cpu); // CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
                break;
            }
            case STDIN:{
                atender_stdin(socket_cpu, tamanio_a_leer, direccion_logica);
                // SE DEBE BLOQUEAR PROCESO
                agregar_cpu_libre(socket_cpu); // CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
                break;
            }
            case MEM_ALLOC:{
                atender_mem_alloc(id_segmento, tamanio);
                break;
            }
            case MEM_FREE:{
                atender_mem_free(id_segmento);
                break;
            }
            case MUTEX_CREATE:{
                atender_creacion_mutex(nombre_mutex); // CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
            }
            case MUTEX_LOCK:{
                atender_lock_mutex(nombre_mutex); // CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
                //Se maneja en su interior si se bloquea el proceso o no
            }
            case MUTEX_UNLOCK:{
                atender_unlock_mutex(nombre_mutex); // CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
            }
            case -1:{
                log_warning(logger, "CPU %d desconectada", id_cpu);
                return NULL;
            }
        
        }
    eliminar_paquete(syscall);
    free(tam);
    }
}

void atender_IO(){

}


// Funciones auxiliares

void agregar_cpu_libre(int socket_cpu){

    int* s = malloc(sizeof(int));
    *s = socket_cpu;

    pthread_mutex_lock(&mutex_cpus_libres);
    queue_push(cola_cpus_libres, s);
    pthread_mutex_unlock(&mutex_cpus_libres);

    sem_post(&sem_cpus_libres);
}

void atender_exit(int socket_cpu){
    finalizar_proceso(socket_cpu, "EXIT");
}

void atender_iniciar_proceso(char* path_instrucciones, uint32_t prioridad){

}

void atender_sleep(uint32_t milisegundos){

}

void atender_stdout(int socket, uint32_t tamanio_a_leer, char* direccion_logica){

}

void atender_stdin(int socket, uint32_t tamanio_a_leer, char* direccion_logica){
    
}

void atender_mem_alloc(uint32_t id_segmento, size_t tamanio){

}

void atender_mem_free(uint32_t id_segmento){

}

void atender_creacion_mutex(char* nombre_mutex){

}

void atender_lock_mutex(char* nombre_mutex){
    
}

void atender_unlock_mutex(char* nombre_mutex){
    
}

#include "kernelScheduler.h"
#include "procesos.h"

void* atender_cliente(void* socket_recibido) {
    int socket_cliente = *(int*)socket_recibido;
    free(socket_recibido);
    
    int32_t tipo_modulo = handshake_servidor(socket_cliente);

    switch (tipo_modulo){
        case ID_IO:
            int32_t id_io;
            recv(socket_cliente, &id_io, sizeof(int32_t), MSG_WAITALL);
            log_info(logger, "## IO %d Conectado", id_io);
            atender_IO(id_io, socket_cliente);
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

    while(1){
        t_paquete* syscall = recibir_paquete(socket_cpu);
        op_code tipo_syscall = syscall->codigo_operacion;
        void* stream = syscall->buffer->stream;

        t_pcb* proceso_actual = buscar_PCB_ejecutando_en_cpu(lista_exec, socket_cpu);

        switch (tipo_syscall){ //En los casos donde se bloquee o finalice el proceso, deberan haber funciones del planificador que lo hagan
            case EXIT:{
                atender_exit(socket_cpu);
                agregar_cpu_libre(socket_cpu);
                break;
            }
            case INIT_PROC:{
                char* path_instrucciones;
                deserializar_cadena_numero(stream, &path_instrucciones);
                uint32_t prioridad;
                deserializar_numero(stream, &prioridad);
                atender_iniciar_proceso(socket_cpu, path_instrucciones, prioridad);
                free(path_instrucciones);
                break;
            }
            case SLEEP:{

                uint32_t milisegundos;
                deserializar_numero(stream, &milisegundos);
                atender_sleep(milisegundos);
                // SE DEBE BLOQUEAR PROCESO
                agregar_cpu_libre(socket_cpu); // CHECKPOINT 2 
                break;
            }
            case STDOUT:{
                uint32_t tamanio_a_leer;
                deserializar_numero(stream, &tamanio_a_leer);
                char* direccion_logica;
                deserializar_cadena(stream, &direccion_logica);
                atender_stdout(tamanio_a_leer, direccion_logica);
                // SE DEBE BLOQUEAR PROCESO
                agregar_cpu_libre(socket_cpu); // CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
                free(direccion_logica);
                break;
            }
            case STDIN:{
                uint32_t tamanio_a_leer;
                deserializar_numero(stream, &tamanio_a_leer);
                char* direccion_logica;
                deserializar_cadena(stream, &direccion_logica);
                atender_stdin(socket_cpu, tamanio_a_leer, direccion_logica);
                // SE DEBE BLOQUEAR PROCESO
                agregar_cpu_libre(socket_cpu); // CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
                free(direccion_logica);
                break;
            }
            case MEM_ALLOC:{
                uint32_t id_segmento;
                deserializar_numero(stream, &id_segmento);
                uint32_t tamanio;
                deserializar_numero(stream, &tamanio);
                atender_mem_alloc(id_segmento, tamanio);
                break;
            }
            case MEM_FREE:{
                uint32_t id_segmento;
                deserializar_numero(stream, &id_segmento);
                atender_mem_free(id_segmento);
                break;
            }
            case MUTEX_CREATE:{
                char* nombre_mutex;
                deserializar_cadena(stream, &nombre_mutex);
                atender_creacion_mutex(nombre_mutex); // CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
                free(nombre_mutex);
                break;
            }
            case MUTEX_LOCK:{
                char* nombre_mutex;
                deserializar_cadena(stream, &nombre_mutex);
                atender_lock_mutex(nombre_mutex); // CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
                //Se maneja en su interior si se bloquea el proceso o no
                free(nombre_mutex);
                break;
            }
            case MUTEX_UNLOCK:{
                char* nombre_mutex;
                deserializar_cadena(stream, &nombre_mutex);
                atender_unlock_mutex(nombre_mutex); // CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
                free(nombre_mutex);
                break;
            }
            case -1:{
                log_warning(logger, "CPU %d desconectada", id_cpu);
                return NULL;
            }
            default:{
                log_warning(logger, "SYSCALL no valida");
                return NULL
            }
        
        }
    eliminar_paquete(syscall);
    }
}

void atender_IO(uint32_t id_io, int socket_cliente){
    t_paquete* tipo_io = recibir_paquete(socket_cliente); 

    void* stream = tipo_io->buffer->stream;
    tipo_de_io tipo;
    memcpy(&tipo, stream, sizeof(tipo_de_io));
    eliminar_paquete(tipo_io);

    switch (tipo)
    {
    case IO_STDIN:{
        /* code */
        break;
    }
        
    case IO_STDOUT:{
        /* code */
        break;
    }
    case IO_SLEEP:{
        /* code */
        break;
    }
    default:{
        log_error(logger, "La IO %s no pertenece a ningun tipo de IO o no llego bien el paquete", id_io);
        break;
    }
    }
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

// Funciones de deserializacion -------------------------------------------------------------------------------------------------

void deserializar_cadena(void* stream, char** cadena){
    size_t tamanio_path;
    memcpy(&tamanio_path, stream, sizeof(size_t));
    stream += sizeof(size_t);
                
    *cadena = malloc(tamanio_path);
    memcpy(*cadena, stream, tamanio_path);
    stream += tamanio_path;
}

void deserializar_numero(void* stream, uint32_t* numero){
    memcpy(numero, stream, sizeof(uint32_t));
    stream+= sizeof(uint32_t);
} 

// Funciones de atencion de syscalls --------------------------------------------------------------------------------------------

void atender_exit(int socket_cpu){
    finalizar_nuevoPCB(socket_cpu, "EXIT");
}

void atender_iniciar_proceso(int socket_cpu, char* path_instrucciones, uint32_t prioridad){
    crear_proceso(path_instrucciones, prioridad, socket_cpu);
}

void atender_sleep(int socket, uint32_t milisegundos){
    t_paquete* sleep = crear_paquete(DATA_IO);
    agregar_a_paquete(sleep, milisegundos, sizeof(uint32_t));
    enviar_paquete(sleep, socket);

    recibir_paquete(socket);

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

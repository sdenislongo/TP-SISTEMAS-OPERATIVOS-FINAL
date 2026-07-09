#include "atencion_cpu.h"
#include "schedulerMain.h"
#include "procesos.h"
#include "planificador.h"
#include "mutex.h"
#include "estructuras.h"

t_queue* cola_cpus_libres;
sem_t sem_cpus_libres; 
pthread_mutex_t mutex_cpus_libres;

int atender_CPU(int32_t id_cpu, int socket_cpu){
    agregar_cpu_libre(socket_cpu);

    while(1){
        t_paquete* syscall = recibir_paquete(socket_cpu);

        if (syscall == NULL) {
            log_warning(logger, "CPU %d desconectada", id_cpu);
        return -1;
        }

        op_code tipo_syscall = syscall->codigo_operacion;

        void* stream = syscall->buffer->stream;

        t_pcb* proceso_actual = buscar_pcb_por_socket_cpu(socket_cpu);
    
        if(proceso_actual == NULL){
            log_error(logger, "No hay proceso ejecutando en CPU %d", id_cpu);
            eliminar_paquete(syscall);
            continue;
        }

        switch (tipo_syscall){ //En los casos donde se bloquee o finalice el proceso, deberan haber funciones del planificador que lo hagan
            case EXIT:{
                char* motivo_exit;
                deserializar_cadena(&stream, &motivo_exit);
                atender_exit(socket_cpu);
                log_info(logger, "## (%d) finalizó su ejecución con motivo de %s", proceso_actual->PID, motivo_exit);
                break;
            }
            //REVISAAARR HAY QUE PASAAR EL PROCESO A READY?
            case INIT_PROC:{
                char* path_instrucciones;
                deserializar_cadena(&stream, &path_instrucciones);

                uint32_t prioridad;
                deserializar_numero(&stream, &prioridad);

                atender_iniciar_proceso(socket_cpu, path_instrucciones, prioridad);

                free(path_instrucciones);
                break;
            }
            case SLEEP:{
                // SE DEBE BLOQUEAR PROCESO
                //se bloquea el proceso que hizo la syscall de sleep
                pasar_exec_a_block(proceso_actual);
                agregar_cpu_libre(socket_cpu);
                uint32_t milisegundos;
                deserializar_numero(&stream, &milisegundos);
                atender_sleep(proceso_actual, milisegundos);
                break;
            }
            case STDOUT:{
                // SE DEBE BLOQUEAR PROCESO
                //se bloquea el proceso que hizo la syscall de sleep
                pasar_exec_a_block(proceso_actual);
                agregar_cpu_libre(socket_cpu);
                
                // CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
                
                uint32_t direccion_logica;
                deserializar_numero(&stream, &direccion_logica);
                uint32_t tamanio_a_leer;
                deserializar_numero(&stream, &tamanio_a_leer);
                // ← sin free de la direccion_logica, IO se encarga

                atender_stdout(proceso_actual, tamanio_a_leer, direccion_logica);                
                break;
            }
            case STDIN:{
                //se bloquea el proceso que hizo la syscall de sleep
                pasar_exec_a_block(proceso_actual);
                agregar_cpu_libre(socket_cpu);
                
                uint32_t direccion_logica;
                deserializar_numero(&stream, &direccion_logica);
                uint32_t tamanio_a_leer;
                deserializar_numero(&stream, &tamanio_a_leer);
                // ← sin free de la direccion_logica, IO se encarga

                atender_stdin(proceso_actual, tamanio_a_leer, direccion_logica);// CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
                
                break;
            }
            case MEM_ALLOC:{
                uint32_t id_segmento;
                deserializar_numero(&stream, &id_segmento);
                uint32_t tamanio;
                deserializar_numero(&stream, &tamanio);

                atender_mem_alloc(id_segmento, tamanio);
                break;
            }
            case MEM_FREE:{
                uint32_t id_segmento;
                deserializar_numero(&stream, &id_segmento);

                atender_mem_free(id_segmento);
                break;
            }
            //REVISAAAARR NO SE ESTA PASANDO A READY EL PROCESO
            case MUTEX_CREATE:{
                char* nombre_mutex;
                deserializar_cadena(&stream, &nombre_mutex);

                atender_creacion_mutex(nombre_mutex); // CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
                free(nombre_mutex);
                break;
            }
            case MUTEX_LOCK:{
                char* nombre_mutex;
                deserializar_cadena(&stream, &nombre_mutex);
                atender_lock_mutex(nombre_mutex, proceso_actual, socket_cpu); // CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
                //Se maneja en su interior si se bloquea el proceso o no
                free(nombre_mutex);
                break;
            }
            //REVISAR NO HAY QUE PASARLO A READY?
            case MUTEX_UNLOCK:{
                char* nombre_mutex;
                deserializar_cadena(&stream, &nombre_mutex);

                atender_unlock_mutex(nombre_mutex, proceso_actual); // CHECKPOINT 2 XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
                free(nombre_mutex);
                break;
            }
            case INTERRUPTION_ACK:{
                uint32_t pid;
                deserializar_numero(&stream, &pid);

                if(pid == proceso_actual->PID){
                    pasar_exec_a_ready(proceso_actual);
                    agregar_cpu_libre(socket_cpu);
                }
                else{
                    log_error(logger, "NO SE PUDO DESALOJAR EL PROCESO, PID RECIBIDO: %d != PID PROCESO_ACTUAL: %d",pid, proceso_actual->PID);
                    return EXIT_FAILURE;
                }
            }
            default:{
                log_warning(logger, "SYSCALL no valida o CPU %d desconectada", id_cpu);
                return EXIT_FAILURE;
            }
        
        }
    eliminar_paquete(syscall);
    }
}

// Funciones de atencion de syscalls --------------------------------------------------------------------------------------------

void atender_exit(int socket_cpu){
    //Se finalizo el proceso
    finalizar_proceso(socket_cpu, "EXIT");

    //Se marco la CPU como libre para que el planificador pueda usarla para otro proceso
    agregar_cpu_libre(socket_cpu);
}

void atender_sleep(t_pcb* proceso_solicitante, uint32_t milisegundos)
{
    //se crea el pedido de IO para el sleep y se agrega a la cola de IO
    t_pedido_io* pedido_sleep = malloc(sizeof(t_pedido_io));
    
    pedido_sleep->tipo = IO_SLEEP;
    pedido_sleep->pid = proceso_solicitante->PID;
    pedido_sleep->milisegundos = milisegundos;

    pthread_mutex_lock(&mutex_cola_io);
    queue_push(cola_io, pedido_sleep);
    pthread_mutex_unlock(&mutex_cola_io);

    sem_post(&sem_hay_io_en_cola);

    sem_wait(&sem_finalizo_io_sleep); // Se espera a que termine la IO y cuando lo haga se desbloquea
    
    log_info(logger,":## %d finalizó IO y pasa a READY / SUSP. READY", proceso_solicitante->PID); // Aca hay que evaluar si esta suspendido o no
    pasar_block_a_ready(proceso_solicitante);
}

void atender_stdout(t_pcb* proceso_solicitante, uint32_t tamanio_a_leer, uint32_t direccion_logica){
    t_pedido_io* pedido_stdout = malloc(sizeof(t_pedido_io));
    pedido_stdout->tipo = IO_STDOUT;
    pedido_stdout->pid = proceso_solicitante->PID;
    pedido_stdout->tamanio = tamanio_a_leer;
    pedido_stdout->direccion_logica = direccion_logica;


    pthread_mutex_lock(&mutex_cola_io);
    queue_push(cola_io, pedido_stdout);
    pthread_mutex_unlock(&mutex_cola_io);

    sem_post(&sem_hay_io_en_cola);

    sem_wait(&sem_finalizo_io_stdout); // Se espera a que termine la IO y cuando lo haga se desbloquea

    log_info(logger,":## %d finalizó IO y pasa a READY / SUSP. READY", proceso_solicitante->PID); // Aca hay que evaluar si esta suspendido o no
    pasar_block_a_ready(proceso_solicitante);
}

void atender_stdin(t_pcb* proceso_solicitante, uint32_t tamanio_a_escribir, uint32_t direccion_logica){
    t_pedido_io* pedido_stdout = malloc(sizeof(t_pedido_io));
    pedido_stdout->tipo = IO_STDIN;
    pedido_stdout->pid = proceso_solicitante->PID;
    pedido_stdout->tamanio = tamanio_a_escribir;
    pedido_stdout->direccion_logica = direccion_logica;

    pthread_mutex_lock(&mutex_cola_io);
    queue_push(cola_io, pedido_stdout);
    pthread_mutex_unlock(&mutex_cola_io);

    sem_post(&sem_hay_io_en_cola);

    sem_wait(&sem_finalizo_io_stdin); // Se espera a que termine la IO y cuando lo haga se desbloquea
    pasar_block_a_ready(proceso_solicitante);
    log_info(logger,":## %d finalizó IO y pasa a READY / SUSP. READY", proceso_solicitante->PID); // Aca hay que evaluar si esta suspendido o no
}

void atender_mem_alloc(uint32_t id_segmento, size_t tamanio){

}

void atender_mem_free(uint32_t id_segmento){

}

//REVISAAAAAAAAR ESTA 
void atender_iniciar_proceso(int socket_cpu, char* path_instrucciones, uint32_t prioridad){
    crear_proceso(path_instrucciones, prioridad, socket_cpu);
}

void atender_creacion_mutex(char* nombre_mutex){
    
    pthread_mutex_lock(&mutex_lista_pseudo_mutex);
    
    if(buscar_mutex(nombre_mutex) != NULL){
        pthread_mutex_unlock(&mutex_lista_pseudo_mutex);
        log_warning(logger, "Mutex %s ya existe", nombre_mutex);
        return;
    }
    
    pseudo_mutex_t* mutex_nuevo = malloc(sizeof(pseudo_mutex_t));
    mutex_nuevo->nombre = strdup(nombre_mutex);
    mutex_nuevo->valor = 1;
    mutex_nuevo->lista = list_create();
    mutex_nuevo->proceso_act = NULL;

    list_add(lista_pseudo_mutex, mutex_nuevo);

    pthread_mutex_unlock(&mutex_lista_pseudo_mutex);

    log_info(logger, "Mutex %s creado", nombre_mutex);

}

void atender_lock_mutex(char* nombre_mutex, t_pcb* proceso, int cpu){

    pthread_mutex_lock(&mutex_lista_pseudo_mutex);

    pseudo_mutex_t* mutex = buscar_mutex(nombre_mutex);
    if(mutex == NULL){
        pthread_mutex_unlock(&mutex_lista_pseudo_mutex);
        log_warning(logger, "Mutex %s no existe", nombre_mutex);
        return;
    }

    bool se_bloquea = wait_pseudo_mutex(mutex, proceso);

    pthread_mutex_unlock(&mutex_lista_pseudo_mutex);

    if(se_bloquea){
        //creamos el paquete para enviar la interrupción de fin de quantum a la CPU
        t_paquete* paquete = crear_paquete(DESALOJO_CPU);

        //agregamos el PID del proceso al paquete
        agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));
        enviar_paquete(paquete, cpu);
        eliminar_paquete(paquete);

        t_paquete* paquete_mutex_bloqueado = recibir_paquete(cpu); // Se espera a que CPU acknowledgee la idea
        if(paquete_mutex_bloqueado->codigo_operacion == INTERRUPTION_ACK){
            pasar_exec_a_block(proceso);
            setear_herencia_de_prioridades(mutex, proceso); //SE CHEQUEA SI HAY INVERSION DE PRIORIDADES (POR OBVIAMENTE FALTABA)
            agregar_cpu_libre(cpu);
        }
    }
    else {
        t_paquete* paquete_mutex_no_bloqueado = crear_paquete(MUTEX_NO_BLOQUEADO);
        enviar_paquete(paquete_mutex_no_bloqueado, cpu);
        eliminar_paquete(paquete_mutex_no_bloqueado);
    }

    return;
}

void atender_unlock_mutex(char* nombre_mutex, t_pcb* proceso){
    
    pthread_mutex_lock(&mutex_lista_pseudo_mutex);

    pseudo_mutex_t* mutex = buscar_mutex(nombre_mutex);
    if(mutex == NULL){
        pthread_mutex_unlock(&mutex_lista_pseudo_mutex);
        log_warning(logger, "Mutex %s no existe", nombre_mutex);
        return;
    }

    if(mutex->proceso_act != proceso){ // VERIFICO SI NO HUBO NINGUN ERROR Y UN PROCESO ENTRO A LA ZONA CRITICA SIN MI PERMISO UWU
    pthread_mutex_unlock(&mutex_lista_pseudo_mutex);
    log_warning(logger, "Proceso %d no es dueño del mutex %s", proceso->PID, nombre_mutex);
    return;
    }

    t_pcb* proceso_desbloqueado = signal_pseudo_mutex(mutex);

    pthread_mutex_unlock(&mutex_lista_pseudo_mutex);

    if(proceso_desbloqueado != NULL){ 
        pasar_block_a_ready(proceso_desbloqueado); 
        quitear_herencia_de_prioridades(proceso_desbloqueado);
    }

    return;
}




// Funciones auxiliares

void setear_herencia_de_prioridades(pseudo_mutex_t* mutex, t_pcb* proceso){
    t_pcb* proceso_con_prioridad_maxima = list_get_maximum(mutex->lista, obtener_prioridad_mayor);
    uint16_t mayor_prioridad = proceso_con_prioridad_maxima->prioridad_original;
    if(proceso->prioridad_actual < mayor_prioridad) {

        log_info(logger, "## %u Cambio de prioridad: %u - %u", proceso->PID, proceso->prioridad_actual, mayor_prioridad);
        proceso->prioridad_actual = mayor_prioridad;
    }
}

void quitear_herencia_de_prioridades(t_pcb* proceso){
    if(proceso->prioridad_actual != proceso->prioridad_original) proceso->prioridad_actual = proceso->prioridad_original;

    pthread_mutex_lock(&mutex_lista_pseudo_mutex); //Activar mutex
    t_list* lista_pseudo_mutex_con_mi_proceso = lista_filtrada_con_mutex_con_mi_proceso(lista_pseudo_mutex,proceso);
    pthread_mutex_unlock(&mutex_lista_pseudo_mutex); //Desactivar mutex

    int i = 0;
    uint16_t mayor_prioridad = 0;

    while(i<list_size(lista_pseudo_mutex_con_mi_proceso)){
        pseudo_mutex_t* mutex_actual = (pseudo_mutex_t*) list_get(lista_pseudo_mutex_con_mi_proceso, i);
        t_pcb* proceso_con_prioridad_buscada = list_get_maximum(mutex_actual->lista, obtener_prioridad_mayor);
        if(mayor_prioridad < proceso_con_prioridad_buscada->prioridad_original) mayor_prioridad = proceso_con_prioridad_buscada->prioridad_original;;
        i++;
    }

    if(proceso->prioridad_actual < mayor_prioridad) proceso->prioridad_actual = mayor_prioridad;
    list_destroy(lista_pseudo_mutex_con_mi_proceso);
}

void agregar_cpu_libre(int socket_cpu){

    int* socket_guardado = malloc(sizeof(int));

    if(socket_guardado == NULL) {
        log_error(logger, "No se pudo reservar memoria para agregar CPU libre");
        return;
    }

    *socket_guardado = socket_cpu;


    pthread_mutex_lock(&mutex_cpus_libres);
    queue_push(cola_cpus_libres, socket_guardado);
    pthread_mutex_unlock(&mutex_cpus_libres);

    sem_post(&sem_cpus_libres);

    log_debug(logger, "CPU con socket %d agregada a lista de CPUs libres", socket_cpu);
}

int obtener_cpu_libre(void)
{
    pthread_mutex_lock(&mutex_cpus_libres);

    int* socket_guardado = queue_pop(cola_cpus_libres);

    pthread_mutex_unlock(&mutex_cpus_libres);

    if (socket_guardado == NULL) {
        return -1;
    }

    int socket_cpu = *socket_guardado;
    free(socket_guardado);

    return socket_cpu;
}

void devolver_cpu_libre(int socket_cpu)
{
    if (socket_cpu == -1) {
        return;
    }

    agregar_cpu_libre(socket_cpu);
}
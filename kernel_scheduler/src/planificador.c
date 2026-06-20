#include "planificador.h"
#include "estructuras.h"
#include "schedulerMain.h"
#include "procesos.h"
#include "schedulerMain.h"
#include "atencion_cpu.h"
#include "atencion_io_cpu.h"

bool esCMN;

void iniciar_hilos_planificadores(void)
{
    pthread_t hilo_largo_plazo;
    pthread_t hilo_corto_plazo;

    pthread_create(&hilo_largo_plazo, NULL, planificador_largo_plazo, NULL);
    pthread_detach(hilo_largo_plazo);

    pthread_create(&hilo_corto_plazo, NULL, planificador_corto_plazo, NULL);
    pthread_detach(hilo_corto_plazo);

    log_debug(logger, "Planificadores de largo y corto plazo iniciados");
}

void inicializar_estructuras_planificador(void)
{
    esCMN = !strcmp(config_get_string_value(config, "PLANIFICATION_ALGORITHM"), "CMN");
    cola_new = queue_create();

    if(esCMN){
        char** lista_algoritmos_CMN = config_get_array_value(config, "QUEUES_ALGORITHMS");
        char* desalojo_entre_colas = config_get_string_value(config, "QUEUE_PREEMPTION");

        int cantidad_colas = string_array_size(lista_algoritmos_CMN);
        cola_ready = malloc(cantidad_colas * sizeof(t_queue*));
        
        for (int i = 0; i < cantidad_colas; i++){
            cola_ready[i] = queue_create();
        }
    }

    else {
        cola_ready = malloc(sizeof(t_queue*));

        if (cola_ready == NULL) {
            log_error(logger, "No se pudo reservar memoria para cola READY");
            exit(EXIT_FAILURE);
        }

        cola_ready[0] = queue_create();
    }

    lista_exec = list_create();
    lista_block = list_create();

    // Colas/listas auxiliares
    cola_io = queue_create();
    cola_cpus_libres = queue_create();
    lista_pseudo_mutex = list_create();

    // Mutex principales
    pthread_mutex_init(&mutex_new, NULL);
    pthread_mutex_init(&mutex_ready, NULL);
    pthread_mutex_init(&mutex_exec, NULL);
    pthread_mutex_init(&mutex_block, NULL);

    // Mutex auxiliares
    pthread_mutex_init(&mutex_cola_io, NULL);
    pthread_mutex_init(&mutex_cpus_libres, NULL);
    pthread_mutex_init(&mutex_lista_pseudo_mutex, NULL);

    // Semáforos principales
    sem_init(&sem_new, 0, 0);
    sem_init(&sem_ready, 0, 0);
    sem_init(&sem_cpus_libres, 0, 0);

    // Semáforo auxiliar de IO
    sem_init(&sem_hay_io_en_cola, 0, 0);
    sem_init(&sem_finalizo_io_stdin, 0, 0);
    sem_init(&sem_finalizo_io_stdout, 0, 0);
    sem_init(&sem_finalizo_io_sleep, 0, 0);

    log_info(logger, "Planificador inicializado - Colas, listas, mutex y semaforos creados");
}

//agregamos un proceso a la cola de new, se llama desde el planificador de largo plazo
void agregar_new(t_pcb* proceso) {
    if (proceso == NULL) {
        log_error(logger, "No se puede agregar a NEW un proceso NULL");
        return;
    }

    //semaforo para controlar el acceso a la cola de new 
    pthread_mutex_lock(&mutex_new);

    //Agregamos el proceso a la cola de new
    queue_push(cola_new, proceso);

    log_debug(logger, "PID %u agregado a cola NEW - Tamaño cola NEW: %d",proceso->PID,queue_size(cola_new));

    pthread_mutex_unlock(&mutex_new);

    // semaforo para indicar que hay un proceso en new para planificar
    sem_post(&sem_new);
}

void agregar_ready(t_pcb* proceso)
{
    //validamos que el proceso no sea NULL
    if (proceso == NULL) {
        log_error(logger, "No se puede agregar a READY un proceso NULL");
        return;
    }
    
    //semaforo para controlar el acceso a la cola de ready
    pthread_mutex_lock(&mutex_ready);

    //agregamos el proceso a la cola de ready
    if(esCMN){
        queue_push(cola_ready[proceso->prioridad_actual], proceso);
        log_debug(logger, "PID %u agregado a cola READY - Tamaño cola READY: %d",proceso->PID, queue_size(cola_ready[proceso->prioridad_actual]));
    }
    else{
        queue_push(cola_ready[0], proceso);
        log_debug(logger, "PID %u agregado a cola READY - Tamaño cola READY: %d",proceso->PID, queue_size(cola_ready[0]));
    }

    pthread_mutex_unlock(&mutex_ready);

    //semaforo para indicar que hay un proceso en ready para planificar
    sem_post(&sem_ready);
}

t_pcb* sacar_de_ready(uint16_t prioridad)
{
    //semaforo para controlar el acceso a la cola de ready
    pthread_mutex_lock(&mutex_ready);
    //obtenemos el proceso de la cola de ready
    t_pcb* proceso = queue_pop(cola_ready[prioridad]);
    pthread_mutex_unlock(&mutex_ready);

    //si no hay procesos en ready, devolvemos NULL
    if (proceso == NULL) {
        log_warning(logger, "Se intentó sacar de READY, pero cola_ready estaba vacía");
        return NULL;
    }

    log_debug(logger, "PID %u sacado de cola READY - Tamaño cola READY: %d", proceso->PID, queue_size(cola_ready[prioridad]));

    return proceso;
}

void pasar_ready_a_exec(t_pcb* proceso, int socket_cpu)
{
    //asignamos la CPU al proceso
    proceso->socket_cpu = socket_cpu;

    //cambiamos el estado del proceso a exec
    cambiar_estado(proceso, ESTADO_EXEC);

    //semaforo para controlar el acceso a la lista de exec
    pthread_mutex_lock(&mutex_exec);
    //agregamos el proceso a la lista de exec
    list_add(lista_exec, proceso);
    pthread_mutex_unlock(&mutex_exec);

    log_debug(logger, "PID %u agregado a lista EXEC - Socket CPU: %d - Tamaño lista EXEC: %d", proceso->PID,socket_cpu,list_size(lista_exec));

    //enviamos el proceso a la CPU para que comience su ejecución
    enviar_proceso_a_cpu(proceso, socket_cpu);
}

void pasar_exec_a_block(t_pcb* proceso)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede pasar EXEC -> BLOCK un proceso NULL");
        return;
    }
    
    //semaforo para controlar el acceso a la lista de exec
    pthread_mutex_lock(&mutex_exec);
    //removemos el proceso de la lista de exec
    list_remove_element(lista_exec, proceso);
    pthread_mutex_unlock(&mutex_exec);

    //cambiamos el estado del proceso a block
    cambiar_estado(proceso, ESTADO_BLOCK);

    //semaforo para controlar el acceso a la lista de block
    pthread_mutex_lock(&mutex_block);
    //agregamos el proceso a la lista de block
    list_add(lista_block, proceso);
    pthread_mutex_unlock(&mutex_block);
}

void pasar_block_a_ready(t_pcb* proceso)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede pasar BLOCK -> READY: proceso NULL");
        return;
    }

    pthread_mutex_lock(&mutex_block);
    list_remove_element(lista_block, proceso);
    pthread_mutex_unlock(&mutex_block);

    cambiar_estado(proceso, ESTADO_READY);

    log_debug(logger, "PID %u removido de lista BLOCK - Tamaño lista BLOCK: %d", proceso->PID, list_size(lista_block));

    agregar_ready(proceso);
}

void enviar_proceso_a_cpu(t_pcb* proceso, int socket_cpu)
{
    //validamos que el proceso no sea NULL
    if (proceso == NULL) {
        log_error(logger, "No se puede enviar a CPU un proceso NULL");
        return;
    }

    //creamos el paquete para enviar el proceso a la CPU
    t_paquete* paquete = crear_paquete(EXEC_PROCESO);

    //agregamos el PID del proceso al paquete
    agregar_a_paquete(paquete, &(proceso->PID), sizeof(uint32_t));

    //enviamos el paquete a la CPU para que ejecute el proceso por el socket
    enviar_paquete(paquete, socket_cpu);

    //liberamos la memoria del paquete
    eliminar_paquete(paquete);

    log_debug(logger,"PID %u enviado a CPU por socket %d",proceso->PID,socket_cpu);
}

void pasar_exec_a_ready(t_pcb* proceso)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede pasar EXEC -> READY: proceso NULL");
        return;
    }

    pthread_mutex_lock(&mutex_exec);
    list_remove_element(lista_exec, proceso);
    pthread_mutex_unlock(&mutex_exec);

    proceso->socket_cpu = -1;

    cambiar_estado(proceso, ESTADO_READY);

    agregar_ready(proceso);
}

// Funciones auxiliares para otras --------------------------------------------------------

/*void enviar_proceso_nuevo(t_pcb* proceso, int socket_kernel_memory){ // Esto se llama en la funcion de crear proceso
    t_paquete* paquete = crear_paquete(CREAR_PROCESO);
    agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));
    agregar_a_paquete(paquete, proceso->path_proceso, proceso->tamanio_path);
    enviar_paquete(paquete, socket_kernel_memory);
    eliminar_paquete(paquete);
}*/











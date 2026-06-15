#include "planificador.h"
#include "estructuras.h"
#include "schedulerMain.h"
#include "procesos.h"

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

    cola_new = queue_create();

    if(config_get_string_value(config, "PLANIFICATION_ALGORITHM") == "CMN"){
        char** lista_algoritmos_CMN = config_get_array_value(config, "QUEUES_ALGORITHMS");
        char* desalojo_entre_colas = config_get_string_value(config, "QUEUE_PREEMPTION");
        int cantidad_colas = string_array_size(lista_algoritmos_CMN);
        for (int i = 0; i < cantidad_colas; i++){
            cola_ready[i] = queue_create();
        }
    }
    else{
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

    log_info(logger, "Planificador inicializado - Colas, listas, mutex y semaforos creados");
}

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

void* planificador_largo_plazo(void* arg)
{
    while (1) {
        log_debug(logger, "Planificador largo plazo esperando procesos en NEW");
        
        //semafaro para indicar que hay un proceso en new para planificar
        sem_wait(&sem_new);

        //semaforo para controlar el acceso a la cola de new
        pthread_mutex_lock(&mutex_new);
        //obtenemos el proceso de la cola de new
        t_pcb* proceso = queue_pop(cola_new);
        pthread_mutex_unlock(&mutex_new);

        if (proceso == NULL) {
            log_warning(logger, "sem_new despertó, pero cola_new estaba vacía");
            continue;
        }
        
        log_debug(logger, "Planificador largo plazo tomó PID %u de cola NEW", proceso->PID);

        //cambiar el estado del proceso a ready
        cambiar_estado(proceso, ESTADO_READY);

        //lo agregamos a la cola de ready
        agregar_ready(proceso);

        log_debug(logger, "PID %u agregado a READY por planificador largo plazo", proceso->PID);
    }
    return NULL;
}

void agregar_ready(t_pcb* proceso)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede agregar a READY un proceso NULL");
        return;
    }
    
    //semaforo para controlar el acceso a la cola de ready
    pthread_mutex_lock(&mutex_ready);

    //agregamos el proceso a la cola de ready
    queue_push(cola_ready, proceso);

    log_debug(logger, "PID %u agregado a cola READY - Tamaño cola READY: %d",proceso->PID,queue_size(cola_ready));

    pthread_mutex_unlock(&mutex_ready);

    //semaforo para indicar que hay un proceso en ready para planificar
    sem_post(&sem_ready);
}

/*void pasar_new_ready(){
    t_pcb* proceso = queue_pop(cola_new);
    
    proceso->estado = ESTADO_READY;

    log_info(logger, "## (%d) Pasa del estado NEW al estado READY");
    queue_push(cola_ready, proceso);
}*/

/*void ejecutar_proceso(int socket_cpu){
    t_pcb* proceso = queue_pop(cola_ready);

    t_paquete* paquete = crear_paquete(EXEC_PROCESO);

    agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));
    enviar_paquete(paquete, socket_cpu);
    eliminar_paquete(paquete);
    list_add(lista_exec, proceso);

    log_info(logger, "## (%d) Pasa del estado READY al estado EXEC", proceso->PID);
    proceso->estado = ESTADO_EXEC;
    proceso->socket_cpu = socket_cpu; // Se le asigna el socket donde esta ejecutando el proceso

}*/

void pasar_ready_a_exec(t_pcb* proceso, int socket_cpu)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede pasar READY -> EXEC: proceso NULL");
        return;
    }

    cambiar_estado(proceso, ESTADO_EXEC);

    proceso->socket_cpu = socket_cpu;

    pthread_mutex_lock(&mutex_exec);
    list_add(lista_exec, proceso);
    pthread_mutex_unlock(&mutex_exec);

    log_debug(logger,
              "PID %u agregado a lista EXEC - Socket CPU: %d - Tamaño lista EXEC: %d",
              proceso->PID,
              socket_cpu,
              list_size(lista_exec));

    enviar_proceso_a_cpu(proceso, socket_cpu);
}

void pasar_block_a_ready(t_pcb* proceso)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede pasar BLOCK -> READY: proceso NULL");
        return;
    }

    cambiar_estado(proceso, ESTADO_READY);

    pthread_mutex_lock(&mutex_block);
    list_remove_by_condition(lista_block, (void*) proceso);
    pthread_mutex_unlock(&mutex_block);

    log_debug(logger,
              "PID %u removido de lista BLOCK - Tamaño lista BLOCK: %d",
              proceso->PID,
              list_size(lista_block));

    agregar_ready(proceso);
}


void* planificador_corto_plazo(void* arg)
{
    char* algoritmo = config_get_string_value(config, "PLANIFICATION_ALGORITHM");


    log_debug(logger, "Planificador de corto plazo iniciado con algoritmo: %s", algoritmo);

    if (strcmp(algoritmo, "FIFO") == 0) {
        planificar_FIFO();
    }
    else if (strcmp(algoritmo, "RR") == 0) {
        planificar_RR();
    }
    else if (strcmp(algoritmo, "CMN") == 0) {
        planificar_CMN();
    }
    else {
        log_error(logger, "Algoritmo de planificación no soportado: %s", algoritmo);
    }

    return NULL;
}

void planificar_FIFO(void)
{
    while (1) {
        sem_wait(&sem_ready);
        sem_wait(&sem_cpus_libres);

        t_pcb* proceso = sacar_de_ready();

        int socket_cpu = obtener_cpu_libre(); // Falta definirla 

        if (proceso == NULL) {
            log_warning(logger, "No se pudo planificar FIFO: proceso NULL");
            devolver_cpu_libre(socket_cpu); // Falta definir...
            continue;
        }

        if (socket_cpu == -1) {
            log_warning(logger, "No se pudo planificar FIFO: no hay CPU libre");
            agregar_ready(proceso);
            continue;
        }

        pasar_ready_a_exec(proceso, socket_cpu);
    }
}

t_pcb* sacar_de_ready(void)
{
    pthread_mutex_lock(&mutex_ready);
    t_pcb* proceso = queue_pop(cola_ready);
    pthread_mutex_unlock(&mutex_ready);

    if (proceso == NULL) {
        log_warning(logger, "Se intentó sacar de READY, pero cola_ready estaba vacía");
        return NULL;
    }

    log_debug(logger, "PID %u removido de cola READY - Tamaño cola READY: %d",
              proceso->PID,
              queue_size(cola_ready));

    return proceso;
}


void planificar_RR(void)
{
    while (1) {
        sem_wait(&sem_ready);
        sem_wait(&sem_cpus_libres);

        t_pcb* proceso = sacar_de_ready();
        int socket_cpu = obtener_cpu_libre(); // Falta definirla 

        if (proceso == NULL) {
            log_warning(logger, "No se pudo planificar RR: proceso NULL");
            devolver_cpu_libre(socket_cpu);
            continue;
        }

        if (socket_cpu == -1) {
            log_warning(logger, "No se pudo planificar RR: no hay CPU libre");
            agregar_ready(proceso);
            continue;
        }

        pasar_ready_a_exec(proceso, socket_cpu);

        iniciar_quantum_rr(proceso);
    }
}

void planificar_CMN(){
    char** lista_algoritmos_CMN = config_get_array_value(config, "QUEUES_ALGORITHMS");
    char* desalojo_entre_colas = config_get_string_value(config, "QUEUE_PREEMPTION");
    bool hay_desalojo_entre_colas;

    if (strcmp(desalojo_entre_colas, "TRUE")) hay_desalojo_entre_colas = true;
    else if (strcmp(desalojo_entre_colas, "FALSE")) hay_desalojo_entre_colas = false;
    else {
        log_error(logger, "No hay un valor valido en QUEUE_PREEMPTION");
        return EXIT_FAILURE;
    }

    int cantidad_colas = string_array_size(lista_algoritmos_CMN);

    for(int i = 0; i<cantidad_colas; i++){
        char* algoritmo_actual = lista_algoritmos_CMN[i];
        if (strcmp(algoritmo_actual, "FIFO")) planificar_FIFO(cola_ready[i]);
        else if (strcmp(algoritmo_actual, "RR")) planificar_RR(cola_ready[i]);
        else {
            log_error(logger, "No hay un valor valido en la lista de algoritmos de CMN");
            return EXIT_FAILURE;
        }
        /* Aca hay que trabajar con algo de las prioridades y 
        tener en cuenta lo de desalojo_entre_colas. FALTA BASTANTE */
    }
    string_array_destroy(lista_algoritmos_CMN);
}

void iniciar_quantum_rr(t_pcb* proceso)
{
    pthread_t hilo_quantum;

    t_pcb* proceso_quantum = proceso;

    pthread_create(&hilo_quantum, NULL, controlar_quantum_rr, proceso_quantum);
    pthread_detach(hilo_quantum);

    log_debug(logger,
              "Quantum RR iniciado para PID %u",
              proceso->PID);
}

void* controlar_quantum_rr(void* arg)
{
    t_pcb* proceso = (t_pcb*) arg;

    int quantum = config_get_int_value(config, "RR_QUANTUM");

    usleep(quantum * 1000);

    if (proceso->estado == ESTADO_EXEC) {
        log_info(logger, "## (%u) - Desalojado por fin de quantum", proceso->PID);

        enviar_interrupcion_fin_quantum(proceso);
    }

    return NULL;
}

void enviar_interrupcion_fin_quantum(t_pcb* proceso)
{
    t_paquete* paquete = crear_paquete(INTERRUPCION_FIN_QUANTUM);

    agregar_a_paquete(paquete, &(proceso->PID), sizeof(uint32_t));

    log_debug(logger,
              "Enviando interrupción FIN_QUANTUM a CPU - PID %u - Socket CPU %d",
              proceso->PID,
              proceso->socket_cpu);

    enviar_paquete(paquete, proceso->socket_cpu);

    eliminar_paquete(paquete);
}

// Funciones auxiliares para otras --------------------------------------------------------

/*void enviar_proceso_nuevo(t_pcb* proceso, int socket_kernel_memory){ // Esto se llama en la funcion de crear proceso
    t_paquete* paquete = crear_paquete(CREAR_PROCESO);
    agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));
    agregar_a_paquete(paquete, proceso->path_proceso, proceso->tamanio_path);
    enviar_paquete(paquete, socket_kernel_memory);
    eliminar_paquete(paquete);
}*/











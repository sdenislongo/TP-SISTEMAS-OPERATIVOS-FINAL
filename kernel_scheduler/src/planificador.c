#include "planificador.h"
#include "estructuras.h"
#include "schedulerMain.h"
#include "procesos.h"
#include "schedulerMain.h"
#include "atencion_cpu.h"
#include "atencion_io_cpu.h"

bool esCMN;

typedef struct {
    uint32_t pid;
    int socket_cpu;
} t_args_quantum_rr;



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

void* planificador_corto_plazo(void* arg)
{
    log_debug(logger, "Hilo de corto plazo iniciado");

    //obtenemos el algoritmo de planificación del archivo de configuración
    char* algoritmo = config_get_string_value(config, "PLANIFICATION_ALGORITHM");

    log_debug(logger, "Planificador de corto plazo iniciado con algoritmo: %s", algoritmo);

    //Si el algoritmo es FIFO, se llama a la función de planificacion FIFO
    if (strcmp(algoritmo, "FIFO") == 0) {
        planificar_FIFO(0);
    }
    //Si el algoritmo es RR, se llama a la función de planificacion RR
    else if (strcmp(algoritmo, "RR") == 0) {
        planificar_RR(0);
    }
    else if (strcmp(algoritmo, "CMN") == 0) {
        planificar_CMN();
    }
    else {
        log_error(logger, "Algoritmo de planificación no soportado: %s", algoritmo);
    }

    return NULL;
}

void planificar_FIFO(uint16_t prioridad)
{
    while (1) {
        //semaforo para indicar que hay un proceso en ready para planificar
        sem_wait(&sem_ready);
        //semaforo para indicar que hay una CPU libre para planificar
        sem_wait(&sem_cpus_libres);

        //obtenemos el proceso de la cola de ready
        t_pcb* proceso = sacar_de_ready(prioridad);

        //obtenemos una CPU libre
        int socket_cpu = obtener_cpu_libre();

        //si no hay procesos en ready, devolvemos la CPU libre y seguimos esperando
        if (proceso == NULL) {
            log_warning(logger, "No se pudo planificar FIFO: no hay procesos en la cola de READY");
            devolver_cpu_libre(socket_cpu);
            continue;
        }

        //si no hay CPU libre, agregamos el proceso de nuevo a ready y seguimos esperando
        if (socket_cpu == -1) {
            log_warning(logger, "No se pudo planificar FIFO: no hay CPU libre");
            agregar_ready(proceso);
            continue;
        }

        pasar_ready_a_exec(proceso, socket_cpu);
    }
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

void planificar_RR(uint16_t prioridad)
{
    while (1) {
        //semaforo para indicar que hay un proceso en ready para planificar
        sem_wait(&sem_ready);
        sem_wait(&sem_cpus_libres);

        //obtenemos el proceso de la cola de ready
        t_pcb* proceso = sacar_de_ready(prioridad);
        //obtenemos una CPU libre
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
        //pasar el proceso a exec y asignarle la CPU
        pasar_ready_a_exec(proceso, socket_cpu);

        //iniciar el hilo de control de quantum para el proceso
        iniciar_quantum_rr(proceso);
    }
}

int planificar_CMN(){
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
        if (strcmp(algoritmo_actual, "FIFO")) planificar_FIFO(i);
        else if (strcmp(algoritmo_actual, "RR")) planificar_RR(i);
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
    //validamos que el proceso no sea NULL
    if (proceso == NULL) {
        log_error(logger, "No se puede iniciar quantum RR para proceso NULL");
        return;
    }

    //creamos los argumentos para el hilo de control de quantum
    t_args_quantum_rr* args = malloc(sizeof(t_args_quantum_rr));

    //validamos que se haya podido reservar memoria para los argumentos
    if (args == NULL) {
        log_error(logger, "No se pudo reservar memoria para argumentos de quantum RR");
        return;
    }

    //seteamos los argumentos para el hilo de control de quantum
    args->pid = proceso->PID;
    args->socket_cpu = proceso->socket_cpu;

    //creamos el hilo de control de quantum para el proceso
    pthread_t hilo_quantum;

    //validamos que se haya podido crear el hilo de control de quantum
    if (pthread_create(&hilo_quantum, NULL, controlar_quantum_rr, args) != 0) {
        log_error(logger, "No se pudo crear hilo de quantum RR para PID %u", proceso->PID);
        free(args);
        return;
    }

    pthread_detach(hilo_quantum);

    log_debug(logger, "Quantum RR iniciado para PID %u", proceso->PID);
}

void* controlar_quantum_rr(void* arg)
{
    //argumentos para el hilo de control de quantum
    t_args_quantum_rr* args = (t_args_quantum_rr*) arg;

    //quantum en milisegundos definido en el archivo de configuración
    int quantum = config_get_int_value(config, "RR_QUANTUM");

    //esperamos a que el quantum se cumpla
    usleep(quantum * 1000);

    //validamos que el proceso siga en exec después de que se cumpla el quantum
    if (proceso_sigue_en_exec(args->pid, args->socket_cpu)) {
        log_info(logger, "## (%u) - Desalojado por fin de quantum", args->pid);

        enviar_interrupcion_fin_quantum(args->pid, args->socket_cpu);
    }

    //liberamos la memoria de los argumentos
    free(args);

    return NULL;
}

//controlamos el quantum
static bool proceso_sigue_en_exec(uint32_t pid, int socket_cpu)
{
    //validamos que el proceso siga en exec después de que se cumpla el quantum
    bool sigue_en_exec = false;

    //semaforo para controlar el acceso a la lista de exec
    pthread_mutex_lock(&mutex_exec);

    //
    for (int i = 0; i < list_size(lista_exec); i++) {
        t_pcb* proceso = list_get(lista_exec, i);

        if (proceso->PID == pid &&
            proceso->socket_cpu == socket_cpu &&
            proceso->estado == ESTADO_EXEC) {
            sigue_en_exec = true;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_exec);

    return sigue_en_exec;
}

void enviar_interrupcion_fin_quantum(uint32_t pid, int socket_cpu)
{
    //validamos que el socket CPU no sea invalido
    if (socket_cpu == -1) {
        log_warning(logger, "No se puede enviar interrupción RR: socket CPU inválido para PID %u", pid);
        return;
    }

    //creamos el paquete para enviar la interrupción de fin de quantum a la CPU
    t_paquete* paquete = crear_paquete(DESALOJO_CPU);

    //agregamos el PID del proceso al paquete
    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));

    log_debug(logger, "Enviando interrupción FIN_QUANTUM a CPU - PID %u - Socket CPU %d", pid, socket_cpu);

    //enviamos el paquete a la CPU para que desaloje el proceso por el socket
    enviar_paquete(paquete, socket_cpu);

    //liberamos la memoria del paquete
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











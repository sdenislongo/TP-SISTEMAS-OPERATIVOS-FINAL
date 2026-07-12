#include "cortoPlazo.h"
#include "planificador.h"
#include "procesos.h"
#include "schedulerMain.h"
#include "atencion_cpu.h"

void* planificador_corto_plazo(void* arg)
{
    log_debug(logger, "Hilo de corto plazo iniciado");

    // El algoritmo se lee una vez al iniciar el hilo.
    // Según el enunciado, no cambia durante la prueba.
    char* algoritmo = config_get_string_value(config, "PLANIFICATION_ALGORITHM");

    // Leo todo lo referente a CMN
    char** lista_algoritmos_CMN = NULL;

    if(strcmp(algoritmo, "CMN") == 0 ){
        lista_algoritmos_CMN = config_get_array_value(config, "QUEUES_ALGORITHMS");
        char* desalojo_entre_colas = config_get_string_value(config, "QUEUE_PREEMPTION");

    }

    log_debug(logger, "Planificador de corto plazo iniciado con algoritmo: %s", algoritmo);

    while (1) {
        // Esperamos hasta que haya al menos un proceso READY.
        sem_wait(&sem_ready);

        // Esperamos hasta que haya una CPU libre.
        sem_wait(&sem_cpus_libres);

        // Tomamos una CPU libre.
        int socket_cpu = obtener_cpu_libre();

        if (socket_cpu == -1) {
            log_warning(logger, "No hay CPU libre aunque sem_cpus_libres fue liberado");
            continue;
        }

        // Tomamos el permiso de planificar: si hay una compactacion en curso,
        // quien la inicio ya tomo este semaforo y nos quedamos esperando aca
        // hasta que la libere al terminar.
        sem_wait(&sem_puede_planificar);

        // Seleccionamos el próximo proceso según el algoritmo configurado.
        // Todas las ramas reusan la misma CPU ya obtenida arriba.
        if (strcmp(algoritmo, "FIFO") == 0) {
            planificar_FIFO(socket_cpu, 0, true);
        }
        else if (strcmp(algoritmo, "RR") == 0) {
            planificar_RR(socket_cpu, 0, true);
        }
        else if (strcmp(algoritmo, "CMN") == 0) {
            planificar_CMN(lista_algoritmos_CMN, socket_cpu);
        }
        else {
            log_error(logger, "Algoritmo de planificación no soportado: %s", algoritmo);
        }

        // Devolvemos el permiso para que otra vuelta (u otra compactacion) pueda tomarlo
        sem_post(&sem_puede_planificar);
    }

    return NULL;
}

bool planificar_FIFO(int socket_cpu, uint16_t prioridad, bool liberar_cpu){

    //obtenemos el proceso de la cola de ready
    t_pcb* proceso = sacar_de_ready(prioridad);

    //si no hay procesos en ready, devolvemos la CPU libre y seguimos esperando
    if (proceso == NULL) {
        log_warning(logger, "No se pudo planificar FIFO: no hay procesos en la cola de READY de prioridad %d", prioridad);
        // Se devuelve solo si se lo permito con el booleano, el booleano es false cuando lo planifica CMN
        if(liberar_cpu){
            devolver_cpu_libre(socket_cpu);
        }
        return false;
    }

    //si no hay CPU libre, agregamos el proceso de nuevo a ready y seguimos esperando
    if (socket_cpu == -1) {
        log_warning(logger, "No se pudo planificar FIFO: no hay CPU libre");
        agregar_ready(proceso);
        return false; 
    }

    pasar_ready_a_exec(proceso, socket_cpu);
    return true;
}


bool planificar_RR(int socket_cpu, uint16_t prioridad, bool liberar_cpu)
{

    //obtenemos el proceso de la cola de ready
    t_pcb* proceso = sacar_de_ready(prioridad);
    
    if (proceso == NULL) {
        log_warning(logger, "No se pudo planificar RR: no hay procesos en la cola de READY de prioridad %d", prioridad);
        // Se devuelve solo si se lo permito con el booleano, el booleano es false cuando lo planifica CMN
        if(liberar_cpu){
            devolver_cpu_libre(socket_cpu);
        }
        return false;
    }

    if (socket_cpu == -1) {
        log_warning(logger, "No se pudo planificar RR: no hay CPU libre");
        agregar_ready(proceso);
        return false;
    }
    //pasar el proceso a exec y asignarle la CPU
    pasar_ready_a_exec(proceso, socket_cpu);

    //iniciar el hilo de control de quantum para el proceso
    iniciar_quantum_rr(proceso);
    return true;
} 

int planificar_CMN(char** lista_algoritmos_CMN, int socket_cpu){

    int cantidad_colas = string_array_size(lista_algoritmos_CMN);
    bool se_planifico = false;

    for(int i = 0; i<cantidad_colas; i++){
        char* algoritmo_actual = lista_algoritmos_CMN[i];
        if (strcmp(algoritmo_actual, "FIFO") == 0){
            se_planifico = planificar_FIFO(socket_cpu, i, false);
        }
        else if (strcmp(algoritmo_actual, "RR") == 0) {
            se_planifico = planificar_RR(socket_cpu, i, false);
        }
        else {
            log_error(logger, "No hay un valor valido en la lista de algoritmos de CMN");
        }

        if(se_planifico) break;

    }

    if(!se_planifico){
        log_info(logger, "## No se ha podido planificar con CMN, todas las colas estaban vacias");
        devolver_cpu_libre(socket_cpu);
        return 0;
    }

    return 1;
}   

void intentar_desalojo_por_prioridad(t_pcb* proceso_nuevo){
    pthread_mutex_lock(&mutex_cpus_libres);
    bool hay_cpu_libre = (queue_size(cola_cpus_libres) > 0);
    pthread_mutex_unlock(&mutex_cpus_libres);

    if (hay_cpu_libre) {
        return; // hay CPU libre, nadie a quien desalojar
    }

    int socket_victima = buscar_cpu_victima(proceso_nuevo);
    if (socket_victima == -1) {
        return; // nadie ejecutando tiene prioridad peor que el recien llegado
    }

    realizar_desalojo_por_prioridad_cola(socket_victima);

}

bool realizar_desalojo_por_prioridad_cola(int socket_cpu){
    if(socket_cpu == -1) return false;

    t_pcb* proceso_a_desalojar = buscar_pcb_por_socket_cpu(socket_cpu);        
    if (proceso_a_desalojar == NULL) return false;   // por si acaso, nunca deberia pasar ya

    int indice_encontrado = -1;
    uint32_t pid_que_desaloja = 0;

    pthread_mutex_lock(&mutex_ready);

    for(int i = 0; i<proceso_a_desalojar->prioridad_actual; i++){
        if(queue_size(cola_ready[i]) > 0 ){
            t_pcb* proceso_que_desaloja = queue_peek(cola_ready[i]);
            pid_que_desaloja = proceso_que_desaloja->PID;
            indice_encontrado = i;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_ready);

    if (indice_encontrado == -1) return false;

    // Marco y mando bajo el mismo lock: si por una carrera fina otro hilo
    // ya lo estaba desalojando (entre el filtro de buscar_cpu_victima y
    // este punto), no mando un segundo paquete a la misma CPU
    pthread_mutex_lock(&mutex_exec);
    bool ya_en_desalojo = proceso_a_desalojar->desalojo_en_curso;
    if (!ya_en_desalojo) proceso_a_desalojar->desalojo_en_curso = true;
    pthread_mutex_unlock(&mutex_exec);

    if (ya_en_desalojo) return false;

    // Creamos el paquete para enviar la interrupción de fin de quantum a la CPU
    t_paquete* paquete = crear_paquete(DESALOJO_CPU);
    // Agregamos el PID del proceso al paquete
    agregar_a_paquete(paquete, &proceso_a_desalojar->PID, sizeof(uint32_t));
    enviar_paquete(paquete, socket_cpu);
    eliminar_paquete(paquete);   

    log_debug(logger, "## (%u) Prioridad: %u - Desalojado por cola más prioritaria por el proceso %u con prioridad %u",
    proceso_a_desalojar->PID, proceso_a_desalojar->prioridad_actual, pid_que_desaloja, indice_encontrado);
    return true;

}

int buscar_cpu_victima(t_pcb* proceso_nuevo){
    int socket_victima = -1;
    t_pcb* proceso_victima = NULL;
    uint32_t peor_prioridad = proceso_nuevo->prioridad_actual;

    pthread_mutex_lock(&mutex_exec); // Protegemos la lista de ejecucion

    for(int i = 0; i < list_size(lista_exec); i++) {
        t_pcb* proceso_ejecutando = list_get(lista_exec, i);

        if (proceso_ejecutando->desalojo_en_curso) continue; // ya se esta desalojando por otro camino, no lo vuelvo a elegir

        // Si el proceso en CPU tiene una prioridad PEOR (número mayor)
        if (proceso_ejecutando->prioridad_actual > peor_prioridad) {
            peor_prioridad = proceso_ejecutando->prioridad_actual;
            socket_victima = proceso_ejecutando->socket_cpu; // O como sea que obtengas su socket
            proceso_victima = proceso_ejecutando;
        }
    }

    pthread_mutex_unlock(&mutex_exec);
    
    return socket_victima;
}


void iniciar_quantum_rr(t_pcb* proceso)
{
    //validamos que el proceso no sea NULL
    if (proceso == NULL) {
        log_error(logger, "No se puede iniciar quantum RR para proceso NULL");
        return;
    }

    //creamos los argumentos para el hilo de control de quantum
    t_quantum_rr* args = malloc(sizeof(t_quantum_rr));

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
    t_quantum_rr* args = (t_quantum_rr*) arg;
    int quantum = config_get_int_value(config, "RR_QUANTUM");
    usleep(quantum * 1000);

    // ARRANCO ESTO PARA VER SI EL PROCESO YA ESTA SIENDO DESALOJADO POR OTRA COSA
    pthread_mutex_lock(&mutex_exec);

    t_pcb* proceso_actual_pcb = NULL;
    for (int i = 0; i < list_size(lista_exec); i++) {
        t_pcb* p = list_get(lista_exec, i);
        if (p->PID == args->pid && p->socket_cpu == args->socket_cpu && p->estado == ESTADO_EXEC) {
            proceso_actual_pcb = p;
            break;
        }
    }

    bool disparar = false;
    if (proceso_actual_pcb != NULL && !proceso_actual_pcb->desalojo_en_curso) {
        proceso_actual_pcb->desalojo_en_curso = true;
        disparar = true;
    }

    pthread_mutex_unlock(&mutex_exec);

    if (disparar) {
        log_info(logger, "## (%u) - Desalojado por fin de quantum", args->pid);
        enviar_interrupcion_fin_quantum(args->pid, args->socket_cpu);
    }

    free(args);
    return NULL;
}
//controlamos el quantum
bool proceso_sigue_en_exec(uint32_t pid, int socket_cpu)
{
    //validamos que el proceso siga en exec después de que se cumpla el quantum
    bool sigue_en_exec = false;

    //semaforo para controlar el acceso a la lista de exec
    pthread_mutex_lock(&mutex_exec);

    //recorremos la lista de exec para verificar que el proceso siga en exec y que esté asignado a la CPU correspondiente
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

void desalojar_toda_cpu(){
    /* Recorro lista_exec y marco los procesos a desalojar, pero NO llamo a
    agregar_ready mientras mutex_exec sigue tomado: si hay desalojo entre
    colas activo, agregar_ready -> buscar_cpu_victima intenta tomar
    mutex_exec de nuevo en el mismo hilo -> deadlock. Por eso separo en dos
    pasadas: primero marco y mando los paquetes bajo el lock, despues
    reencolo afuera. */

    t_list* procesos_a_reencolar = list_create();

    pthread_mutex_lock(&mutex_exec);

    for (int i = 0; i < list_size(lista_exec); i++) {
        t_pcb* proceso = list_get(lista_exec, i);

        if (proceso == NULL) {
            log_error(logger, "No se puede desalojar por compactacion un proceso: proceso NULL");
            continue;
        }

        if (proceso->desalojo_en_curso) {
            // Ya hay un DESALOJO_CPU en vuelo para este proceso (quantum RR
            // o desalojo entre colas). No mando un segundo paquete a la
            // misma CPU: cuando llegue su INTERRUPTION_ACK, pasar_exec_a_ready
            // lo va a sacar de lista_exec y reencolar por su cuenta.
            continue;
        }

        proceso->desalojo_en_curso = true;

        t_paquete* paquete_desalojo_por_compactacion = crear_paquete(DESALOJO_CPU);
        enviar_paquete(paquete_desalojo_por_compactacion, proceso->socket_cpu);
        eliminar_paquete(paquete_desalojo_por_compactacion);

        list_add(procesos_a_reencolar, proceso);
    }

    // Saco de lista_exec en una pasada aparte para no correr los indices
    // mientras recorro la lista arriba
    for (int j = 0; j < list_size(procesos_a_reencolar); j++) {
        list_remove_element(lista_exec, list_get(procesos_a_reencolar, j));
    }

    pthread_mutex_unlock(&mutex_exec);

    // Reencolo afuera de mutex_exec: agregar_ready puede necesitar tomarlo
    // de nuevo (buscar_cpu_victima) si hay desalojo entre colas
    for (int j = 0; j < list_size(procesos_a_reencolar); j++) {
        t_pcb* proceso = list_get(procesos_a_reencolar, j);

        devolver_cpu_libre(proceso->socket_cpu);
        proceso->socket_cpu = -1;

        cambiar_estado(proceso, ESTADO_READY);
        agregar_ready(proceso);
    }

    list_destroy(procesos_a_reencolar);
}
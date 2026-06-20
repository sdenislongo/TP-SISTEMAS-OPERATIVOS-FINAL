#include "cortoPlazo.h"
#include "planificador.h"
#include "procesos.h"
#include "schedulerMain.h"

void* planificador_corto_plazo(void* arg)
{
    log_debug(logger, "Hilo de corto plazo iniciado");

    // El algoritmo se lee una vez al iniciar el hilo.
    // Según el enunciado, no cambia durante la prueba.
    char* algoritmo = config_get_string_value(config, "PLANIFICATION_ALGORITHM");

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

        t_pcb* proceso = NULL;
        bool usa_quantum = false;

        // Seleccionamos el próximo proceso según el algoritmo configurado.
        if (strcmp(algoritmo, "FIFO") == 0) {
            proceso = seleccionar_fifo(0, &usa_quantum);
        }
        else if (strcmp(algoritmo, "RR") == 0) {
            proceso = seleccionar_rr(0, &usa_quantum);
        }
        else if (strcmp(algoritmo, "CMN") == 0) {
            proceso = seleccionar_cmn(&usa_quantum);
        }
        else {
            log_error(logger, "Algoritmo de planificación no soportado: %s", algoritmo);
            devolver_cpu_libre(socket_cpu);
            continue;
        }

        // Si por alguna inconsistencia el semáforo despertó pero no encontramos proceso,
        // devolvemos la CPU para no perderla.
        if (proceso == NULL) {
            log_warning(logger, "No se encontró proceso para planificar");
            devolver_cpu_libre(socket_cpu);
            continue;
        }

        log_debug(logger, "Corto plazo seleccionó PID %u - CPU socket %d - Usa quantum: %s", proceso->PID, socket_cpu, usa_quantum ? "SI" : "NO");

        // Pasamos READY -> EXEC y enviamos el proceso a CPU.
        pasar_ready_a_exec(proceso, socket_cpu);

        // Si el algoritmo elegido requiere quantum, iniciamos el contador RR.
        if (usa_quantum) {
            iniciar_quantum_rr(proceso);
        }
    }

    return NULL;
}

t_pcb* seleccionar_fifo(uint16_t prioridad, bool* usa_quantum)
{
    // FIFO no usa quantum.
    *usa_quantum = false;

    log_debug(logger, "Seleccionando proceso por FIFO desde READY[%u]", prioridad);

    return sacar_de_ready(prioridad);
}
/*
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
}*/

t_pcb* seleccionar_rr(uint16_t prioridad, bool* usa_quantum)
{
    // RR sí usa quantum.
    *usa_quantum = true;

    log_debug(logger, "Seleccionando proceso por RR desde READY[%u]", prioridad);

    return sacar_de_ready(prioridad);
}


/*void planificar_RR(uint16_t prioridad)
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
}*/

t_pcb* seleccionar_cmn(bool* usa_quantum)
{
    // CMN busca la cola READY más prioritaria que tenga procesos.
    // Asumimos que prioridad 0 es la más alta.
    pthread_mutex_lock(&mutex_ready);

    for (int prioridad = 0; prioridad < cantidad_colas_ready; prioridad++) {
        if (!queue_is_empty(cola_ready[prioridad])) {
            t_pcb* proceso = queue_pop(cola_ready[prioridad]);

            char* algoritmo_cola = algoritmos_colas_cmn[prioridad];

            if (strcmp(algoritmo_cola, "RR") == 0) {
                *usa_quantum = true;
            }
            else if (strcmp(algoritmo_cola, "FIFO") == 0) {
                *usa_quantum = false;
            }
            else {
                pthread_mutex_unlock(&mutex_ready);

                log_error(logger, "Algoritmo inválido en QUEUES_ALGORITHMS[%d]: %s", prioridad, algoritmo_cola);

                return NULL;
            }

            log_debug(logger, "CMN seleccionó PID %u desde READY[%d] - Algoritmo interno: %s - Tamaño restante: %d", proceso->PID, prioridad, algoritmo_cola, queue_size(cola_ready[prioridad]));

            pthread_mutex_unlock(&mutex_ready);

            return proceso;
        }
    }

    pthread_mutex_unlock(&mutex_ready);

    log_warning(logger, "CMN no encontró procesos en ninguna cola READY");

    return NULL;
}

/*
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
    //}
    //string_array_destroy(lista_algoritmos_CMN);
//}*/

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
    //argumentos para el hilo de control de quantum
    t_quantum_rr* args = (t_quantum_rr*) arg;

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
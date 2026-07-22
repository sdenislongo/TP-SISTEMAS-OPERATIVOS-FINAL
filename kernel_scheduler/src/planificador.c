#include "planificador.h"
#include "largoPlazo.h"
#include "cortoPlazo.h"
#include "medianoPlazo.h"
#include "procesos.h"
#include "schedulerMain.h"
#include "atencion_cpu.h"

bool esCMN;

int cantidad_colas_ready = 1;
char** algoritmos_colas_cmn = NULL;

char* desalojo_entre_colas = NULL ;
bool hay_desalojo_entre_colas = false; 

// Definicion real de las estructuras de mediano plazo (suspension)
t_list* lista_susp_ready;
t_list* lista_susp_block;
pthread_mutex_t mutex_suspension;

void iniciar_hilos_planificadores(void)
{
    pthread_t hilo_largo_plazo;
    pthread_t hilo_corto_plazo;

    pthread_create(&hilo_largo_plazo, NULL, planificador_largo_plazo, NULL);
    pthread_detach(hilo_largo_plazo);

    pthread_create(&hilo_corto_plazo, NULL, planificador_corto_plazo, NULL);
    pthread_detach(hilo_corto_plazo);

    iniciar_hilo_mediano_plazo();

    log_debug(logger, "Planificadores de largo, corto y mediano plazo iniciados");
}

void inicializar_estructuras_planificador(void)
{
    //leemos el algoritmo principal 
    char* algoritmo_planificacion = config_get_string_value(config, "PLANIFICATION_ALGORITHM");

    //CMN necesita varias colas de ready 
    esCMN = strcmp(algoritmo_planificacion, "CMN") == 0;

    log_debug(logger, "Inicializando estructuras del planificador con algoritmo: %s", algoritmo_planificacion);

    //cola new si es comun en todos los algoritmos
    cola_new = queue_create();

    if (esCMN) {
        // Para Colas Multinivel, QUEUES_ALGORITHMS define cuántas colas hay
        // y qué algoritmo usa cada cola.
        algoritmos_colas_cmn = config_get_array_value(config, "QUEUES_ALGORITHMS");

        cantidad_colas_ready = string_array_size(algoritmos_colas_cmn);

        desalojo_entre_colas = config_get_string_value(config, "QUEUE_PREEMPTION");
        hay_desalojo_entre_colas = (strcmp(desalojo_entre_colas, "TRUE") == 0);

        log_debug(logger, "CMN habilitado - Cantidad de colas READY: %d", cantidad_colas_ready);

        // Reservamos un array de colas.
        cola_ready = malloc(cantidad_colas_ready * sizeof(t_queue*));

        if (cola_ready == NULL) {
            log_error(logger, "No se pudo reservar memoria para colas READY CMN");
            exit(EXIT_FAILURE);
        }

        // Creamos una cola READY por cada nivel de prioridad.
        for (int i = 0; i < cantidad_colas_ready; i++) {
            cola_ready[i] = queue_create();

            log_debug(logger, "READY[%d] creada - Algoritmo interno: %s", i, algoritmos_colas_cmn[i]);
        }
    }
    else {
        // FIFO y RR usan una sola cola READY.
        // Como cola_ready es t_queue**, creamos un array de una sola posición.
        cantidad_colas_ready = 1;
        algoritmos_colas_cmn = NULL;

        cola_ready = malloc(sizeof(t_queue*));

        if (cola_ready == NULL) {
            log_error(logger, "No se pudo reservar memoria para cola READY");
            exit(EXIT_FAILURE);
        }

        cola_ready[0] = queue_create();

        log_debug(logger, "READY[0] creada para algoritmo %s", algoritmo_planificacion);
    }

    //listas de estados
    lista_exec = list_create();
    lista_block = list_create();

    // Listas de mediano plazo (suspension)
    lista_susp_ready = list_create();
    lista_susp_block = list_create();

    // Colas/listas auxiliares
    cola_io_stdin = queue_create();
    cola_io_stdout = queue_create();
    cola_io_sleep = queue_create();
    cola_cpus_libres = queue_create();
    lista_pseudo_mutex = list_create();

    // Mutex principales
    pthread_mutex_init(&mutex_new, NULL);
    pthread_mutex_init(&mutex_ready, NULL);
    pthread_mutex_init(&mutex_exec, NULL);
    pthread_mutex_init(&mutex_block, NULL);
    pthread_mutex_init(&mutex_suspension, NULL);

    // Mutex auxiliares
    pthread_mutex_init(&mutex_cola_io_stdin, NULL);
    pthread_mutex_init(&mutex_cola_io_stdout, NULL);
    pthread_mutex_init(&mutex_cola_io_sleep, NULL);
    pthread_mutex_init(&mutex_cpus_libres, NULL);
    pthread_mutex_init(&mutex_lista_pseudo_mutex, NULL);
    pthread_mutex_init(&mutex_mem_alloc, NULL);
    
    // Semáforos principales
    sem_init(&sem_new, 0, 0);
    sem_init(&sem_ready, 0, 0);
    sem_init(&sem_cpus_libres, 0, 0);

    // Semáforo auxiliar de IO
    sem_init(&sem_hay_io_stdin_en_cola, 0, 0);
    sem_init(&sem_hay_io_stdout_en_cola, 0, 0);
    sem_init(&sem_hay_io_sleep_en_cola, 0, 0);
    sem_init(&sem_finalizo_io_stdin, 0, 0);
    sem_init(&sem_finalizo_io_stdout, 0, 0);
    sem_init(&sem_finalizo_io_sleep, 0, 0);

    // Arranca en 1 (habilitado): la compactacion lo toma para pausar la
    // planificacion y lo devuelve al terminar, sin que nadie mas lo espere primero
    sem_init(&sem_puede_planificar, 0, 1);
    sem_init(&sem_ack_compactacion, 0, 0);


    log_debug(logger, "Planificador inicializado - Colas, listas, mutex y semaforos creados");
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


void agregar_ready(t_pcb* proceso){
    if (proceso == NULL) {
        log_error(logger, "No se puede agregar a READY un proceso NULL");
        return;
    }

    pthread_mutex_lock(&mutex_ready);

    if (esCMN) {
        // En CMN, la prioridad del proceso indica a qué cola READY entra.
        if (proceso->prioridad_actual >= cantidad_colas_ready) {
            pthread_mutex_unlock(&mutex_ready);

            log_error(logger, "PID %u con prioridad %u fuera del rango de colas CMN. Cantidad de colas: %d",proceso->PID,proceso->prioridad_actual,cantidad_colas_ready);

            return;
        }
        
        queue_push(cola_ready[proceso->prioridad_actual], proceso);

        log_debug(logger,"PID %u agregado a READY[%u] - Tamaño READY[%u]: %d", proceso->PID,proceso->prioridad_actual,proceso->prioridad_actual,queue_size(cola_ready[proceso->prioridad_actual]));

    }
    else {
        // FIFO y RR ignoran prioridad, por eso usan siempre READY[0].
        queue_push(cola_ready[0], proceso);

        log_debug(logger,"PID %u agregado a READY[0] - Tamaño READY[0]: %d",proceso->PID,queue_size(cola_ready[0]));
    }

    pthread_mutex_unlock(&mutex_ready);

    // Avisamos al corto plazo que hay un proceso READY.
    sem_post(&sem_ready);


    if(esCMN && hay_desalojo_entre_colas) {
            intentar_desalojo_por_prioridad(proceso);
    }

}

void cambiar_de_cola_ready(t_pcb* proceso){
    t_queue* cola_final = queue_create();

    pthread_mutex_lock(&mutex_ready);

    for(int prio = 0; prio < cantidad_colas_ready; prio++){ // Reviso cola por cola
        int tamanio_cola = queue_size(cola_ready[prio]);

        for(int i = 0; i < tamanio_cola; i++){ // Reviso todos los procesos de la cola
            t_pcb* proceso_quitado = queue_pop(cola_ready[prio]);
            if(proceso_quitado == proceso) continue;   // lo descarto de este nivel, no lo quiero en esta cola
            queue_push(cola_final, proceso_quitado); // Lo meto devuelta
        }

        queue_destroy(cola_ready[prio]);
        cola_ready[prio] = cola_final; // Reemplazo la cola por la que me quedo
    }

    pthread_mutex_unlock(&mutex_ready);

    //No utilizo agregar_ready() porque me hace un post al semaforo de ready
    queue_push(cola_ready[proceso->prioridad_actual], proceso);
    log_debug(logger,"PID %u agregado a READY[%u] - Tamaño READY[%u]: %d", proceso->PID,proceso->prioridad_actual,proceso->prioridad_actual,queue_size(cola_ready[proceso->prioridad_actual]));
    if(esCMN && hay_desalojo_entre_colas) {
            intentar_desalojo_por_prioridad(proceso);
        }

}

t_pcb* sacar_de_ready(uint16_t prioridad)
{
    t_pcb* proceso = NULL;

    if (prioridad >= cantidad_colas_ready) {
        log_error(logger,"No se puede sacar de READY[%u] porque está fuera de rango. Cantidad de colas: %d",prioridad,cantidad_colas_ready);

        return NULL;
    }

    pthread_mutex_lock(&mutex_ready);

    if(!queue_is_empty(cola_ready[prioridad])) {
        proceso = queue_pop(cola_ready[prioridad]);
    }

    if (proceso != NULL) {
        log_debug(logger, "PID %u sacado de READY[%u] - Tamaño READY[%u]: %d", proceso->PID, prioridad, prioridad, queue_size(cola_ready[prioridad]));
    }

    pthread_mutex_unlock(&mutex_ready);

    if (proceso == NULL) {
        log_debug(logger, "Se intentó sacar de READY[%u], pero estaba vacía", prioridad);
        return NULL;
    }

    return proceso;
}

void pasar_ready_a_exec(t_pcb* proceso, int socket_cpu)
{

    if(proceso == NULL) return;

    //asignamos la CPU al proceso
    proceso->socket_cpu = socket_cpu;

    //cambiamos el estado del proceso a exec
    cambiar_estado(proceso, ESTADO_EXEC);

    proceso->desalojo_en_curso = false;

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
    bool debia_ack = tomar_ack_compactacion_pendiente(proceso);
    pthread_mutex_unlock(&mutex_exec);
    if(debia_ack) sem_post(&sem_ack_compactacion); // Esto sirve si el proceso se bloquea por otra syscall en el instante de compactar

    //cambiamos el estado del proceso a block
    cambiar_estado(proceso, ESTADO_BLOCK);

    //semaforo para controlar el acceso a la lista de block
    pthread_mutex_lock(&mutex_block);
    //agregamos el proceso a la lista de block
    list_add(lista_block, proceso);
    pthread_mutex_unlock(&mutex_block);

    //avisamos al planificador de mediano plazo que hay un nuevo proceso en BLOCK para vigilar
    iniciar_hilo_suspension_bloqueo(proceso);
}

void pasar_block_a_ready(t_pcb* proceso)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede pasar BLOCK -> READY: proceso NULL");
        return;
    }

    // Compare-and-set: si dos hilos ven al mismo proceso en BLOCK al mismo
    // tiempo (ej. termina su IO real justo cuando el timeout de mediano
    // plazo lo estaba por suspender), solo el que efectivamente lo saca de
    // la lista tiene permiso de seguir. El otro se encuentra la lista sin
    // el proceso y se retira sin tocar el PCB.
    pthread_mutex_lock(&mutex_block);
    bool removido = list_remove_element(lista_block, proceso);
    pthread_mutex_unlock(&mutex_block);

    if (!removido) {
        log_debug(logger, "PID %u: ya fue sacado de BLOCK por otro hilo, se ignora", proceso->PID);
        return;
    }

    cambiar_estado(proceso, ESTADO_READY);

    log_debug(logger, "PID %u removido de lista BLOCK - Tamaño lista BLOCK: %d", proceso->PID, list_size(lista_block));

    agregar_ready(proceso);
}

void pasar_block_a_susp_block(t_pcb* proceso)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede pasar BLOCK -> SUSP. BLOCK: proceso NULL");
        return;
    }

    // Mismo compare-and-set: si el proceso ya no está en BLOCK (por ejemplo
    // porque su IO real ya terminó y otro hilo ya lo movio a READY), no lo
    // suspendemos por atras.
    pthread_mutex_lock(&mutex_block);
    bool removido = list_remove_element(lista_block, proceso);
    pthread_mutex_unlock(&mutex_block);

    if (!removido) {
        log_debug(logger, "PID %u: ya no estaba en BLOCK, no se suspende", proceso->PID);
        return;
    }

    // guardamos el instante de suspension para desempatar en mediano plazo
    proceso->instante_suspendido_ms = obtener_tiempo_actual_ms();

    cambiar_estado(proceso, ESTADO_SUSP_BLOCK);

    // lo agregamos a la lista de suspendidos bloqueados
    pthread_mutex_lock(&mutex_suspension);
    list_add(lista_susp_block, proceso);
    pthread_mutex_unlock(&mutex_suspension);
}

void pasar_susp_block_a_susp_ready(t_pcb* proceso)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede pasar SUSP. BLOCK -> SUSP. READY: proceso NULL");
        return;
    }

    pthread_mutex_lock(&mutex_suspension);
    // sacamos el proceso de la lista de suspendidos bloqueados
    bool removido = list_remove_element(lista_susp_block, proceso);
    if (removido) {
        // lo agregamos a la lista de suspendidos listos, a la espera de memoria
        list_add(lista_susp_ready, proceso);
    }
    pthread_mutex_unlock(&mutex_suspension);

    if (!removido) {
        log_debug(logger, "PID %u: ya no estaba en SUSP. BLOCK, se ignora", proceso->PID);
        return;
    }

    cambiar_estado(proceso, ESTADO_SUSP_READY);
}

void pasar_susp_ready_a_ready(t_pcb* proceso)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede pasar SUSP. READY -> READY: proceso NULL");
        return;
    }

    // Compare-and-set: esta es la transicion que se rompia cuando dos
    // invocaciones concurrentes de intentar_desuspender_suspendidos()
    // (una desde el hilo dedicado de mediano plazo, otra inline desde
    // finalizar_bloqueo_proceso) procesaban el mismo PID como candidato.
    // Antes, ambas ejecutaban cambiar_estado()+agregar_ready() sin
    // preguntar, y la segunda pisaba el estado real del proceso (que ya
    // podia estar en EXEC) y lo dejaba duplicado en cola_ready -> puntero
    // colgante cuando el proceso terminaba de verdad.
    pthread_mutex_lock(&mutex_suspension);
    bool removido = list_remove_element(lista_susp_ready, proceso);
    pthread_mutex_unlock(&mutex_suspension);

    if (!removido) {
        log_debug(logger, "PID %u: ya fue des-suspendido por otro hilo, se ignora", proceso->PID);
        return;
    }

    cambiar_estado(proceso, ESTADO_READY);

    // lo agregamos a la cola de ready, ya con memoria confirmada por KM
    agregar_ready(proceso);
}

void enviar_proceso_a_cpu(t_pcb* proceso, int socket_cpu)
{
    //validamos que el proceso no sea NULL
    if (proceso == NULL) {
        log_error(logger, "No se puede enviar a CPU un proceso NULL");
        return;
    }

    proceso->cpu_quieta = false;   // lo mando a la CPU, empieza a ejecutar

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
    bool removido = list_remove_element(lista_exec, proceso);
    pthread_mutex_unlock(&mutex_exec);

    if (!removido) {
        log_debug(logger, "PID %u: ACK de desalojo tardío, proceso ya reencolado", proceso->PID);
        return;
    }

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

bool desalojar_para_replanificar(t_pcb* proceso){
    
    pthread_mutex_lock(&mutex_exec);

    bool realizar_desalojo = false;

    if (proceso != NULL && !proceso->desalojo_en_curso) {
        proceso->desalojo_en_curso = true;
        realizar_desalojo = true;
    }
    
    if (proceso != NULL) {
        proceso->requiere_replanificar = true; // gane o pierda la carrera, esto se respeta
    }
    pthread_mutex_unlock(&mutex_exec);

    if (realizar_desalojo) {
        // Creamos el paquete para enviar el desalojo
        t_paquete* paquete = crear_paquete(DESALOJO_CPU);
        // Agregamos el PID del proceso al paquete
        agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));
        // Enviamos el paquete a la CPU
        enviar_paquete(paquete, proceso->socket_cpu);
        // Liberamos la memoria del paquete
        eliminar_paquete(paquete);
    }

    return realizar_desalojo;
}

void agregar_ready_al_frente(t_pcb* proceso){
    pthread_mutex_lock(&mutex_ready);
    uint32_t prio = esCMN ? proceso->prioridad_actual : 0;
    list_add_in_index(cola_ready[prio]->elements, 0, proceso);   // al FRENTE
    log_debug(logger,"PID %u agregado al FRENTE de READY[%u]", proceso->PID, prio);
    pthread_mutex_unlock(&mutex_ready);
    sem_post(&sem_ready);
}

void pasar_exec_al_frente_de_ready(t_pcb* proceso){
    if(proceso == NULL) return;
    pthread_mutex_lock(&mutex_exec);
    bool removido = list_remove_element(lista_exec, proceso);
    pthread_mutex_unlock(&mutex_exec);
    if(!removido){ log_debug(logger,"PID %u: ACK tardío, ya reencolado", proceso->PID); return; }
    proceso->socket_cpu = -1;
    cambiar_estado(proceso, ESTADO_READY);
    agregar_ready_al_frente(proceso);
}








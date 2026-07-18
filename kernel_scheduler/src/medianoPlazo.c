#include "medianoPlazo.h"
#include "atencion_km.h"

#include <sys/time.h>

void* planificador_mediano_plazo(void* arg);
void* vigilar_suspension_bloqueo(void* arg);
bool comparar_suspendidos(void* a, void* b);
bool solicitar_suspension_kernel_memory(t_pcb* proceso);
bool solicitar_desuspension_kernel_memory(t_pcb* proceso);

// vigilar un bloqueo: guardamos PID + instante del bloqueo
typedef struct {
    uint32_t pid;
    uint64_t instante_bloqueo_ms;
} t_bloqueo_a_vigilar;

//Cola de bloqueados a vigilar acaba de entrar en BLOCK y hay que vigilarlos
t_queue* cola_bloqueados_a_vigilar;
pthread_mutex_t mutex_cola_bloqueados_a_vigilar;
sem_t sem_hay_bloqueado_a_vigilar;

// Pone en marcha el hilo unico de mediano plazo 
void iniciar_hilo_mediano_plazo(void) {
    cola_bloqueados_a_vigilar = queue_create();
    pthread_mutex_init(&mutex_cola_bloqueados_a_vigilar, NULL);
    sem_init(&sem_hay_bloqueado_a_vigilar, 0, 0);

    pthread_t hilo_mediano_plazo;
    pthread_create(&hilo_mediano_plazo, NULL, planificador_mediano_plazo, NULL);
    pthread_detach(hilo_mediano_plazo);

    log_debug(logger, "Planificador de mediano plazo iniciado");
}

void* planificador_mediano_plazo(void* arg) {
    while (1) {
        log_debug(logger, "Planificador mediano plazo esperando avisos de NUEVA_MEMORIA");

        //semaforo para indicar que hay un aviso para atender
        sem_wait(&sem_hay_bloqueado_a_vigilar);

        //vaciamos el aviso de la cola (siempre es NULL = NUEVA_MEMORIA)
        pthread_mutex_lock(&mutex_cola_bloqueados_a_vigilar);
        queue_pop(cola_bloqueados_a_vigilar);
        pthread_mutex_unlock(&mutex_cola_bloqueados_a_vigilar);

        //llego NUEVA_MEMORIA: revisamos si algun proceso suspendido puede volver a READY
        intentar_desuspender_suspendidos();
    }

    return NULL;
}

//proceso entra a  BLOCK: crea un hilo por cada bloqueo que espera el timeout de forma independiente 
void iniciar_hilo_suspension_bloqueo(t_pcb* proceso) {
    if (proceso == NULL) {
        log_error(logger, "No se puede vigilar la suspensión de un proceso NULL");
        return;
    }

    //tomamos el instante en que se bloqueo el proceso
    uint64_t instante_bloqueo = obtener_tiempo_actual_ms();

    // si el proceso ya estaba suspendido, no lo volvemos a suspender, pero actualizamos el instante de bloqueo para que el hilo de mediano plazo no lo suspenda antes de tiempo
    if (instante_bloqueo <= proceso->instante_suspendido_ms) {
        instante_bloqueo = proceso->instante_suspendido_ms + 1;
    }

    // guardamos el instante de bloqueo en el PCB para que el hilo de mediano plazo pueda usarlo para decidir si suspender o no
    proceso->instante_suspendido_ms = instante_bloqueo;

    // Reservamos memoria para la estructura de aviso de suspensión
    t_bloqueo_a_vigilar* bloqueo = malloc(sizeof(t_bloqueo_a_vigilar));
    
    if (bloqueo == NULL) {
        log_error(logger, "No se pudo reservar el aviso de suspension para el PID %u", proceso->PID);
        return;
    }

    // guardamos el PID y el instante de bloqueo en la estructura de aviso
    bloqueo->pid = proceso->PID;
    bloqueo->instante_bloqueo_ms = proceso->instante_suspendido_ms;

    //Creamos un hilo para vigilar el bloqueo del proceso, que esperará el timeout y luego avisará al planificador de mediano plazo si el proceso sigue bloqueado
    pthread_t hilo_suspension;
    if (pthread_create(&hilo_suspension, NULL, vigilar_suspension_bloqueo, bloqueo) != 0) {
        log_error(logger, "No se pudo crear el hilo de suspension para el PID %u", bloqueo->pid);
        free(bloqueo);
        return;
    }
    pthread_detach(hilo_suspension);
}

void* vigilar_suspension_bloqueo(void* arg){
    t_bloqueo_a_vigilar* bloqueo = arg;

    int suspension_timeout = config_get_int_value(config, "SUSPENSION_TIMEOUT");

    usleep((useconds_t) suspension_timeout * 1000);

    // La verificación, la solicitud a KM y el cambio de estado se hacen con
    // mutex_block tomado. Así la IO no puede sacar al proceso de BLOCK
    // mientras KM está procesando la suspensión.
    pthread_mutex_lock(&mutex_block);
    t_pcb* proceso = NULL;
    for (int i = 0; i < list_size(lista_block); i++) {
        t_pcb* candidato = list_get(lista_block, i);
        if (candidato != NULL &&
            candidato->PID == bloqueo->pid &&
            candidato->estado == ESTADO_BLOCK &&
            candidato->instante_suspendido_ms == bloqueo->instante_bloqueo_ms &&
            candidato->bloqueo_seguro_para_suspension) {
            proceso = candidato;
            break;
        }
    }
    bool proceso_suspendido = false;
    if (proceso != NULL && solicitar_suspension_kernel_memory(proceso)) {
        log_debug(logger, "## (%u) - Bloqueo excedió el timeout y pasa a SUSP. BLOCK", proceso->PID);

        list_remove_element(lista_block, proceso);
        proceso->instante_suspendido_ms = obtener_tiempo_actual_ms();
        cambiar_estado(proceso, ESTADO_SUSP_BLOCK);

        pthread_mutex_lock(&mutex_suspension);
        list_add(lista_susp_block, proceso);
        pthread_mutex_unlock(&mutex_suspension);

        proceso_suspendido = true;
    }
    pthread_mutex_unlock(&mutex_block);

    free(bloqueo);

    if (proceso_suspendido) {
        avisar_nueva_memoria();
    }

    return NULL;
}

//le solicitamos a kernel memory que suspenda el proceso, si kernel memory acepta la suspensión, pasamos el proceso a SUSP. BLOCK
bool solicitar_suspension_kernel_memory(t_pcb* proceso)
{
    if (proceso == NULL) {
        return false;
    }

    //creamos paquete para solicitar la suspensión del proceso a kernel memory
    t_paquete* paquete = crear_paquete(SUSPENDER_PROCESO);
    agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));

    //enviamos el paquete a kernel memory y esperamos la respuesta
    t_paquete* respuesta = enviar_y_esperar_km(paquete);

    if (respuesta == NULL) {
        log_error(logger, "No se recibió respuesta al suspender PID %u", proceso->PID);
        return false;
    }

    bool exito = respuesta->codigo_operacion == MEMORIA_OK;
    if (!exito) {
        log_debug(logger, "KM rechazó la suspensión de PID %u", proceso->PID);
    }

    eliminar_paquete(respuesta);
    return exito;
}

// Ante presión de memoria, suspende únicamente bloqueos que no pueden estar
// leyendo o escribiendo segmentos. La lista queda protegida durante cada
// solicitud para que la finalización del bloqueo no compita con el cambio de
// estado.
bool suspender_bloqueados_para_liberar_memoria(void)
{
    bool suspendio_algun_proceso = false;

    pthread_mutex_lock(&mutex_block);

    for (int i = list_size(lista_block) - 1; i >= 0; i--) {
        t_pcb* proceso = list_get(lista_block, i);

        if (proceso == NULL ||
            proceso->estado != ESTADO_BLOCK ||
            !proceso->bloqueo_seguro_para_suspension) {
            continue;
        }

        if (!solicitar_suspension_kernel_memory(proceso)) {
            continue;
        }

        list_remove(lista_block, i);
        proceso->instante_suspendido_ms = obtener_tiempo_actual_ms();
        cambiar_estado(proceso, ESTADO_SUSP_BLOCK);

        pthread_mutex_lock(&mutex_suspension);
        list_add(lista_susp_block, proceso);
        pthread_mutex_unlock(&mutex_suspension);

        suspendio_algun_proceso = true;
    }

    pthread_mutex_unlock(&mutex_block);

    if (suspendio_algun_proceso) {
        avisar_nueva_memoria();
    }

    return suspendio_algun_proceso;
}

void avisar_nueva_memoria(void) {
    pthread_mutex_lock(&mutex_cola_bloqueados_a_vigilar);
    queue_push(cola_bloqueados_a_vigilar, NULL); // NULL = aviso de "revisar suspendidos", no es un proceso
    pthread_mutex_unlock(&mutex_cola_bloqueados_a_vigilar);

    sem_post(&sem_hay_bloqueado_a_vigilar);
}

//Cuando ternina el bloqueo, se llama a esta función para ver si el proceso estaba suspendido y pasarlo a ready
estado_proceso finalizar_bloqueo_proceso(t_pcb* proceso)
{
    if (proceso == NULL) {
        return NO_STATE;
    }

    // El temporizador usa el mismo mutex. Al obtenerlo sabemos si la IO ganó
    // la carrera y el proceso sigue en BLOCK, o si el timeout ya completó el
    // pasaje atómico a SUSP. BLOCK.
    pthread_mutex_lock(&mutex_block);
    if (proceso->estado == ESTADO_BLOCK) {
        list_remove_element(lista_block, proceso);
        cambiar_estado(proceso, ESTADO_READY);
        int cantidad_bloqueados = list_size(lista_block);
        pthread_mutex_unlock(&mutex_block);

        log_debug(logger, "PID %u removido de lista BLOCK - Tamaño lista BLOCK: %d", proceso->PID, cantidad_bloqueados);
        agregar_ready(proceso);
        return ESTADO_READY;
    }
    pthread_mutex_unlock(&mutex_block);

    //caso 1: la io termino pero el proceso no esta en memoria, no se puede ir directo a ready
    if (proceso->estado == ESTADO_SUSP_BLOCK) {
        //pasamos el proceso de SUSP. BLOCK a SUSP. READY, para que cuando haya memoria disponible pueda pasar a ready
        pasar_susp_block_a_susp_ready(proceso);
        //El hilo único de mediano plazo hará la desuspensión. Así evitamos que
        //dos hilos intenten restaurar y encolar el mismo PCB al mismo tiempo.
        avisar_nueva_memoria();
        return ESTADO_SUSP_READY;
    }

    log_debug(logger, "## (%u) - Finalizó bloqueo pero el proceso no estaba en BLOCK ni SUSP. BLOCK", proceso->PID);

    return NO_STATE;
}

//pasar procesos de susp ready a ready, si hay memoria disponible
void intentar_desuspender_suspendidos(void)
{
    //mutex para proteger la lista de suspendidos
    pthread_mutex_lock(&mutex_suspension);

    //creamos una lista de candidatos a desuspender, para no modificar la lista original mientras iteramos
    t_list* candidatos = list_create();
    //agregamos los procesos de susp ready a la lista de candidatos
    for (int i = 0; i < list_size(lista_susp_ready); i++) {

        list_add(candidatos, list_get(lista_susp_ready, i));
    }

    pthread_mutex_unlock(&mutex_suspension);

    //los ordenamos por prioridad y tiempo de suspensión, para desuspender primero los de mayor prioridad y luego los que llevan más tiempo suspendidos
    list_sort(candidatos, comparar_suspendidos);

    //recorremos la lista de candidatos y solicitamos a kernel memory que des-suspenda los procesos, si hay memoria disponible
    for (int i = 0; i < list_size(candidatos); i++) {
        //obtenemos el proceso candidato
        t_pcb* proceso = list_get(candidatos, i);

        //si el proceso es nulo lo salteamos
        if (proceso == NULL){
            continue;
        }

        //validamos que el proceso este en susp ready
        if (proceso->estado != ESTADO_SUSP_READY){
            continue;
        }

        //le pedimos a kernel memory que des-suspenda el proceso, si hay memoria disponible
        if (solicitar_desuspension_kernel_memory(proceso)) {
            //se des-suspendió el proceso
            log_debug(logger, "## (%u) - Proceso des-suspendido", proceso->PID);
            //pasamos el proceso a ready
            pasar_susp_ready_a_ready(proceso);
        }
    }

    //destruimos la lista de candidatos para liberar memoria no destruimos los pcb
    list_destroy(candidatos);
}



//le pide a kernel memory des-suspender el proceso, si kernel memory acepta la des-suspensión, pasamos el proceso a READY
bool solicitar_desuspension_kernel_memory(t_pcb* proceso)
{
    if (proceso == NULL) {
        return false;
    }

    t_paquete* paquete = crear_paquete(DES_SUSPENDER_PROCESO);
    agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));

    t_paquete* respuesta = enviar_y_esperar_km(paquete);

    if (respuesta == NULL) {
        log_error(logger, "No se recibió respuesta al des-suspender PID %u", proceso->PID);
        return false;
    }

    bool exito = respuesta->codigo_operacion == MEMORIA_OK;
    if (!exito) {
        log_debug(logger, "KM rechazó la des-suspensión de PID %u", proceso->PID);
    }

    eliminar_paquete(respuesta);
    return exito;
}



bool comparar_suspendidos(void* a, void* b)
{
    t_pcb* proceso_a = (t_pcb*) a;
    t_pcb* proceso_b = (t_pcb*) b;

    //comparamos primero por prioridad, luego por tiempo de suspensión y finalmente por PID para tener un orden consistente
    if (proceso_a->prioridad_actual != proceso_b->prioridad_actual) {
        return proceso_a->prioridad_actual < proceso_b->prioridad_actual;
    }

    //comparamos por tiempo de suspensión, si el proceso no tiene tiempo de suspensión, lo consideramos como 0
    if (proceso_a->instante_suspendido_ms != proceso_b->instante_suspendido_ms) {
        return proceso_a->instante_suspendido_ms < proceso_b->instante_suspendido_ms;
    }

    //si la prioridad y el tiempo de suspensión son iguales, comparamos por PID para tener un orden consistente
    return proceso_a->PID < proceso_b->PID;
}

//convertir el tiempo actual a milisegundos, usado para timestamps de suspension
uint64_t obtener_tiempo_actual_ms(void)
{
    struct timeval tiempo_actual;
    gettimeofday(&tiempo_actual, NULL);
    return (uint64_t) tiempo_actual.tv_sec * 1000ULL + (uint64_t) (tiempo_actual.tv_usec / 1000ULL);
}




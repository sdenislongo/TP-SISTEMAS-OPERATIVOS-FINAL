#include "medianoPlazo.h"
#include "atencion_km.h"

#include <sys/time.h>

void* planificador_mediano_plazo(void* arg);
bool comparar_suspendidos(void* a, void* b);
bool solicitar_suspension_kernel_memory(t_pcb* proceso);
bool solicitar_desuspension_kernel_memory(t_pcb* proceso);

//cola de avisos para el hilo de mediano plazo: puede traer un proceso que
//acaba de entrar a BLOCK (hay que vigilarlo), o NULL como aviso de que
//llego NUEVA_MEMORIA y hay que revisar los suspendidos (mismo patron que cola_new/sem_new)
t_queue* cola_bloqueados_a_vigilar;
pthread_mutex_t mutex_cola_bloqueados_a_vigilar;
sem_t sem_hay_bloqueado_a_vigilar;

// Pone en marcha el hilo unico de mediano plazo (mismo patron que
// planificador_largo_plazo y planificador_corto_plazo).
void iniciar_hilo_mediano_plazo(void)
{
    cola_bloqueados_a_vigilar = queue_create();
    pthread_mutex_init(&mutex_cola_bloqueados_a_vigilar, NULL);
    sem_init(&sem_hay_bloqueado_a_vigilar, 0, 0);

    pthread_t hilo_mediano_plazo;
    pthread_create(&hilo_mediano_plazo, NULL, planificador_mediano_plazo, NULL);
    pthread_detach(hilo_mediano_plazo);

    log_debug(logger, "Planificador de mediano plazo iniciado");
}

//se llama cuando un proceso entra a BLOCK: en vez de crear un hilo por
//proceso, lo encolamos para que el hilo unico de mediano plazo lo vigile
void iniciar_hilo_suspension_bloqueo(t_pcb* proceso)
{
    if (proceso == NULL) {
        log_error(logger, "No se puede vigilar la suspensión de un proceso NULL");
        return;
    }

    // guardamos el instante real en que entro a BLOCK, para que el hilo de
    // mediano plazo duerma solo lo que falta y no el timeout completo de nuevo
    // (si no, dos procesos bloqueados casi juntos podrian tardar el doble).
    // Este valor se pisa despues en pasar_block_a_susp_block con el instante
    // de suspension real, que es lo que usa comparar_suspendidos para desempatar
    proceso->instante_suspendido_ms = obtener_tiempo_actual_ms();

    pthread_mutex_lock(&mutex_cola_bloqueados_a_vigilar);
    queue_push(cola_bloqueados_a_vigilar, proceso);
    pthread_mutex_unlock(&mutex_cola_bloqueados_a_vigilar);

    sem_post(&sem_hay_bloqueado_a_vigilar);
}

//se llama cuando KM avisa que hay mas memoria disponible (NUEVA_MEMORIA):
//en vez de revisar los suspendidos ahi mismo, se lo dejamos como aviso al
//hilo de mediano plazo. Si lo hiciera el hilo que lee el socket de KM, se
//quedaria esperando su propia respuesta y todo el TP se cuelga
void avisar_nueva_memoria(void)
{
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

    //caso 1: la io termino pero el proceso no esta en memoria, no se puede ir directo a ready
    if (proceso->estado == ESTADO_SUSP_BLOCK) {
        //pasamos el proceso de SUSP. BLOCK a SUSP. READY, para que cuando haya memoria disponible pueda pasar a ready
        pasar_susp_block_a_susp_ready(proceso);
        //traemos procesos suspendidos a memoria, si hay memoria disponible
        intentar_desuspender_suspendidos();
        return ESTADO_SUSP_READY;
    }

    //caso 2: el proceso estaba bloqueado pero nunca fue suspendido, entonces pasa a ready
    if (proceso->estado == ESTADO_BLOCK) { 
        pasar_block_a_ready(proceso);
        return ESTADO_READY;
    }

    log_debug(logger, "## (%u) - Finalizó bloqueo pero el proceso no estaba en BLOCK ni SUSP. BLOCK", proceso->PID);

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


//hilo unico de mediano plazo: mismo patron que planificador_largo_plazo,
//toma un proceso bloqueado a la vez, espera el timeout y lo suspende si sigue en block
void* planificador_mediano_plazo(void* arg)
{
    //leemos el archivo de configuracion una sola vez, no cambia durante la prueba
    int suspension_timeout = config_get_int_value(config, "SUSPENSION_TIMEOUT");

    while (1) {
        log_debug(logger, "Planificador mediano plazo esperando procesos en BLOCK");

        //semaforo para indicar que hay un proceso bloqueado para vigilar
        sem_wait(&sem_hay_bloqueado_a_vigilar);

        //mutex para controlar el acceso a la cola de bloqueados a vigilar
        pthread_mutex_lock(&mutex_cola_bloqueados_a_vigilar);
        //obtenemos el proceso de la cola
        t_pcb* proceso = queue_pop(cola_bloqueados_a_vigilar);
        pthread_mutex_unlock(&mutex_cola_bloqueados_a_vigilar);

        if (proceso == NULL) {
            //NULL es el aviso de que llego NUEVA_MEMORIA: revisamos si algun
            //proceso suspendido puede volver a READY, y volvemos a esperar
            intentar_desuspender_suspendidos();
            continue;
        }

        // esperamos solo lo que falta del timeout, no el timeout completo de
        // nuevo: si este proceso esperó en la cola porque el hilo estaba
        // ocupado con otro, ya paso tiempo desde que entro a BLOCK
        uint64_t tiempo_ya_esperado = obtener_tiempo_actual_ms() - proceso->instante_suspendido_ms;
        int64_t tiempo_restante = (int64_t) suspension_timeout - (int64_t) tiempo_ya_esperado;

        if (tiempo_restante > 0) {
            usleep((useconds_t) tiempo_restante * 1000);
        }

        pthread_mutex_lock(&mutex_block);
        //revisamos si el proceso sigue en block
        bool sigue_en_block = (proceso->estado == ESTADO_BLOCK);
        pthread_mutex_unlock(&mutex_block);

        //si el proceso ya no esta en block, no hacemos nada
        if (!sigue_en_block) {
            continue;
        }

        //si el proceso sigue en block, solicitamos a kernel memory que lo suspenda
        if (solicitar_suspension_kernel_memory(proceso)) {
            //si kernel memory acepto la suspensión, pasamos el proceso a SUSP. BLOCK
            log_debug(logger, "## (%u) - Bloqueo excedió el timeout y pasa a SUSP. BLOCK", proceso->PID);
            //pasamos el proceso a SUSP. BLOCK
            pasar_block_a_susp_block(proceso);
        }
    }

    return NULL;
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
        log_warning(logger, "KM rechazó la des-suspensión de PID %u", proceso->PID);
    }

    eliminar_paquete(respuesta);
    return exito;
}

//le solicitamos a kernel memory que suspenda el proceso, si kernel memory acepta la suspensión, pasamos el proceso a SUSP. BLOCK
bool solicitar_suspension_kernel_memory(t_pcb* proceso)
{
    if (proceso == NULL) {
        return false;
    }

    //creamos paquete para recibir la suspension
    t_paquete* paquete = crear_paquete(SUSPENDER_PROCESO);
    agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));

    t_paquete* respuesta = enviar_y_esperar_km(paquete);

    if (respuesta == NULL) {
        log_error(logger, "No se recibió respuesta al suspender PID %u", proceso->PID);
        return false;
    }

    bool exito = respuesta->codigo_operacion == MEMORIA_OK;
    if (!exito) {
        log_warning(logger, "KM rechazó la suspensión de PID %u", proceso->PID);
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




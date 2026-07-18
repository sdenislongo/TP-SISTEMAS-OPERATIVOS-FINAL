#include "atencion_cpu.h"
#include "schedulerMain.h"
#include "procesos.h"
#include "planificador.h"
#include "mutex.h"
#include "estructuras.h"
#include "cortoPlazo.h"
#include "atencion_km.h"
#include "medianoPlazo.h"

t_queue* cola_cpus_libres;
sem_t sem_cpus_libres; 
pthread_mutex_t mutex_cpus_libres;

/* La CPU de 'socket_cpu' mandó algo, cedió por lo que dejó de ejecutar). La marco quieta
y, si esta compactando, confirmo la compactacion aca, antes de procesar el
paquete (que podría trabarse hablando con Kernel Memory). */
static void marcar_cpu_quieta_y_confirmar(int socket_cpu){
    pthread_mutex_lock(&mutex_exec);
    for (int i = 0; i < list_size(lista_exec); i++) {
        t_pcb* p = list_get(lista_exec, i);
        if (p->socket_cpu == socket_cpu) {
            p->cpu_quieta = true;
            bool debia = tomar_ack_compactacion_pendiente(p);   // compare-and-clear
            if (debia) p->reencolar_al_frente = true;
            pthread_mutex_unlock(&mutex_exec);
            if (debia) sem_post(&sem_ack_compactacion);
            return;
        }
    }
    pthread_mutex_unlock(&mutex_exec);
}

int atender_CPU(int32_t id_cpu, int socket_cpu){
    agregar_cpu_libre(socket_cpu);

    while(1){
        t_paquete* syscall = recibir_paquete(socket_cpu);

        if (syscall == NULL) {
            log_debug(logger, "CPU %d desconectada", id_cpu);

            t_pcb* proceso = buscar_pcb_por_socket_cpu(socket_cpu);
            if (proceso != NULL) {
                int pid = proceso->PID;
                finalizar_proceso(proceso, "DESCONEXION_CPU");
                log_debug(logger, "## (%d) finalizado forzosamente por desconexión de CPU %d", pid, id_cpu);
            }
            break;
        }

        // Cuando la cpu te manda cualquier cosa, esta detiene su ejecucion por esos instantes
        // Ademas aca confirmo la compactacion, entonces si la cpu justo me mando alguna syscall de mem_free o o lo que sea
        // se traba la ejecucion y no permite que lo haga para que pueda compactar
        marcar_cpu_quieta_y_confirmar(socket_cpu); 

        op_code tipo_syscall = syscall->codigo_operacion;

        void* stream = syscall->buffer->stream;

        t_pcb* proceso_actual = buscar_pcb_por_socket_cpu(socket_cpu);
    
        // Puede pasar legitimamente: un ACK de desalojo que llega tarde, cuando el proceso
        // ya salio de EXEC por una syscall (SLEEP, EXIT). Se ignora, no se corta la conexion.
        if(proceso_actual == NULL){
            log_debug(logger, "No hay proceso ejecutando en CPU %d, se descarta el paquete", id_cpu);
            eliminar_paquete(syscall);
            continue;
        }

        switch (tipo_syscall){ //En los casos donde se bloquee o finalice el proceso, deberan haber funciones del planificador que lo hagan
            case EXIT:{
                char* motivo;
                deserializar_cadena(&stream, &motivo);

                atender_exit(proceso_actual, motivo);

                free(motivo);
                break;
            }
            //REVISAAARR HAY QUE PASAAR EL PROCESO A READY?
            case INIT_PROC:{
                log_info(logger, "## (%d) - Solicitó syscall: INIT_PROC", proceso_actual->PID);

                liberar_cpu_por_syscall(proceso_actual, false);

                char* path_instrucciones;
                deserializar_cadena(&stream, &path_instrucciones);

                uint32_t prioridad;
                deserializar_numero(&stream, &prioridad);

                atender_iniciar_proceso(proceso_actual, path_instrucciones, prioridad);

                free(path_instrucciones);
                break;
            }
            case SLEEP:{
                log_info(logger, "## (%d) - Solicitó syscall: SLEEP", proceso_actual->PID);
                // SE DEBE BLOQUEAR PROCESO
                //se bloquea el proceso que hizo la syscall de sleep

                liberar_cpu_por_syscall(proceso_actual, true);

                proceso_actual->bloqueo_seguro_para_suspension = true;
                pasar_exec_a_block(proceso_actual);
                agregar_cpu_libre(socket_cpu);

                uint32_t milisegundos;
                deserializar_numero(&stream, &milisegundos);

                atender_sleep(proceso_actual, milisegundos);
                break;
            }
            case STDOUT:{
                log_info(logger, "## (%d) - Solicitó syscall: STDOUT", proceso_actual->PID);
                // SE DEBE BLOQUEAR PROCESO
                //se bloquea el proceso que hizo la syscall de sleep

                liberar_cpu_por_syscall(proceso_actual, true);

                proceso_actual->bloqueo_seguro_para_suspension = false;
                pasar_exec_a_block(proceso_actual);
                agregar_cpu_libre(socket_cpu);
                
                uint32_t direccion_logica;
                deserializar_numero(&stream, &direccion_logica);
                uint32_t tamanio_a_leer;
                deserializar_numero(&stream, &tamanio_a_leer);
                // Sin free de la direccion_logica, atender_io se encarga

                atender_stdout(proceso_actual, tamanio_a_leer, direccion_logica);                
                break;
            }
            case STDIN:{
                // SE DEBE BLOQUEAR PROCESO
                //se bloquea el proceso que hizo la syscall de sleep
                log_info(logger, "## (%d) - Solicitó syscall: STDIN", proceso_actual->PID);

                liberar_cpu_por_syscall(proceso_actual, true);

                //se bloquea el proceso que hizo la syscall de sleep
                proceso_actual->bloqueo_seguro_para_suspension = false;
                pasar_exec_a_block(proceso_actual);
                agregar_cpu_libre(socket_cpu);
                
                uint32_t direccion_logica;
                deserializar_numero(&stream, &direccion_logica);
                uint32_t tamanio_a_leer;
                deserializar_numero(&stream, &tamanio_a_leer);
                // Sin free de la direccion_logica, atender_io se encarga

                atender_stdin(proceso_actual, tamanio_a_leer, direccion_logica);
                
                break;
            }
            case MEM_ALLOC:{
                
                liberar_cpu_por_syscall(proceso_actual, false);
                
                log_info(logger, "## (%d) - Solicitó syscall: MEM_ALLOC", proceso_actual->PID);
                uint32_t id_segmento;
                deserializar_numero(&stream, &id_segmento);
                uint32_t tamanio;
                deserializar_numero(&stream, &tamanio);

                pthread_mutex_lock(&mutex_mem_alloc);
                atender_mem_alloc(proceso_actual, id_segmento, tamanio);
                pthread_mutex_unlock(&mutex_mem_alloc);

                break;
            }
            case MEM_FREE:{

                liberar_cpu_por_syscall(proceso_actual, false);

                log_info(logger, "## (%d) - Solicitó syscall: MEM_FREE", proceso_actual->PID);
                uint32_t id_segmento;
                deserializar_numero(&stream, &id_segmento);

                atender_mem_free(proceso_actual, id_segmento);
                break;
            }
            //REVISAAAARR NO SE ESTA PASANDO A READY EL PROCESO
            case MUTEX_CREATE:{

                liberar_cpu_por_syscall(proceso_actual, false);

                log_info(logger, "## (%d) - Solicitó syscall: MUTEX_CREATE", proceso_actual->PID);
                char* nombre_mutex;
                deserializar_cadena(&stream, &nombre_mutex);

                atender_creacion_mutex(proceso_actual, nombre_mutex); 
                free(nombre_mutex);
                break;
            }
            case MUTEX_LOCK:{
                log_info(logger, "## (%d) - Solicitó syscall: MUTEX_LOCK", proceso_actual->PID);
                char* nombre_mutex;
                deserializar_cadena(&stream, &nombre_mutex);
                atender_lock_mutex(nombre_mutex, proceso_actual, socket_cpu); 
                //Se maneja en su interior si se bloquea el proceso o no
                free(nombre_mutex);
                break;
            }
            case MUTEX_UNLOCK:{

                liberar_cpu_por_syscall(proceso_actual, false);

                log_info(logger, "## (%d) - Solicitó syscall: MUTEX_UNLOCK", proceso_actual->PID);
                char* nombre_mutex;
                deserializar_cadena(&stream, &nombre_mutex);

                atender_unlock_mutex(nombre_mutex, proceso_actual); 
                free(nombre_mutex);
                break;
            }
            case INTERRUPTION_ACK:{
                log_debug(logger, "## (%d) - Acepto solicitud de interrupcion", proceso_actual->PID);
                uint32_t pid;
                deserializar_numero(&stream, &pid);
                if(pid == proceso_actual->PID){
                    bool al_frente = proceso_actual->reencolar_al_frente;
                    bool va_directo = !proceso_actual->requiere_replanificar;

                    proceso_actual->reencolar_al_frente   = false;
                    proceso_actual->desalojo_por_compactacion = false;
                    proceso_actual->requiere_replanificar = true;
                    proceso_actual->desalojo_en_curso = false;

                    if(al_frente) {
                        pasar_exec_al_frente_de_ready(proceso_actual);
                        agregar_cpu_libre(socket_cpu);
                    }
                    else if (va_directo) {
                        enviar_proceso_a_cpu(proceso_actual, socket_cpu);
                    }
                    else {
                        pasar_exec_a_ready(proceso_actual);
                        agregar_cpu_libre(socket_cpu);
                    }

                }
                else{
                    log_debug(logger, "ACK de desalojo obsoleto para CPU %d: PID %d ya no está ahí (ahora está %d)", id_cpu, pid, proceso_actual->PID);
                }
                break;
            }
            default:{
                log_debug(logger, "SYSCALL no valida o CPU %d desconectada", id_cpu);
                break;
            }
        
        }
    eliminar_paquete(syscall);
    }
    return 1;
}

void liberar_cpu_por_syscall(t_pcb* proceso, bool es_bloqueante){
    pthread_mutex_lock(&mutex_exec);

    proceso->reencolar_al_frente = false;

    bool ya_en_desalojo = proceso->desalojo_en_curso;
    if (!ya_en_desalojo) {
        proceso->desalojo_en_curso = true;
        proceso->requiere_replanificar = es_bloqueante;   // Para que el proceso vuelva directo a CPU
    }

    pthread_mutex_unlock(&mutex_exec);

    if (ya_en_desalojo) return; // ya se esta desalojando por otro motivo (RR, desalojo entre colas)

    t_paquete* paquete = crear_paquete(DESALOJO_CPU);
    agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));
    enviar_paquete(paquete, proceso->socket_cpu);
    eliminar_paquete(paquete);

}

// Funciones de atencion de syscalls --------------------------------------------------------------------------------------------

void atender_exit(t_pcb* proceso, char* motivo){
    //Se finalizo el proceso
    int cpu = proceso->socket_cpu;
    
    finalizar_proceso(proceso, motivo);

    // el proceso liberó toda su memoria al finalizar: avisamos a mediano plazo
    // para revisar si algún proceso en SUSP.READY puede volver a READY (el
    // enunciado pide revisar "cuando se libere memoria"
    avisar_nueva_memoria();

    //Se marco la CPU como libre para que el planificador pueda usarla para otro proceso
    agregar_cpu_libre(cpu);
}

void atender_sleep(t_pcb* proceso_solicitante, uint32_t milisegundos)
{
    //se crea el pedido de IO para el sleep y se agrega a la cola de IO
    t_pedido_io* pedido_sleep = malloc(sizeof(t_pedido_io));
    
    pedido_sleep->tipo = IO_SLEEP;
    pedido_sleep->proceso = proceso_solicitante;
    pedido_sleep->milisegundos = milisegundos;

    pthread_mutex_lock(&mutex_cola_io_sleep);
    queue_push(cola_io_sleep, pedido_sleep);
    pthread_mutex_unlock(&mutex_cola_io_sleep);

    sem_post(&sem_hay_io_sleep_en_cola);
}

void atender_stdout(t_pcb* proceso_solicitante, uint32_t tamanio_a_leer, uint32_t direccion_logica){
    t_pedido_io* pedido_stdout = malloc(sizeof(t_pedido_io));
    pedido_stdout->tipo = IO_STDOUT;
    pedido_stdout->proceso = proceso_solicitante;
    pedido_stdout->tamanio = tamanio_a_leer;
    pedido_stdout->direccion_logica = direccion_logica;


    pthread_mutex_lock(&mutex_cola_io_stdout);
    queue_push(cola_io_stdout, pedido_stdout);
    pthread_mutex_unlock(&mutex_cola_io_stdout);

    sem_post(&sem_hay_io_stdout_en_cola);
}

void atender_stdin(t_pcb* proceso_solicitante, uint32_t tamanio_a_escribir, uint32_t direccion_logica){
    t_pedido_io* pedido_stdout = malloc(sizeof(t_pedido_io));
    pedido_stdout->tipo = IO_STDIN;
    pedido_stdout->proceso = proceso_solicitante;
    pedido_stdout->tamanio = tamanio_a_escribir;
    pedido_stdout->direccion_logica = direccion_logica;

    pthread_mutex_lock(&mutex_cola_io_stdin);
    queue_push(cola_io_stdin, pedido_stdout);
    pthread_mutex_unlock(&mutex_cola_io_stdin);

    sem_post(&sem_hay_io_stdin_en_cola);
}

static t_paquete* solicitar_mem_alloc(t_pcb* proceso_solicitante, uint32_t id_segmento, uint32_t tamanio){
    //Se crea y envia el paquete con el pid, el id del segmento a modificar y el tamanio que se aloja
    t_paquete* paquete_mem_alloc = crear_paquete(MEM_ALLOC);

    agregar_a_paquete(paquete_mem_alloc, &(proceso_solicitante->PID), sizeof(uint32_t));
    agregar_a_paquete(paquete_mem_alloc, &id_segmento, sizeof(uint32_t));
    agregar_a_paquete(paquete_mem_alloc, &tamanio, sizeof(uint32_t));


    return enviar_y_esperar_km(paquete_mem_alloc);
}

int atender_mem_alloc(t_pcb* proceso_solicitante, uint32_t id_segmento, uint32_t tamanio){
    t_paquete* respuesta = solicitar_mem_alloc(proceso_solicitante, id_segmento, tamanio);

    if (respuesta == NULL) {
        log_error(logger, "No se recibió respuesta al realizar MEM_ALLOC en proceso %d", proceso_solicitante->PID);
        return EXIT_FAILURE;
    }

    // Si falta memoria física pero hay procesos bloqueados en una operación que
    // no usa memoria, los enviamos a SWAP y reintentamos una sola vez. Esto evita
    // terminar al solicitante por OOM cuando la memoria puede recuperarse sin
    // interrumpir un STDIN/STDOUT en curso.
    if (respuesta->codigo_operacion == HANDSHAKE_FAIL &&
        suspender_bloqueados_para_liberar_memoria()) {
        eliminar_paquete(respuesta);
        respuesta = solicitar_mem_alloc(proceso_solicitante, id_segmento, tamanio);

        if (respuesta == NULL) {
            log_error(logger, "No se recibió respuesta al reintentar MEM_ALLOC en proceso %d", proceso_solicitante->PID);
            return EXIT_FAILURE;
        }
    }

    switch(respuesta->codigo_operacion){
        case MEMORIA_OK:{
            log_debug(logger,"## El proceso (%d) ha realizado un MEM_ALLOC", proceso_solicitante->PID);
            break;
        }
        case INICIAR_COMPACTACION:{
            // Tomamos el permiso de planificar: nadie mas puede planificar
            // hasta que lo devolvamos al terminar la compactacion.
            sem_wait(&sem_puede_planificar);

            log_info(logger, "## Inicio de compactación");

            desalojar_toda_cpu(proceso_solicitante);

            t_paquete* paquete_cpus_desalojadas = crear_paquete(CPUS_DESALOJADAS);
            t_paquete* respuesta_km_compactacion = enviar_cpus_desalojadas_y_esperar(paquete_cpus_desalojadas);

            if(respuesta_km_compactacion->codigo_operacion == MEMORIA_OK){
                // Devolvemos el permiso: corto plazo puede volver a planificar
                sem_post(&sem_puede_planificar);

                log_debug(logger,"## El proceso (%d) creo el segmento %d de tamanio %d", proceso_solicitante->PID, id_segmento, tamanio);

                // Termino la compactacion: avisamos a mediano plazo para que revise
                // si algun proceso suspendido puede volver a READY (lo pide el enunciado)
                avisar_nueva_memoria();
            }
            else{
                log_error(logger, "No se ha recibido una respuesta correcta del Kernel Memory al finalizar compactacion");
                sem_post(&sem_puede_planificar); // devolvemos igual el permiso para no dejar el sistema colgado
                eliminar_paquete(respuesta_km_compactacion);
                eliminar_paquete(respuesta);
                finalizar_scheduler("FALLO COMPACTACION");
                return EXIT_FAILURE;
            }
            eliminar_paquete(respuesta_km_compactacion);
            break;
        }
        case HANDSHAKE_FAIL:{
            int cpu = proceso_solicitante->socket_cpu;
            finalizar_proceso(proceso_solicitante, "OUT OF MEMORY");
            agregar_cpu_libre(cpu);
            break;
        }
        default:{
            log_error(logger, "El Kernel Memory ha devuelto una respuesta invalida al momento de hacer MEM_ALLOC en proceso %d", proceso_solicitante->PID);
            break;
        }
    }
    eliminar_paquete(respuesta);
    return 1;
}

int atender_mem_free(t_pcb* proceso_solicitante, uint32_t id_segmento){
    //Se crea y envia paquete con pid y id del segmento donde se liberara la memoria
    t_paquete* paquete_mem_free = crear_paquete(MEM_FREE);

    agregar_a_paquete(paquete_mem_free, &(proceso_solicitante->PID), sizeof(uint32_t));
    agregar_a_paquete(paquete_mem_free, &id_segmento, sizeof(uint32_t));

    t_paquete* respuesta = enviar_y_esperar_km(paquete_mem_free);

    switch(respuesta->codigo_operacion){
        case MEMORIA_OK:{
            log_debug(logger,"## El proceso (%d) ha realizado un MEM_FREE del segmento %d", proceso_solicitante->PID, id_segmento);

            // Se libero memoria: avisamos a mediano plazo para que revise si algun
            // proceso suspendido puede volver a READY (lo pide el enunciado)
            avisar_nueva_memoria();
            break;
        }
        default:{
            log_error(logger, "El Kernel Memory ha devuelto una respuesta invalida al momento de hacer mem_free en proceso %d", proceso_solicitante->PID);
            break; 
        }
    }
    eliminar_paquete(respuesta);
    return 1;
}

void atender_iniciar_proceso(t_pcb* proceso, char* path_instrucciones, uint32_t prioridad){
    if(crear_proceso(path_instrucciones, prioridad, socket_km_servidor)) return;
    else log_debug(logger, "No se ha podido crear el proceso con path de instrucciones %s", path_instrucciones);
    
}

void atender_creacion_mutex(t_pcb* proceso, char* nombre_mutex){    
    pthread_mutex_lock(&mutex_lista_pseudo_mutex);
    
    if(buscar_mutex(nombre_mutex) != NULL){
        pthread_mutex_unlock(&mutex_lista_pseudo_mutex);
        log_debug(logger, "Mutex %s ya existe", nombre_mutex);
        return;
    }
    
    pseudo_mutex_t* mutex_nuevo = malloc(sizeof(pseudo_mutex_t));
    mutex_nuevo->nombre = strdup(nombre_mutex);
    mutex_nuevo->valor = 1;
    mutex_nuevo->lista = list_create();
    mutex_nuevo->proceso_act = NULL;

    list_add(lista_pseudo_mutex, mutex_nuevo);

    pthread_mutex_unlock(&mutex_lista_pseudo_mutex);

    log_debug(logger, "Mutex %s creado", nombre_mutex);
}

void atender_lock_mutex(char* nombre_mutex, t_pcb* proceso, int cpu){

    pthread_mutex_lock(&mutex_lista_pseudo_mutex);

    pseudo_mutex_t* mutex = buscar_mutex(nombre_mutex);
    if(mutex == NULL){
        pthread_mutex_unlock(&mutex_lista_pseudo_mutex);
        log_debug(logger, "Mutex %s no existe", nombre_mutex);
        return;
    }

    bool se_bloquea = wait_pseudo_mutex(mutex, proceso);

    pthread_mutex_unlock(&mutex_lista_pseudo_mutex);

    if(se_bloquea){
        log_debug(logger, "El proceso (%u) se bloquea en el mutex %s", proceso->PID, mutex->nombre);

        proceso->bloqueo_seguro_para_suspension = true;
        pasar_exec_a_block(proceso);

        pthread_mutex_lock(&mutex_exec);
        bool ya_en_desalojo = proceso->desalojo_en_curso;
        if (!ya_en_desalojo) proceso->desalojo_en_curso = true;
        pthread_mutex_unlock(&mutex_exec);

        if (!ya_en_desalojo) {
            t_paquete* paquete = crear_paquete(DESALOJO_CPU);
            agregar_a_paquete(paquete, &proceso->PID, sizeof(uint32_t));
            enviar_paquete(paquete, cpu);
            eliminar_paquete(paquete);
        }

        pthread_mutex_lock(&mutex_lista_pseudo_mutex);
        setear_herencia_de_prioridades(mutex, mutex->proceso_act);
        pthread_mutex_unlock(&mutex_lista_pseudo_mutex);

        agregar_cpu_libre(cpu);
    }
    else {
        log_info(logger, "## (%u) Toma el Mutex %s", proceso->PID, nombre_mutex);
        liberar_cpu_por_syscall(proceso, false);
    }

    return;
}

void atender_unlock_mutex(char* nombre_mutex, t_pcb* proceso){
    
    pthread_mutex_lock(&mutex_lista_pseudo_mutex);

    pseudo_mutex_t* mutex = buscar_mutex(nombre_mutex);
    if(mutex == NULL){
        pthread_mutex_unlock(&mutex_lista_pseudo_mutex);
        log_debug(logger, "Mutex %s no existe", nombre_mutex);
        return;
    }

    if(mutex->proceso_act != proceso){ // VERIFICO SI NO HUBO NINGUN ERROR Y UN PROCESO ENTRO A LA ZONA CRITICA SIN MI PERMISO UWU
    pthread_mutex_unlock(&mutex_lista_pseudo_mutex);
    log_debug(logger, "Proceso %d no es dueño del mutex %s", proceso->PID, nombre_mutex);
    return;
    }

    t_pcb* proceso_desbloqueado = signal_pseudo_mutex(mutex);
    log_info(logger, "## (%u) Libera el Mutex %s", proceso->PID, nombre_mutex);

    pthread_mutex_unlock(&mutex_lista_pseudo_mutex);

    if(proceso_desbloqueado != NULL){ 
        pthread_mutex_lock(&mutex_lista_pseudo_mutex);
        setear_herencia_de_prioridades(mutex, proceso_desbloqueado);
        pthread_mutex_unlock(&mutex_lista_pseudo_mutex);
        finalizar_bloqueo_proceso(proceso_desbloqueado); 
        log_info(logger, "## (%u) Toma el Mutex %s", proceso_desbloqueado->PID, nombre_mutex);
        quitear_herencia_de_prioridades(proceso);
    }
    return;
}




// Funciones auxiliares --------------------------------------------------------------------------------------------------------------------------------------

void setear_herencia_de_prioridades(pseudo_mutex_t* mutex, t_pcb* proceso){
    if(proceso == NULL || list_is_empty(mutex->lista)) return; // Si no hay procesos esperando, no hacer nada

    t_pcb* proceso_con_prioridad_maxima = list_get_maximum(mutex->lista, obtener_prioridad_mayor);
    uint16_t mayor_prioridad = proceso_con_prioridad_maxima->prioridad_original;
    if(proceso->prioridad_actual > mayor_prioridad) {

        log_info(logger, "## %u Cambio de prioridad: %u - %u", proceso->PID, proceso->prioridad_actual, mayor_prioridad);
        proceso->prioridad_actual = mayor_prioridad;
    }

    if((proceso->estado == ESTADO_READY || proceso->estado == ESTADO_SUSP_READY) && proceso->prioridad_original != proceso->prioridad_actual){
            cambiar_de_cola_ready(proceso);
        }
}

void quitear_herencia_de_prioridades(t_pcb* proceso){
    uint32_t prioridad_anterior = proceso->prioridad_actual;
    
    if(proceso->prioridad_actual != proceso->prioridad_original) proceso->prioridad_actual = proceso->prioridad_original;

    pthread_mutex_lock(&mutex_lista_pseudo_mutex); //Activar mutex
    t_list* lista_pseudo_mutex_con_mi_proceso = lista_filtrada_con_mutex_con_mi_proceso(lista_pseudo_mutex,proceso);
    pthread_mutex_unlock(&mutex_lista_pseudo_mutex); //Desactivar mutex

    int i = 0;
    uint16_t mejor_prioridad_pendiente = proceso->prioridad_original; // piso: no baja de lo que ya tiene

    while(i<list_size(lista_pseudo_mutex_con_mi_proceso)){
        pseudo_mutex_t* mutex_actual = (pseudo_mutex_t*) list_get(lista_pseudo_mutex_con_mi_proceso, i);
        if(!list_is_empty(mutex_actual->lista)){
            t_pcb* proceso_con_prioridad_buscada = list_get_maximum(mutex_actual->lista, obtener_prioridad_mayor);
            if(proceso_con_prioridad_buscada->prioridad_original < mejor_prioridad_pendiente){
                mejor_prioridad_pendiente  = proceso_con_prioridad_buscada->prioridad_original;
            } 
        }
        
        i++;
    }

    if(proceso->prioridad_actual > mejor_prioridad_pendiente) proceso->prioridad_actual = mejor_prioridad_pendiente;
    list_destroy(lista_pseudo_mutex_con_mi_proceso);

    if(proceso->prioridad_actual != prioridad_anterior){
        log_info(logger, "## %u Cambio de prioridad: %u - %u", proceso->PID, prioridad_anterior, proceso->prioridad_actual);
    }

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

bool tomar_ack_compactacion_pendiente(t_pcb* proceso){
    if(proceso != NULL && proceso->desalojo_por_compactacion){
        proceso->desalojo_por_compactacion = false;
        return true;
    }
    return false;
}


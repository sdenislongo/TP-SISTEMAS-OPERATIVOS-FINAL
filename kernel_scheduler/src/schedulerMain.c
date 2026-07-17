#include "schedulerMain.h"
#include "atencion_cpu.h"
#include "atencion_io.h"
#include "estructuras.h"
#include "planificador.h"
#include "atencion_km.h"

// --- DECLARACIÓN REAL DE LAS VARIABLES GLOBALES ---

// Variables generales y logs
t_log* logger;
t_config* config;
char* archivo_config;
char* path_proceso_inicial;
int socket_km_servidor;
int socket_servidor;

// Listas y Colas
t_list* lista_pseudo_mutex;
t_queue* cola_new;
t_queue** cola_ready;
t_list* lista_exec;
t_list* lista_block;

t_queue* cola_io_stdin;
t_queue* cola_io_stdout;
t_queue* cola_io_sleep;

// Semáforos y Mutex de hilos
pthread_mutex_t mutex_new;
pthread_mutex_t mutex_ready;
pthread_mutex_t mutex_exec;
pthread_mutex_t mutex_block;

pthread_mutex_t mutex_cola_io_stdin;
pthread_mutex_t mutex_cola_io_stdout;
pthread_mutex_t mutex_cola_io_sleep;

pthread_mutex_t mutex_lista_pseudo_mutex;

pthread_mutex_t mutex_mem_alloc;

sem_t sem_new;
sem_t sem_ready;

sem_t sem_hay_io_stdin_en_cola;
sem_t sem_hay_io_stdout_en_cola;
sem_t sem_hay_io_sleep_en_cola; 
sem_t sem_finalizo_io_stdin;
sem_t sem_finalizo_io_stdout;
sem_t sem_finalizo_io_sleep;

sem_t sem_puede_planificar;
sem_t sem_ack_compactacion;



int main(int argc, char* argv[]) {
    // Validar argumentos de entrada
    validarArgumentos(argc, argv);

    archivo_config = argv[1];
    path_proceso_inicial = argv[2];

    // Inicializar Kernel Scheduler: config, logger y path proceso inicial
    inicializarScheduler();

    // Inicializar estructuras del planificador: colas, listas, mutex y semaforos
    inicializar_estructuras_planificador();

    // Conectarnos con Kernel Memory, hacer handshake y validar la conexión
    conexionKernelMemory();

    // Hilo unico que lee el socket de KM: despacha avisos espontaneos y
    // entrega respuestas de pedidos a quien las esta esperando
    iniciar_hilo_atencion_km();

    // Iniciar el servidor del Kernel Scheduler para aceptar conexiones de CPUs e IOs
    iniciarServidorScheduler();
    
    // Iniciar los hilos de planificación de largo y corto plazo
    iniciar_hilos_planificadores();

    crear_proceso(path_proceso_inicial, 0, socket_km_servidor);

    log_debug(logger, "Kernel Scheduler listo para aceptar CPUs e IO");

    aceptar_cliente();

    return 0;
}

//Validar los argumentos de entrada 
void validarArgumentos(int argc, char* argv[]) {
    if (argc < 3) {
        printf("Uso: ./bin/kernel_scheduler [Archivo Config] [Path Proceso Inicial]\n");
        exit(EXIT_FAILURE);
    }
}


//Inicializar Kernel Scheduler, creamos config, logger y mostramos el path del proceso inicial
void inicializarScheduler() {
    
    config = config_create(archivo_config);
        if (config == NULL) {
        printf("No se pudo cargar el archivo de configuración\n");
        exit(EXIT_FAILURE);
    }   

    char* nivel_log = config_get_string_value(config, "LOG_LEVEL");

    logger = log_create("kernel_scheduler.log", "KERNEL_SCHEDULER", true, log_level_from_string(nivel_log));
    
    log_debug(logger, "Kernel Scheduler inicializado");
    log_debug(logger, "Path del proceso inicial: %s", path_proceso_inicial);
}

//Conectamos con KM, leemos IP y PUERTO, conexion con cliente y hacemos el handshake  
void conexionKernelMemory() {
    char* puerto = config_get_string_value(config, "PUERTO_KERNEL_MEMORY");
    char* ip = config_get_string_value(config, "IP_KERNEL_MEMORY");
   
    socket_km_servidor = iniciar_cliente(ip, puerto);

    if (socket_km_servidor == -1) {
        log_error(logger, "No se pudo conectar a Kernel Memory");
        log_destroy(logger);
        config_destroy(config);
        exit(EXIT_FAILURE);
    }

    bool handshake_exito = handshake_cliente(socket_km_servidor, ID_KERNEL_SCHEDULER);

    if (handshake_exito) {
        log_info(logger, "## Conectado a Kernel Memory");
    } else {
        log_error(logger, "Handshake rechazado por Kernel Memory");

        close(socket_km_servidor);
        log_destroy(logger);
        config_destroy(config);

        exit(EXIT_FAILURE);
    }
}

//lee puerto escucha, inicia el servidor y guarda el socket del servidor en una variable global
void iniciarServidorScheduler() {    
char* puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");

    socket_servidor = iniciar_servidor(puerto_escucha);
    
    if (socket_servidor == -1) {
        log_error(logger, "No se pudo iniciar el servidor del Kernel Scheduler");

        close(socket_km_servidor);
        log_destroy(logger);
        config_destroy(config);

        exit(EXIT_FAILURE);
    }

    log_debug(logger, "Kernel Scheduler escuchando conexiones en puerto %s", puerto_escucha);

}

//Aceptamos al cliente CPU o IO, por cada cliente se crea un hilo para atenderlo
void aceptar_cliente() {

  while(1){
        int socket_cliente = esperar_cliente(socket_servidor);
        // Por cada cliente crear un hilo

        if (socket_cliente == -1) {
            log_debug(logger, "Error al aceptar un cliente");
            continue;
        }

        int* socket_puntero = malloc(sizeof(int));

        *socket_puntero = socket_cliente;

        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, (void*)socket_puntero);
        pthread_detach(hilo);
    }
}

//Atender al cliente CPU o IO según el handshake, se recibe el id del modulo y se llama a la función de atención correspondiente
void* atender_cliente(void* socket_recibido) {
    int socket_cliente = *(int*)socket_recibido;
    free(socket_recibido);
    
    int32_t tipo_modulo = handshake_servidor(socket_cliente);

    switch (tipo_modulo){
        case ID_IO:{
            t_paquete* paquete_tipo_io = recibir_paquete(socket_cliente);
            verificar_paquete(paquete_tipo_io,TIPO_IO);

            tipo_de_io tipo_io;
            memcpy(&tipo_io, paquete_tipo_io->buffer->stream, sizeof(tipo_de_io));

            eliminar_paquete(paquete_tipo_io);

            log_debug(logger, "## IO %d Conectado", tipo_io);

            atender_IO(tipo_io, socket_cliente);
            break;
        }
        case ID_CPU:{
            int32_t id_cpu;
            recv(socket_cliente, &id_cpu, sizeof(int32_t), MSG_WAITALL);
            log_info(logger, "## CPU %d Conectada", id_cpu);
            atender_CPU(id_cpu, socket_cliente);
            break;
        }
        case -1:{
            log_debug(logger, "Handshake inválido");
            break;
        }
    }
    close(socket_cliente);
    return NULL;
}

void finalizar_scheduler(char* motivo){
    log_error(logger, "## Fin de Kernel Scheduler - Motivo: %s (BSOD)", motivo);

    //SE UTILIZA TRYLOCK ASI NO SE BLOQUEA EL PROCESO AL AGARRAR EL MUTEX DE LAS LISTAS/COLAS

    // NEW
    bool lock_new = (pthread_mutex_trylock(&mutex_new) == 0);
    while(queue_size(cola_new) > 0){
        t_pcb* p = queue_pop(cola_new);
        if(p) {
            log_info(logger, "## (%d) finalizo su ejecucion con motivo de BSOD", p->PID);
            log_debug(logger, "## (Estaba en NEW)");
            }
    }
    if(lock_new) pthread_mutex_unlock(&mutex_new);

    // READY (una o varias colas, segun FIFO/RR o CMN)
    bool lock_ready = (pthread_mutex_trylock(&mutex_ready) == 0);
    for(int i = 0; i < cantidad_colas_ready; i++){
        while(queue_size(cola_ready[i]) > 0){
            t_pcb* p = queue_pop(cola_ready[i]);
            if(p) {
            log_info(logger, "## (%d) finalizo su ejecucion con motivo de BSOD", p->PID);
            
            log_debug(logger, "## (Estaba en READY)");
            }
        }
    }
    if(lock_ready) pthread_mutex_unlock(&mutex_ready);

    // EXEC
    bool lock_exec = (pthread_mutex_trylock(&mutex_exec) == 0);
    for(int i = 0; i < list_size(lista_exec); i++){
        t_pcb* p = list_get(lista_exec, i);
        if(p) {
            log_info(logger, "## (%d) finalizo su ejecucion con motivo de BSOD", p->PID);
            log_debug(logger, "## (Estaba en EXEC)");
            }
    }
    if(lock_exec) pthread_mutex_unlock(&mutex_exec);

    // BLOCK
    bool lock_block = (pthread_mutex_trylock(&mutex_block) == 0);
    for(int i = 0; i < list_size(lista_block); i++){
        t_pcb* p = list_get(lista_block, i);
        if(p) {
            log_info(logger, "## (%d) finalizo su ejecucion con motivo de BSOD", p->PID);
            log_debug(logger, "## (Estaba en BLOCK)");
            }
    }
    if(lock_block) pthread_mutex_unlock(&mutex_block);

    // SUSP.BLOCK y SUSP.READY (mediano plazo)
    bool lock_susp = (pthread_mutex_trylock(&mutex_suspension) == 0);
    for(int i = 0; i < list_size(lista_susp_block); i++){
        t_pcb* p = list_get(lista_susp_block, i);
        if(p) {
            log_info(logger, "## (%d) finalizo su ejecucion con motivo de BSOD", p->PID);
            log_debug(logger, "## (Estaba en SUSP.BLOCK)");
            }
    }
    for(int i = 0; i < list_size(lista_susp_ready); i++){
        t_pcb* p = list_get(lista_susp_ready, i);
        if(p) {
            log_info(logger, "## (%d) finalizo su ejecucion con motivo de BSOD", p->PID);
            log_debug(logger, "## (Estaba en SUSP.READY)");
            }
    }
    if(lock_susp) pthread_mutex_unlock(&mutex_suspension);

    log_error(logger, "## Kernel Scheduler finalizado por BSOD");
    exit(EXIT_FAILURE);
}

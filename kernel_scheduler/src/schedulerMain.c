#include "schedulerMain.h"
#include "atencion_io_cpu.h"
#include "atencion_cpu.h"
#include "atencion_io.h"


int main(int argc, char* argv[]) {

    validarArgumentos(argc, argv);

    archivo_config = argv[1];
    path_proceso_inicial = argv[2];

    inicializarScheduler();

    conexionKernelMemory();

    iniciarServidorScheduler();
    
    inicializar_planificador();

    iniciar_planificadores();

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
    
    log_info(logger, "Kernel Scheduler inicializado");
    log_info(logger, "Path del proceso inicial: %s", path_proceso_inicial);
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

    log_info(logger, "Kernel Scheduler escuchando conexiones en puerto %s", puerto_escucha);

}


 void inicializar_planificador(){
    
    //Inicializar colas y listas
    cola_io = queue_create();
    cola_cpus_libres = queue_create();
    lista_pseudo_mutex = list_create();
    
    //Inicializar mutex's
    pthread_mutex_init(&mutex_cola_io, NULL);
    pthread_mutex_init(&mutex_cpus_libres, NULL);
    pthread_mutex_init(&mutex_lista_pseudo_mutex, NULL);

    //Inicializar semaforos
    sem_init(&sem_hay_io_en_cola,0,0);
    sem_init(&sem_cpus_libres,0,0);
    
 }


//Aceptamos al cliente CPU o IO, por cada cliente se crea un hilo para atenderlo
void aceptar_cliente() {

  while(1){
        int socket_cliente = esperar_cliente(socket_servidor);
        // Por cada cliente crear un hilo

        if (socket_cliente == -1) {
            log_warning(logger, "Error al aceptar un cliente");
            continue;
        }

        int* socket_puntero = malloc(sizeof(int));

        *socket_puntero = socket_cliente;

        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, (void*)socket_puntero);
        pthread_detach(hilo);
    }
}

void* atender_cliente(void* socket_recibido) {
    int socket_cliente = *(int*)socket_recibido;
    free(socket_recibido);
    
    int32_t tipo_modulo = handshake_servidor(socket_cliente);

    switch (tipo_modulo){
        case ID_IO:{
            int32_t id_io;
            recv(socket_cliente, &id_io, sizeof(int32_t), MSG_WAITALL);
            log_info(logger, "## IO %d Conectado", id_io);
            atender_IO(id_io, socket_cliente);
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
            log_warning(logger, "Handshake inválido");
            close(socket_cliente);
            break;
        }
    }
    close(socket_cliente);
    return NULL;
}



<<<<<<< HEAD

=======
// Funciones de deserializacion -------------------------------------------------------------------------------------------------

void deserializar_cadena(void** stream, char** cadena){
    size_t tamanio_path;
    memcpy(&tamanio_path, *stream, sizeof(size_t));
    *stream += sizeof(size_t);
                
    *cadena = malloc(tamanio_path);
    memcpy(*cadena, *stream, tamanio_path);
    *stream += tamanio_path;
}

void deserializar_numero(void** stream, uint32_t* numero){
    memcpy(numero, *stream, sizeof(uint32_t));
    *stream+= sizeof(uint32_t);
} 

void verificar_paquete(t_paquete* paquete_recibido, op_code codigo_esperado){
    if(paquete_recibido->codigo_operacion != codigo_esperado){
        log_error(logger, "ERROR AL RECIBIR PAQUETE: - Se esperaba op_code %d pero se recibió %d", codigo_esperado, paquete_recibido->codigo_operacion);
        eliminar_paquete(paquete_recibido);
        exit(EXIT_FAILURE);
    }
}
>>>>>>> a0b744a86f9c1f64327622a37c2e2f323ef4f7cb



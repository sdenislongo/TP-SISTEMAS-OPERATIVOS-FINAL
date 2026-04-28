#include "io.h"

//-------------------------------------------------------------------------------------

void inicializar_config(char* path_config){
    config = config_create(path_config);

    if(!config){ 
        printf("ERROR AL ABRIR EL ARCHIVO DE CONFIG\n");
        exit(EXIT_FAILURE);
    }

    puerto_k_s = config_get_string_value(config, "PUERTO_KERNEL_SCHEDULER");
    ip_k_s = config_get_string_value(config, "IP_KERNEL_SCHEDULER");
    nivel_log = config_get_string_value(config, "LOG_LEVEL");
}

//-------------------------------------------------------------------------------------

void inicializar_logger(){
    logger = log_create("io.log", "IO", true, log_level_from_string(nivel_log));

    if (!logger) {
        printf("No se pudo crear el logger\n");
        exit(EXIT_FAILURE);
    }
}

//-------------------------------------------------------------------------------------

void atender_stdin(uint32_t pid, uint32_t cantidad_caracteres, int socket){
    
    t_paquete* paquete_a_enviar = crear_paquete();
    crear_buffer(paquete_a_enviar);
    
    
    
    log_info(logger, "## PID: %u - Ingrese %u caracteres:", pid, cantidad_caracteres);
    char* leido = readline("> ");
    if (leido!=NULL){
        int longitud_escrito = strlen(leido);
        if (longitud_escrito>=cantidad_caracteres){
            agregar_a_paquete(paquete_a_enviar, leido, cantidad_caracteres);
        }
        else{
            agregar_a_paquete(paquete_a_enviar, leido, longitud_escrito);
        }
        
        enviar_paquete(paquete_a_enviar, socket);
        log_info(logger, "Se ha envíado el paquete con lo envíado por teclado");
    }
    else{
        log_error(logger, "Lo envíado por teclado no ha llegado correctamente");
    }

    free(leido);
    eliminar_paquete(paquete_a_enviar);
};

//-------------------------------------------------------------------------------------

void atender_stdout(uint32_t pid, char* cadena, int socket){
    printf("%s\n", cadena);
    log_info(logger, "## PID: %u - %s", pid, cadena);

    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = IO_FINALIZADA;
    paquete->buffer = malloc(sizeof(t_buffer));
    paquete->buffer->size = sizeof(uint32_t);
    paquete->buffer->stream = malloc(sizeof(uint32_t));

    memcpy(paquete->buffer->stream, &pid, sizeof(uint32_t));
    
    enviar_paquete(paquete, socket);
    eliminar_paquete(paquete);

};

//-------------------------------------------------------------------------------------

void atender_sleep(uint32_t pid, uint32_t milisegundos, int socket){
    useconds_t microsec = milisegundos * 1000;
    usleep(microsec);
    log_info(logger, "## PID: %u - Haciendo sleep por %u milisegundos", pid, milisegundos);

    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = IO_FINALIZADA;
    paquete->buffer = malloc(sizeof(t_buffer));
    paquete->buffer->size = sizeof(uint32_t);
    paquete->buffer->stream = malloc(sizeof(uint32_t));

    memcpy(paquete->buffer->stream, &pid, sizeof(uint32_t));
    
    enviar_paquete(paquete, socket);
    eliminar_paquete(paquete);

};

//-------------------------------------------------------------------------------------

void *serializar_paquete_stdin_io(t_paquete *paquete, int bytes){
	void *magic = malloc(bytes);
	int desplazamiento = 0;

	memcpy(magic + desplazamiento, &(paquete->codigo_operacion), sizeof(int));
	desplazamiento += sizeof(int);
	memcpy(magic + desplazamiento, &(paquete->buffer->size), sizeof(int));
	desplazamiento += sizeof(int);
	memcpy(magic + desplazamiento, paquete->buffer->stream, paquete->buffer->size);
	desplazamiento += paquete->buffer->size;

	return magic;
};
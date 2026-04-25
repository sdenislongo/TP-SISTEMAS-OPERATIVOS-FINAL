#include "io.h"

t_log* logger;
t_config* config;
char* nivel_log;
char* puerto_k_s;
char* ip_k_s;

// ------------------------- Corroboro que se pasen los argumentos ---------------------------

int main(int argc, char* argv[]) {
    
    if(argc < 3){
        fprintf(stderr, "Uso: %s [ARCHIVO_CONFIG] [TIPO]\n", argv[0]);
        return EXIT_FAILURE;
    }

    char* tipo_io = argv[2];

    
//------------------------------- Inicio config y logger ------------------------------- 

    inicializar_config(argv[1]);
    inicializar_logger();

// ------------------------------- Inicio conexiones ------------------------------- 

    int socket_io_cliente = iniciar_cliente(ip_k_s, puerto_k_s);
    if (socket_io_cliente==-1){
        abort();
    }

    bool handshake_exito = handshake_cliente(socket_io_cliente, ID_IO);

    if (handshake_exito){
        log_info(logger, "## Conectado a Kernel Scheduler");
    }
    else{
        log_error(logger, "No se ha podido establecer la conexión y el handshake");
        close(socket_io_cliente); //Cierro la conexion
        log_destroy(logger);
        config_destroy(config);
    }

// --------------------- Detectar y ejecutar procesos por IO ------------------------------
    if(strcmp(tipo_io,"STDIN") == 0){
        atender_stdin();
    }   
    else if (strcmp(tipo_io,"STDOUT") == 0){
        atender_stdout();
    }  
    else if (strcmp(tipo_io,"SLEEP") == 0){
        atender_sleep();
    }
    else{
        log_error(logger, "Tipo de IO, no aceptado");
    return EXIT_FAILURE;
    }




    close(socket_io_cliente); //Cierro la conexion

    log_destroy(logger);
    config_destroy(config);
    //Destruyo logger y config
    return 0;
}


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

void inicializar_logger(){
    logger = log_create("io.log", "IO", true, log_level_from_string(nivel_log));

    if (!logger) {
        printf("No se pudo crear el logger\n");
        exit(EXIT_FAILURE);
    }
}


void atender_stdin(int* size_entrada, int socket){
    void* buffer_a_enviar = malloc(size_entrada);
    
    char* leido = readline("> ");
    if (leido!=NULL){
        int longitud_escrito = strlen(leido);
        if (longitud_escrito>=size_entrada){
        memcpy(buffer_a_enviar, leido, size_entrada);
        }
        else{
            memcpy(buffer_a_enviar, leido, longitud_escrito);
        }
        enviar_paquete(buffer_a_enviar, socket);
        log_info(logger, "Se ha envíado el paquete con lo envíado por teclado");
    }
    else{
        log_error(logger, "Lo envíado por teclado no ha llegado correctamente");
    }

    free(leido);
    free(buffer_a_enviar);
};

void atender_stdout(){

};
void atender_sleep(){

};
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
        return EXIT_FAILURE;
    }

// --------------------- Detectar y ejecutar procesos por IO ------------------------------
    
    while(1){
        t_paquete* paquete_IO = recibir_paquete(socket_io_cliente);

        if (paquete_IO == NULL){
            log_error(logger, "Conexión cerrada al momento de recibir el packete de IO");
            return EXIT_FAILURE;
        }

        void* stream = paquete_IO->buffer->stream;
        size_t* tam = malloc(sizeof(size_t));

        if(strcmp(tipo_io,"STDIN") == 0){

            //Deserializar paquete de datos de IO STDIN
            t_datos_stdin* datos = malloc(sizeof(t_datos_stdin));

            memcpy(tam, stream, sizeof(size_t));
            stream += sizeof(size_t);
            memcpy(&(datos->pid), stream, sizeof(uint32_t));
            stream += sizeof(uint32_t);

            memcpy(tam, stream, sizeof(size_t));
            stream += sizeof(size_t);
            memcpy(&(datos->cantidad_caracteres), stream, sizeof(uint32_t));
            stream += sizeof(uint32_t);

            //----------------------------

            atender_stdin(datos->pid, datos->cantidad_caracteres, socket_io_cliente);

            free(datos);
        }   
        else if (strcmp(tipo_io,"STDOUT") == 0){
            t_datos_stdout* datos = malloc(sizeof(t_datos_stdout));
            
            memcpy(tam, stream, sizeof(size_t));
            stream += sizeof(size_t);
            memcpy(&(datos->pid), stream, sizeof(uint32_t));
            stream += sizeof(uint32_t);

            memcpy(&(datos->tamanio), stream, sizeof(size_t));
            stream += sizeof(size_t);
            memcpy(&(datos->cadena), stream, datos->tamanio);
            stream += datos->tamanio;

            atender_stdout(datos->pid, datos->cadena, socket_io_cliente);

            free(datos);
        }  
        else if (strcmp(tipo_io,"SLEEP") == 0){
            t_datos_sleep* datos = malloc(sizeof(t_datos_stdout));
            

            memcpy(tam, stream, sizeof(size_t));
            stream += sizeof(size_t);
            memcpy(&(datos->pid), stream, sizeof(uint32_t));
            stream += sizeof(uint32_t);

            memcpy(tam, stream, sizeof(size_t));
            stream += sizeof(size_t);
            memcpy(&(datos->milisegundos), stream, sizeof(uint32_t));
            stream += sizeof(uint32_t);
            
            atender_sleep(datos->pid, datos->milisegundos, socket_io_cliente);

            free(datos);
        }
        else{
            log_error(logger, "Tipo de IO, no aceptado");
            return EXIT_FAILURE;
        }

        free(tam);
        eliminar_paquete(paquete_IO);
    }




    close(socket_io_cliente); //Cierro la conexion

    log_destroy(logger);
    config_destroy(config);
    //Destruyo logger y config
    return 0;
}



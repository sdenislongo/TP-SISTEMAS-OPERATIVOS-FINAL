#include "io.h"

t_log* logger;
t_config* config;
char* nivel_log;
char* puerto_k_s;
char* ip_k_s;
tipo_de_io tipo_io;

// ------------------------- Corroboro que se pasen los argumentos ---------------------------

int main(int argc, char* argv[]) {
    
    if(argc < 3){
        fprintf(stderr, "Uso: %s [ARCHIVO_CONFIG] [TIPO]\n", argv[0]);
        return EXIT_FAILURE;
    }

    char* tipo_io_string = argv[2];
    tipo_io = transformar_string_a_enum_io(tipo_io_string);
    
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

// --------------------- Envio que tipo de IO soy al Kernel Scheduler ------------------------------

    t_paquete* paquete_con_tipo_io = crear_paquete(TIPO_IO);
    agregar_a_paquete(paquete_con_tipo_io, &tipo_io, sizeof(tipo_de_io));
    enviar_paquete(paquete_con_tipo_io, socket_io_cliente);
    eliminar_paquete(paquete_con_tipo_io);

// --------------------- Detectar y ejecutar procesos por IO ------------------------------
    
    while(1){
        t_paquete* paquete_IO = recibir_paquete(socket_io_cliente);

        if (paquete_IO == NULL){
            log_error(logger, "Conexión cerrada al momento de recibir el packete de IO");
            eliminar_paquete(paquete_IO);
            return EXIT_FAILURE;
        }

        void* stream = paquete_IO->buffer->stream;

        switch (tipo_io)
        {
        case IO_STDIN:{
             //Deserializar paquete de datos de IO STDIN
            t_datos_stdin* datos = malloc(sizeof(t_datos_stdin));

            memcpy(&(datos->pid), stream, sizeof(uint32_t));
            stream += sizeof(uint32_t);

            memcpy(&(datos->cantidad_caracteres), stream, sizeof(uint32_t));
            stream += sizeof(uint32_t);

            //----------------------------

            atender_stdin(datos->pid, datos->cantidad_caracteres, socket_io_cliente);

            free(datos);
            break;
        }
        case IO_STDOUT:{
            t_datos_stdout* datos = malloc(sizeof(t_datos_stdout));

            memcpy(&(datos->pid), stream, sizeof(uint32_t));
            stream += sizeof(uint32_t);

            memcpy(&(datos->tamanio), stream, sizeof(uint32_t));
            stream += sizeof(uint32_t);

            datos->cadena = malloc(datos->tamanio+1);
            memcpy(datos->cadena, stream, datos->tamanio);
            datos->cadena[datos->tamanio] = '\0';
            stream += datos->tamanio;

            atender_stdout(datos->pid, datos->cadena, socket_io_cliente);

            free(datos->cadena);
            free(datos);
            break;
        }
        case IO_SLEEP:{
            t_datos_sleep* datos = malloc(sizeof(t_datos_sleep));
            
            memcpy(&(datos->pid), stream, sizeof(uint32_t));
            stream += sizeof(uint32_t);

            memcpy(&(datos->milisegundos), stream, sizeof(uint32_t));
            stream += sizeof(uint32_t);
            
            atender_sleep(datos->pid, datos->milisegundos, socket_io_cliente);

            free(datos);
            break;
        }
        default:{
            log_error(logger, "Tipo de IO, no aceptado");
            eliminar_paquete(paquete_IO);
            return EXIT_FAILURE;
        }
        }

        eliminar_paquete(paquete_IO);
    }




    close(socket_io_cliente); //Cierro la conexion

    log_destroy(logger);
    config_destroy(config);
    //Destruyo logger y config
    return 0;
}



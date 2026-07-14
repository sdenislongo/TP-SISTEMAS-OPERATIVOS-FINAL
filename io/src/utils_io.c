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
    
    t_paquete* paquete_a_enviar = crear_paquete(IO_FINALIZADA);
    agregar_a_paquete(paquete_a_enviar, &pid, sizeof(uint32_t));
    
    
    log_info(logger, "## PID: %d - Inicio de IO", pid);
    log_info(logger, "## PID: %u - Ingrese %u caracteres:", pid, cantidad_caracteres);

    char* leido = NULL;
    while(leido == NULL){
        leido = readline("> ");
        if (leido!=NULL){
            uint32_t longitud_escrito = strlen(leido);
            uint32_t longitud_a_enviar;
            if (longitud_escrito>=cantidad_caracteres){
                for(int i = cantidad_caracteres; i < longitud_escrito; i++) leido[i] = '\0';
                longitud_a_enviar = cantidad_caracteres+1;
            }
            else
            {
                longitud_a_enviar = longitud_escrito + 1;
            }
            agregar_a_paquete(paquete_a_enviar, &longitud_a_enviar, sizeof(uint32_t));
            agregar_a_paquete(paquete_a_enviar, leido, longitud_a_enviar);
            free(leido);
        }
        else{
            log_error(logger, "Lo envíado por teclado no ha llegado correctamente");
        }      
    }    

    enviar_paquete(paquete_a_enviar, socket);
    log_debug(logger, "Se ha envíado el paquete con lo envíado por teclado");
    eliminar_paquete(paquete_a_enviar);
    log_info(logger, "## PID: %d - Fin de IO", pid);
};

//-------------------------------------------------------------------------------------

void atender_stdout(uint32_t pid, char* cadena, int socket){
    log_info(logger, "## PID: %d - Inicio de IO", pid);
    printf("%s\n", cadena);
    log_info(logger, "## PID: %u - %s", pid, cadena);

    t_paquete* paquete = crear_paquete(IO_FINALIZADA);
    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    enviar_paquete(paquete, socket);
    log_debug(logger, "Se ha envíado el paquete con lo escrito en memoria");
    eliminar_paquete(paquete);
    log_info(logger, "## PID: %d - Fin de IO", pid);
};

//-------------------------------------------------------------------------------------

void atender_sleep(uint32_t pid, uint32_t milisegundos, int socket){
    log_info(logger, "## PID: %d - Inicio de IO", pid);
    useconds_t microsec = milisegundos * 1000;
    log_info(logger, "## PID: %u - Haciendo sleep por %u milisegundos", pid, milisegundos);
    usleep(microsec);

    t_paquete* paquete = crear_paquete(IO_FINALIZADA);
    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    
    log_debug(logger, "Se ha envíado el paquete con la finalizacion del sleep");
    enviar_paquete(paquete, socket);
    eliminar_paquete(paquete);
    log_info(logger, "## PID: %d - Fin de IO", pid);
};

//-------------------------------------------------------------------------------------

tipo_de_io transformar_string_a_enum_io(char* tipo){
    if(strcmp(tipo,"STDIN") == 0){
        return IO_STDIN;
    } 
    else if(strcmp(tipo,"STDOUT") == 0){
        return IO_STDOUT;
    }
    else if(strcmp(tipo,"SLEEP") == 0){
        return IO_SLEEP;
    }
    log_error(logger, "No ha llegado una IO correcta por config");
    return FAIL;
}
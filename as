[33mcommit 728e6ee483f73f11b90a2dd379e06e7c6895537c[m[33m ([m[1;31morigin/io[m[33m)[m
Author: Valen <vcuchallo@frba.utn.edu.com>
Date:   Fri Apr 17 19:59:10 2026 +0000

    Arreglos y agregados del IO

[1mdiff --git a/io/src/io.c b/io/src/io.c[m
[1mnew file mode 100644[m
[1mindex 0000000..b8115b2[m
[1m--- /dev/null[m
[1m+++ b/io/src/io.c[m
[36m@@ -0,0 +1,107 @@[m
[32m+[m[32m#include "io.h"[m
[32m+[m
[32m+[m[32mt_config* config;[m
[32m+[m[32mchar* nivel_log;[m
[32m+[m[32mchar* puerto_k_s;[m
[32m+[m[32mchar* ip_k_s;[m
[32m+[m
[32m+[m[32m// ------------------------- Corroboro que se pasen los argumentos ---------------------------[m
[32m+[m
[32m+[m[32mint main(int argc, char* argv[]) {[m
[32m+[m[41m    [m
[32m+[m[32m    if(argc < 3){[m
[32m+[m[32m        fprintf(stderr, "Uso: %s [ARCHIVO_CONFIG] [TIPO]\n", argv[0]);[m
[32m+[m[32m        return EXIT_FAILURE;[m
[32m+[m[32m    }[m
[32m+[m
[32m+[m[32m    char* tipo_io = argv[2];[m
[32m+[m
[32m+[m[41m    [m
[32m+[m[32m//------------------------------- Inicio config y logger -------------------------------[m[41m [m
[32m+[m
[32m+[m[32m    inicializar_config(argv[1]);[m
[32m+[m[32m    inicializar_logger();[m
[32m+[m
[32m+[m[32m// ------------------------------- Inicio conexiones -------------------------------[m[41m [m
[32m+[m
[32m+[m[32m    int socket_io_cliente = iniciar_cliente(ip_k_s, puerto_k_s);[m
[32m+[m[32m    if (socket_io_cliente==-1){[m
[32m+[m[32m        abort();[m
[32m+[m[32m    }[m
[32m+[m
[32m+[m[32m    bool handshake_exito = handshake_cliente(socket_io_cliente, ID_IO);[m
[32m+[m
[32m+[m[32m    if (handshake_exito){[m
[32m+[m[32m        log_info(logger, "## Conectado a Kernel Scheduler");[m
[32m+[m[32m    }[m
[32m+[m[32m    else{[m
[32m+[m[32m        log_error(logger, "No se ha podido establecer la conexión y el handshake");[m
[32m+[m[32m        close(socket_io_cliente); //Cierro la conexion[m
[32m+[m[32m        log_destroy(logger);[m
[32m+[m[32m        config_destroy(config);[m
[32m+[m[32m    }[m
[32m+[m
[32m+[m[32m// --------------------- Detectar y ejecutar procesos por IO ------------------------------[m
[32m+[m
[32m+[m[32m    if(strcmp(tipo_io,"STDIN") == 0){[m
[32m+[m[32m        atender_stdin();[m
[32m+[m[32m    }[m[41m    [m
[32m+[m[32m    else if (strcmp(tipo_io,"STDOUT") == 0){[m
[32m+[m[32m        atender_stdout();[m
[32m+[m[32m    }[m[41m  [m
[32m+[m[32m    else if (strcmp(tipo_io,"SLEEP") == 0){[m
[32m+[m[32m        atender_sleep();[m
[32m+[m[32m    }[m
[32m+[m[32m    else{[m
[32m+[m[32m        log_error(logger, "Tipo de IO, no aceptado");[m
[32m+[m[32m        return EXIT_FAILURE;[m
[32m+[m[32m    }[m
[32m+[m
[32m+[m
[32m+[m
[32m+[m
[32m+[m
[32m+[m
[32m+[m
[32m+[m
[32m+[m
[32m+[m[32m    close(socket_io_cliente); //Cierro la conexion[m
[32m+[m
[32m+[m[32m    log_destroy(logger);[m
[32m+[m[32m    config_destroy(config);[m
[32m+[m[32m    //Destruyo logger y config[m
[32m+[m[32m    return 0;[m
[32m+[m[32m}[m
[32m+[m
[32m+[m
[32m+[m[32mvoid inicializar_config(char* path_config){[m
[32m+[m[32m    config = config_create(path_config);[m
[32m+[m
[32m+[m[32m    if(!config){[m[41m [m
[32m+[m[32m        printf("ERROR AL ABRIR EL ARCHIVO DE CONFIG\n");[m
[32m+[m[32m        exit(EXIT_FAILURE);[m
[32m+[m[32m    }[m
[32m+[m
[32m+[m[32m    puerto_k_s = config_get_string_value(config, "PUERTO_KERNEL_SCHEDULER");[m
[32m+[m[32m    ip_k_s = config_get_string_value(config, "IP_KERNEL_SCHEDULER");[m
[32m+[m[32m    nivel_log = config_get_string_value(config, "LOG_LEVEL");[m
[32m+[m[32m}[m
[32m+[m
[32m+[m[32mvoid inicializar_logger(){[m
[32m+[m[32m    logger = log_create("io.log", "IO", true, log_level_from_string(nivel_log));[m
[32m+[m
[32m+[m[32m    if (!logger) {[m
[32m+[m[32m        printf("No se pudo crear el logger\n");[m
[32m+[m[32m        exit(EXIT_FAILURE);[m
[32m+[m[32m    }[m
[32m+[m[32m}[m
[32m+[m
[32m+[m[32mvoid atender_stdin(){[m
[32m+[m
[32m+[m[32m};[m
[32m+[m[32mvoid atender_stdout(){[m
[32m+[m
[32m+[m[32m};[m
[32m+[m[32mvoid atender_sleep(){[m
[32m+[m
[32m+[m[32m};[m
\ No newline at end of file[m

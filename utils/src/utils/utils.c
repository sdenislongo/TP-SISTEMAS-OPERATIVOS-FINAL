#include <utils/utils.h>



bool handshake_cliente(int socket_cliente){

    size_t bytes; //Falta añadir los casos de error en 

    int32_t handshake = 1;
    int32_t result;

    bytes = send(socket_cliente, &handshake, sizeof(int32_t), 0);
    bytes = recv(socket_cliente, &result, sizeof(int32_t), MSG_WAITALL);

    if (result == 0){
        return true;
    }
    else{
        return false;
    }
}

void handshake_servidor(int socket_servidor){

    size_t bytes; //Falta añadir casos de error

    int32_t handshake;
    int32_t resultOk = 0;
    int32_t resultError = -1;

    bytes = recv(socket_servidor, &handshake, sizeof(int32_t), MSG_WAITALL);
    if (handshake == 1) {
        bytes = send(socket_servidor, &resultOk, sizeof(int32_t), 0);
    } else {
        bytes = send(socket_servidor, &resultError, sizeof(int32_t), 0);
    }
}

int iniciar_cliente(char* ip, char* port){

    int err;

    struct addrinfo hints, *server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    err = getaddrinfo(ip, port, &hints, &server_info);
    if(err!=0){
        log_error(logger, "getaddrinfo falló para %s:%s → %s", ip, port, gai_strerror(err));
        return -1;
    }
    
    int socket_cliente = socket(server_info->ai_family, server_info->ai_socktype, server_info->ai_protocol);
    if (socket_cliente < 0) {
        log_error(logger, "No se pudo crear el socket → %s", strerror(errno));
        freeaddrinfo(server_info);
        return -1;
    }

    err = connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen);
    if (err != 0) {
        log_error(logger, "No se pudo conectar a %s:%s → %s", ip, port, strerror(errno));
        close(socket_cliente);
        freeaddrinfo(server_info);
        return -1;
    }

    freeaddrinfo(server_info);
    log_trace(logger, "Listo para enviar al servidor");

    return socket_cliente;
}

int iniciar_servidor(char* puerto)
{

    int socket_servidor;

    struct addrinfo hints, *servinfo;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    getaddrinfo(NULL, puerto, &hints, &servinfo);

    // Creamos el socket de escucha del servidor
    socket_servidor = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);

    // Asociamos el socket a un puerto
    bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);

    // Escuchamos las conexiones entrantes
    listen(socket_servidor, SOMAXCONN);

    freeaddrinfo(servinfo);

    log_trace(logger, "Listo para escuchar a mi cliente");

    return socket_servidor;
}

int esperar_cliente(int socket_servidor)
{

    // Aceptamos un nuevo cliente
    int socket_cliente = accept(socket_servidor, NULL, NULL);
    log_info(logger, "Se conecto un cliente!");

    return socket_cliente;
}
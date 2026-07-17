#include <utils/utils.h>

bool handshake_cliente(int socket_cliente, op_code codigo_modulo){

    size_t bytes; 
    int32_t result;

    if (send_all(socket_cliente, &codigo_modulo, sizeof(int32_t)) <= 0) {
        // El servidor se cayó o la red falló antes de presentarnos
        return false; 
    }

    //Esperamos la respuesta del servidor
    if (recv_all(socket_cliente, &result, sizeof(int32_t)) <= 0) {
        // El servidor no respondió o cerró el socket
        return false; 
    }

    if (result == HANDSHAKE_OK){
        return true;
    }
    else{ 
        return false;
    }
};

int handshake_servidor(int socket_servidor){

    size_t bytes; //Falta añadir casos de error

    int32_t handshake;
    const int32_t handshake_ok = HANDSHAKE_OK;
    const int32_t handshake_fail = HANDSHAKE_FAIL;

	// Recibimos la identificación del cliente
    if (recv_all(socket_servidor, &handshake, sizeof(int32_t)) <= 0) {
        // El cliente se desconectó en medio del saludo
        return -1; 
    }
    
	// Validamos qué módulo se quiere conectar
    if (handshake >= ID_KERNEL_MEMORY && handshake < HANDSHAKE_OK) {
        // Es un módulo válido, OK
        if (send_all(socket_servidor, (void*)&handshake_ok, sizeof(int32_t)) <= 0) {
            return -1; // Se cortó justo mientras le enviábamos la confirmación
        }
        return handshake; // Retornamos el ID del módulo conectado
        
    } else {
        // MAL
        // Avisamos que falló (ignoramos el retorno de send_all porque igual vamos a cortar)
        send_all(socket_servidor, (void*)&handshake_fail, sizeof(int32_t));
        return -1;
    }
};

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
};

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

    // Marcamos la IP y el puerto como reusables: evita el "Address already in use"
    // cuando se reinicia el modulo antes de que el puerto salga de TIME_WAIT (~30s).
    int activado = 1;
    setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &activado, sizeof(activado));

    // Asociamos el socket a un puerto
    bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);

    // Escuchamos las conexiones entrantes
    listen(socket_servidor, SOMAXCONN);

    freeaddrinfo(servinfo);

    log_trace(logger, "Listo para escuchar a mi cliente");

    return socket_servidor;
};

int esperar_cliente(int socket_servidor)
{

    // Aceptamos un nuevo cliente
    int socket_cliente = accept(socket_servidor, NULL, NULL);
    log_info(logger, "Se conecto un cliente!");

    return socket_cliente;
};

t_paquete *crear_paquete(op_code tipo)
{
	t_paquete *paquete = malloc(sizeof(t_paquete));
	paquete->codigo_operacion = tipo;
	crear_buffer(paquete);
	return paquete;
}

void crear_buffer(t_paquete *paquete)
{
	paquete->buffer = malloc(sizeof(t_buffer));
	paquete->buffer->size = 0;
	paquete->buffer->stream = NULL;
}

void agregar_a_paquete(t_paquete *paquete, void *valor, uint32_t tamanio)
{
	paquete->buffer->stream = realloc(paquete->buffer->stream, paquete->buffer->size + tamanio);

	memcpy(paquete->buffer->stream + paquete->buffer->size, valor, tamanio);

	paquete->buffer->size += tamanio;
}

void *serializar_paquete(t_paquete *paquete, uint32_t bytes)
{
	void *magic = malloc(bytes);
	int desplazamiento = 0;

	memcpy(magic + desplazamiento, &(paquete->codigo_operacion), sizeof(op_code));
	desplazamiento += sizeof(op_code);
	memcpy(magic + desplazamiento, &(paquete->buffer->size), sizeof(uint32_t));
	desplazamiento += sizeof(uint32_t);
	memcpy(magic + desplazamiento, paquete->buffer->stream, paquete->buffer->size);
	desplazamiento += paquete->buffer->size;

	return magic;
}

bool enviar_paquete(t_paquete *paquete, int socket_cliente)
{
	int bytes = paquete->buffer->size + 2 * sizeof(int);
	void *a_enviar = serializar_paquete(paquete, bytes);

	if(send_all(socket_cliente, a_enviar, bytes)<=0){
		log_error(logger, "Fallo al enviar paquete. Socket %d desconectado.", socket_cliente);
        free(a_enviar);
        
        return false;
	}
	
	
	free(a_enviar);
	return true;
}

// Función auxiliar para garantizar el envío completo de n bytes
ssize_t send_all(int socket, void *buf, size_t n) {
    size_t total_enviado = 0;
    ssize_t bytes;
    char *ptr = buf;

    while (total_enviado < n) {
        bytes = send(socket, ptr + total_enviado, n - total_enviado, 0);
        
        if (bytes <= 0) {
            return bytes; // Error de red o conexión cerrada
        }
        
        total_enviado += bytes;
    }
    return (ssize_t)total_enviado;
}

void eliminar_paquete(t_paquete *paquete)
{
	free(paquete->buffer->stream);
	free(paquete->buffer);
	free(paquete);
}

/*---------------------------------------Funciones Server---------------------------- */
int recibir_operacion(int socket_cliente)
{
	int cod_op;
	int bytes_recibidos = recv(socket_cliente, &cod_op, sizeof(int), MSG_WAITALL);

	if (bytes_recibidos > 0)
		return cod_op;
	else
	{
		close(socket_cliente);
		return -1;
	}
}

/*-------------------------------Funciones Generales-----------------------------------*/
t_log* iniciar_logger(char* archivo_log, char* nombre_proceso, t_log_level level)
{
	t_log* nuevo_logger;
	//t_log * 	log_create (char *file, char *process_name, bool is_active_console, t_log_level level)
	nuevo_logger = log_create(archivo_log, nombre_proceso, true, level);	
	
	if(nuevo_logger == NULL)
	{
		printf("Error no se pudo crear el logger\n");
		exit(EXIT_FAILURE);
	}
	return nuevo_logger;
}

t_config* iniciar_config(char *nombreconfig)
{
	t_config* nuevo_config;

	nuevo_config = config_create(nombreconfig);

	if (nuevo_config == NULL)
	{
		printf("Error no se pudo leer el config\n");
		exit(EXIT_FAILURE);
	}

	return nuevo_config;
}

void liberar_conexion(int socket_cliente)
{
	close(socket_cliente);
}

void *recibir_buffer(int *size, int socket_cliente)
{
	void *buffer;

	recv(socket_cliente, size, sizeof(int), MSG_WAITALL);
	buffer = malloc(*size);
	recv(socket_cliente, buffer, *size, MSG_WAITALL);

	return buffer;
}

t_paquete *recibir_paquete(int socket_cliente)
{
	t_paquete *paquete = malloc(sizeof(t_paquete));
	if (!paquete)
		return NULL;

	// Recibir el código de operación
	if (recv_all(socket_cliente, &(paquete->codigo_operacion), sizeof(op_code)) <= 0)
	{
		free(paquete);
		return NULL;
	}

	// Recibir el tamaño del buffer
	paquete->buffer = malloc(sizeof(t_buffer));
	if (recv_all(socket_cliente, &(paquete->buffer->size), sizeof(uint32_t)) <= 0)
	{
		free(paquete->buffer);
		free(paquete);
		return NULL;
	}

	// Reservar y recibir el stream, si el paquete trae payload.
	if (paquete->buffer->size == 0)
	{
		paquete->buffer->stream = NULL;
		return paquete;
	}

	paquete->buffer->stream = malloc(paquete->buffer->size);
	if (recv_all(socket_cliente, paquete->buffer->stream, paquete->buffer->size) <= 0)
	{
		free(paquete->buffer->stream);
		free(paquete->buffer);
		free(paquete);
		return NULL;
	}

	return paquete;
}

// Función auxiliar para garantizar la lectura de n bytes, garantiza que se reciban todos los bytes si se fragmenta el envio
ssize_t recv_all(int socket, void *buf, size_t n) {
    size_t total_recibido = 0;
    ssize_t bytes;
    char *ptr = buf;

    while (total_recibido < n) {
        bytes = recv(socket, ptr + total_recibido, n - total_recibido, 0);
        
        if (bytes <= 0) {
            return bytes; // Error o conexión cerrada
        }
        
        total_recibido += bytes;
    }
    return (ssize_t)total_recibido;
}

//------------------Funciones deserializacion------------------
void deserializar_cadena(void** stream, char** cadena){
    uint32_t tamanio = 0;
    memcpy(&tamanio, *stream, sizeof(uint32_t));
    *stream += sizeof(uint32_t);
                
    *cadena = malloc(tamanio);
    memcpy(*cadena, *stream, tamanio);
    *stream += tamanio;
}

void deserializar_numero(void** stream, uint32_t* numero){
    memcpy(numero, *stream, sizeof(uint32_t));
    *stream+= sizeof(uint32_t);
} 

bool verificar_paquete(t_paquete* paquete_recibido, op_code codigo_esperado){
    if(paquete_recibido->codigo_operacion != codigo_esperado){
        log_error(logger, "ERROR AL RECIBIR PAQUETE: - Se esperaba op_code %d pero se recibió %d", codigo_esperado, paquete_recibido->codigo_operacion);
        return false;
    }
    return true;
}

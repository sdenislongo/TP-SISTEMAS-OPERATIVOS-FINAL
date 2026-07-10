#include <utils/utils.h>
#include "swap.h"


t_log*           logger;
t_config*        swap_config;
char*            ip_kernel_memory;
char*            puerto_kernel_memory;
char*            log_level_str;
char*            swap_file_path;
uint32_t         swap_file_size;
uint32_t         block_size;
FILE*            swap_file;
pthread_mutex_t  mutex_swap_file;
uint32_t cantidad_bloques;


int main(int argc, char* argv[]) {
	
	if (argc < 2){
		fprintf(stderr, "Uso: %s [ARCHIVO_CONFIG]\n", argv[0]);
        return EXIT_FAILURE;
	}

	iniciar_swap_config(argv[1]); //t_config* swap_config = config_create("swap.config");
    logger = iniciar_swap_logger(log_level_str);
	log_info (logger, "SWAP iniciado correctamente");

	// Abrir archivo de SWAP
    swap_file = fopen(swap_file_path, "w+b");
    if (!swap_file) {
        log_error(logger, "No se pudo abrir el archivo de SWAP: %s", swap_file_path);
        return EXIT_FAILURE;
    }

	// Inicializar el archivo con ceros hasta swap_file_size
    fseek(swap_file, swap_file_size - 1, SEEK_SET);
    fputc(0, swap_file);
    fflush(swap_file);

	pthread_mutex_init(&mutex_swap_file, NULL);

	int socket_km = iniciar_cliente(ip_kernel_memory, puerto_kernel_memory);

	if (socket_km == -1) {
		perror("No se pudo conectar con el Kernel Memory");
		fclose(swap_file);
		pthread_mutex_destroy(&mutex_swap_file);
		log_destroy(logger);
		config_destroy(swap_config);
		return EXIT_FAILURE;
	}

	if (!handshake_cliente(socket_km, ID_SWAP)) {
        log_error(logger, "Error en handshake con Kernel Memory");
		fclose(swap_file);
		pthread_mutex_destroy(&mutex_swap_file);
		close(socket_km);
		log_destroy(logger);
		config_destroy(swap_config);

        return EXIT_FAILURE;
    }
	log_info(logger, "## Conectado a Kernel Memory");

	cantidad_bloques = swap_file_size / block_size;

	// Mandar block_size y swap_file_size al KM
    t_paquete* info = crear_paquete(PAQUETE);
    agregar_a_paquete(info, &block_size,     sizeof(uint32_t));
    agregar_a_paquete(info, &swap_file_size, sizeof(uint32_t));
    enviar_paquete(info, socket_km);
    eliminar_paquete(info);

	//Loop de atención al KM
	while (1){
		t_paquete* paquete = recibir_paquete(socket_km);
        if (!paquete) {
            log_warning(logger, "Kernel Memory desconectado");
            break;
        }

		switch (paquete->codigo_operacion) {
            case LEER_BLOQUE: op_leer_bloque(socket_km, paquete);
                break;
            case ESCRIBIR_BLOQUE: op_escribir_bloque(socket_km, paquete);
                break;
            default:
                log_warning(logger, "Operación desconocida: %d", paquete->codigo_operacion);
                break;
        }
        eliminar_paquete(paquete);
	}

	fclose(swap_file);
	pthread_mutex_destroy(&mutex_swap_file);
	close(socket_km);
    log_destroy(logger);
    config_destroy(swap_config);
    return 0;
}

t_log* iniciar_swap_logger(char* log_level_str){
	t_log* swap_logger = log_create ("swap.log","SWAP", true, log_level_from_string(log_level_str));

	if (swap_logger == NULL){
		perror ("Error al crear o encontrar el archivo log de Swap\n");
		exit (EXIT_FAILURE);
	}

	return swap_logger;
}

void iniciar_swap_config(char* pathconf){
	swap_config = config_create(pathconf);

	if (!swap_config){
		perror ("Error al intentar cargar la swap config \n");
		exit (EXIT_FAILURE);
	}

	ip_kernel_memory     = config_get_string_value(swap_config, "IP_KERNEL_MEMORY");
    puerto_kernel_memory = config_get_string_value(swap_config, "PUERTO_KERNEL_MEMORY");
    log_level_str        = config_get_string_value(swap_config, "LOG_LEVEL");
    swap_file_path       = config_get_string_value(swap_config, "SWAP_FILE_PATH");
    swap_file_size       = config_get_int_value(swap_config,    "SWAP_FILE_SIZE");
    block_size           = config_get_int_value(swap_config,    "BLOCK_SIZE");
}


void op_leer_bloque(int socket_km, t_paquete* paquete) {
    uint32_t nro_bloque;
    memcpy(&nro_bloque, paquete->buffer->stream, sizeof(uint32_t));

	if (nro_bloque >= cantidad_bloques) {
    	log_error(logger, "Bloque inválido: %u", nro_bloque);

        t_paquete* resp = crear_paquete(MEMORIA_NO_OK);
        enviar_paquete(resp, socket_km);
        eliminar_paquete(resp);
    	return;
	}

    log_info(logger, "## Lectura del bloque: %u", nro_bloque);

    void* buffer = malloc(block_size);

    pthread_mutex_lock(&mutex_swap_file);
    fseek(swap_file, nro_bloque * block_size, SEEK_SET);
    size_t leidos = fread(buffer, 1, block_size, swap_file);

	if(leidos != block_size){
		log_error(logger, "Error leyendo bloque %u", nro_bloque);
        pthread_mutex_unlock(&mutex_swap_file);
        t_paquete* resp = crear_paquete(MEMORIA_NO_OK);
        enviar_paquete(resp, socket_km);
        eliminar_paquete(resp);
        free(buffer);
        return;
	}
    pthread_mutex_unlock(&mutex_swap_file);

    t_paquete* resp = crear_paquete(MEMORIA_OK);
    agregar_a_paquete(resp, buffer, block_size);
    enviar_paquete(resp, socket_km);
    eliminar_paquete(resp);

    free(buffer);
}


void op_escribir_bloque(int socket_km, t_paquete* paquete) {
    int offset = 0;

    uint32_t nro_bloque;
    memcpy(&nro_bloque, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    void* datos = (char*) paquete->buffer->stream + offset;

	if (nro_bloque >= cantidad_bloques) {
    	log_error(logger, "Bloque inválido: %u", nro_bloque);
        t_paquete* resp = crear_paquete(MEMORIA_NO_OK);
        enviar_paquete(resp, socket_km);
        eliminar_paquete(resp);
    	return;
	}

    log_info(logger, "## Escritura del bloque: %u", nro_bloque);

    pthread_mutex_lock(&mutex_swap_file);
    fseek(swap_file, nro_bloque * block_size, SEEK_SET);
    size_t escritos = fwrite(datos, 1, block_size, swap_file);
	if (escritos != block_size) {
    	log_error(logger, "Error escribiendo bloque %u", nro_bloque);
        pthread_mutex_unlock(&mutex_swap_file);
        t_paquete* resp = crear_paquete(MEMORIA_NO_OK);
        enviar_paquete(resp, socket_km);
        eliminar_paquete(resp);
        return;
	}
    fflush(swap_file);
    pthread_mutex_unlock(&mutex_swap_file);

    t_paquete* resp = crear_paquete(MEMORIA_OK);
    enviar_paquete(resp, socket_km);
    eliminar_paquete(resp);
}

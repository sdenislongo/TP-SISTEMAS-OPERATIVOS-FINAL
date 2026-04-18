#include <utils/utils.h>
#include "swap.h"

int main(int argc, char* argv[]) {
    //saludar("swap");
	
	if (argc < 2){
		fprintf(stderr, "Uso: %s [ARCHIVO_CONFIG]\n", argv[0]);
        return EXIT_FAILURE;
	}

	iniciar_swap_config(argv[1]); //t_config* swap_config = config_create("swap.config");

    logger = iniciar_swap_logger(log_level_str);
	log_info (logger, "SWAP iniciado correctamente");

	int conexion_kernel_memory = iniciar_cliente(ip_kernel_memory, puerto_kernel_memory);

	if (conexion_kernel_memory == -1) {
		perror("No se pudo conectar con la KernelMemory");
		return EXIT_FAILURE;
	}

	log_info(logger, "## Conectado a KernelMemory");

	while (1){
		sleep(1);
	}

	close(conexion_kernel_memory);
    log_destroy(logger);
    config_destroy(swap_config);

    return 0;
}

t_log* iniciar_swap_logger(char* log_level_str) //log_level dinamico
{
	t_log* swap_logger = log_create ("swap.log","SWAP", true, log_level_from_string(log_level_str));

	if (swap_logger == NULL){
		perror ("Error al crear o encontrar el archivo log de Swap\n");
		exit (EXIT_FAILURE);
	}

	return swap_logger;
}

void iniciar_swap_config(char* pathconf)
{
	swap_config = config_create(pathconf);

	if (swap_config == NULL){
		perror ("Error al intentar cargar la swap config \n");
		exit (EXIT_FAILURE);
	}

	ip_kernel_memory = config_get_string_value(swap_config, "IP_KERNEL_MEMORY");
    puerto_kernel_memory = config_get_string_value(swap_config, "PUERTO_KERNEL_MEMORY");
    log_level_str = config_get_string_value(swap_config, "LOG_LEVEL");
}
/*int crear_conexion (char* ip_kernel_memory, char* puerto_kernel_memory){

}
*/
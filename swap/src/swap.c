#include <utils/utils.h>

int main(int argc, char* argv[]) {
    saludar("swap");

    t_log* logger = iniciar_logger();

    t_config* config = config_create("swap.config");

    //log_create = ;
    return 0;
}

t_log* iniciar_logger(void)
{
	t_log* nuevo_logger = log_create ("swap.log","SWAP", true, LOG_LEVEL_INFO);

	if (nuevo_logger == NULL){
		perror ("Algo raro paso con el log de Swap. No se pudo crear o encontrar el archivo \n");
		exit (EXIT_FAILURE);
	}

	return nuevo_logger;
}
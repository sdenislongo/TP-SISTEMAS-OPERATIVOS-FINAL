#include <utils/utils.h>

t_config* config_cpu = config_create("cpu.config");

t_log* logger = log_create("cpu.log", "cpu", true, config_get_string_value(config_cpu, "LOG_LEVEL"))

int main(int argc, char* argv[]) {

int conexion_kernel_memory = iniciar_cliente("127.0.0.1", "4001");

if (handshake_cliente(conexion_kernel_memory) == true){
    printf("joya memory");
} else{
    printf("no joya memory");
}

int conexion_kernel_scheduler = iniciar_cliente("127.0.0.1", "4002");

if (handshake_cliente(conexion_kernel_scheduler) == true){
    printf("joya scheduler");
} else{
    printf("no joya scheduler");
}

int conexion_memory_stick = iniciar_cliente("127.0.0.1", "4003");

if (handshake_cliente(conexion_kernel_scheduler) == true){
    printf("joya stick");
} else{
    printf("no joya stick");
}

return 0;
}

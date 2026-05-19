#include <registrosEInstrucciones.h>

t_log* logger;
uint32_t PID;
t_registros* registros; 

void desempaquetar_registros(t_paquete* paquete){
    void* stream = paquete->buffer->stream;
    memcpy(&(registros->PC), stream, sizeof(registros->PC));
    stream += sizeof(registros->PC);
    memcpy(&(registros->AX), stream, sizeof(registros->AX));
    stream += sizeof(registros->AX);
    memcpy(&(registros->BX), stream, sizeof(registros->BX));
    stream += sizeof(registros->BX);
    memcpy(&(registros->CX), stream, sizeof(registros->CX));
    stream += sizeof(registros->CX);
    memcpy(&(registros->DX), stream, sizeof(registros->DX));
    stream += sizeof(registros->DX);
    memcpy(&(registros->EAX), stream, sizeof(registros->EAX));
    stream += sizeof(registros->EAX);
    memcpy(&(registros->EBX), stream, sizeof(registros->EBX));
    stream += sizeof(registros->EBX);
    memcpy(&(registros->ECX), stream, sizeof(registros->ECX));
    stream += sizeof(registros->ECX);
    memcpy(&(registros->EDX), stream, sizeof(registros->EDX));
    stream += sizeof(registros->EDX);
    memcpy(&(registros->SI), stream, sizeof(registros->SI));
    stream += sizeof(registros->SI);
    memcpy(&(registros->DI), stream, sizeof(registros->DI));
}

char* desempaquetar_instruccion(t_paquete* paquete){
    void* stream = paquete->buffer->stream;
    char* instruccion = malloc(sizeof(paquete>buffer->size + 1));
    memcpy(instruccion, stream, paquete>buffer->size);
    return instruccion;
}

char* fetch(int conexion_kernel_memory){
    t_paquete *elfetch = crear_paquete(FETCH_INSTRUCCION);
    agregar_a_paquete(elfetch, (void*)&(PID), sizeof(PID));
    agregar_a_paquete(elfetch, (void*)&(registros->PC), sizeof(registros->PC));
    enviar_paquete(elfetch, conexion_kernel_memory);
    eliminar_paquete(elfetch);
    t_paquete* instruccion = recibir_paquete(conexion_kernel_memory);
    char* instruccionstring = desempaquetar_instruccion(instruccion);
    eliminar_paquete(instruccion);
    return instruccionstring;
}

void guardar_contexto(int conexion_kernel_memory){
    t_paquete *elcontexto = crear_paquete(GUARDAR_CONTEXTO);
    agregar_a_paquete(elcontexto, (void*)&(PID), sizeof(PID));
    agregar_a_paquete(elcontexto, (void*)&(registros->PC), sizeof(registros->PC));
    agregar_a_paquete(elcontexto, (void*)&(registros->AX), sizeof(registros->AX));
    agregar_a_paquete(elcontexto, (void*)&(registros->BX), sizeof(registros->BX));
    agregar_a_paquete(elcontexto, (void*)&(registros->CX), sizeof(registros->CX));
    agregar_a_paquete(elcontexto, (void*)&(registros->DX), sizeof(registros->DX));
    agregar_a_paquete(elcontexto, (void*)&(registros->EAX), sizeof(registros->EAX));
    agregar_a_paquete(elcontexto, (void*)&(registros->EBX), sizeof(registros->EBX));
    agregar_a_paquete(elcontexto, (void*)&(registros->ECX), sizeof(registros->ECX));
    agregar_a_paquete(elcontexto, (void*)&(registros->EDX), sizeof(registros->EDX));
    agregar_a_paquete(elcontexto, (void*)&(registros->SI), sizeof(registros->SI));
    agregar_a_paquete(elcontexto, (void*)&(registros->DI), sizeof(registros->DI));
    enviar_paquete(elcontexto, conexion_kernel_memory);
    eliminar_paquete(elcontexto);
}

void pedir_contexto(int conexion_kernel_memory){
    t_paquete *elpid = crear_paquete(PEDIR_CONTEXTO);
    agregar_a_paquete(elpid, (void*)&(PID), sizeof(PID);
    enviar_paquete(elpid, conexion_kernel_memory);
    eliminar_paquete(elpid);
    t_paquete* losregistros = recibir_paquete(conexion_kernel_memory);
    desempaquetar_registros(losregistros);
}

void decode_opcode(t_instruccion* instruccion, char* opcodestring){
    if (strcmp(opcodestring, "NOOP" == 0)) instruccion->opcode = NOOP;
    else if (strcmp(opcodestring, "SET" == 0)) instruccion->opcode = SET;
    else if (strcmp(opcodestring, "MOV_IN" == 0)) instruccion->opcode = MOV_IN;
    else if (strcmp(opcodestring, "MOV_OUT" == 0)) instruccion->opcode = MOV_OUT;
    else if (strcmp(opcodestring, "SUM" == 0)) instruccion->opcode = SUM;
    else if (strcmp(opcodestring, "SUB" == 0)) instruccion->opcode = SUB;
    else if (strcmp(opcodestring, "JNZ" == 0)) instruccion->opcode = JNZ;
    else if (strcmp(opcodestring, "COPY_MEM" == 0)) instruccion->opcode = COPY_MEM;
}

void decode_operando();

void decode(t_instruccion* instruccion, char* instruccionstring){
    int i = 0;
    char opcodestring[15];
    for(;instruccionstring[i] != ' '; i++){
        opcodestring[i] = instructionstring[i];
    }
    decode_opcode(instruccion, opcodestring);
}

int main(int argc, char* argv[]) {


    t_config* config_cpu = iniciar_config(argv[1]);
    
    char logname[20];
    snprintf (logname, sizeof(logname), "cpu%s.log", argv[2]);

    logger = iniciar_logger(logname, "CPU", log_level_from_string(config_get_string_value(config_cpu, "LOG_LEVEL")));

    int32_t numero_cpu = atoi(argv[2]);

        int conexion_kernel_scheduler = iniciar_cliente(config_get_string_value(config_cpu, "IP_KERNEL_SCHEDULER"), config_get_string_value(config_cpu, "PUERTO_KERNEL_SCHEDULER"));

    if (handshake_cliente(conexion_kernel_scheduler, ID_CPU) == true){
        log_info(logger, "Conexion con Kernel Scheduler exitosa");
        send(conexion_kernel_scheduler, &numero_cpu, sizeof(int32_t), 0);
    } else{
        log_error(logger, "Error de conexion con Kernel Scheduler");
    }


    int conexion_kernel_memory = iniciar_cliente(config_get_string_value(config_cpu, "IP_KERNEL_MEMORY"), config_get_string_value(config_cpu, "PUERTO_KERNEL_MEMORY"));

    if (handshake_cliente(conexion_kernel_memory, ID_CPU) == true){
        log_info(logger, "Conexion con Kernel Memory exitosa");
        send(conexion_kernel_memory, &numero_cpu, sizeof(int32_t), 0);
    } else{
        log_error(logger, "Error de conexion con Kernel Memory");
    }

    int conexion_memory_stick = iniciar_cliente(config_get_string_value(config_cpu, "IP_MEMORY_STICK"), config_get_string_value(config_cpu, "PUERTO_MEMORY_STICK"));

    if (handshake_cliente(conexion_memory_stick, ID_CPU) == true){
        log_info(logger, "Conexion con Memory Stick exitosa");
        send(conexion_memory_stick, &numero_cpu, sizeof(int32_t), 0);
    } else{
        log_error(logger, "Error de conexion con Memory Stick");
    }

    log_destroy(logger);
    config_destroy(config_cpu);

    close(conexion_kernel_memory);
    close(conexion_kernel_scheduler);
    close(conexion_memory_stick);

    return 0;
}

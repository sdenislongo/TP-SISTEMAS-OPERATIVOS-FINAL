#include <registrosEInstrucciones.h>
#include <math.h>

int conexion_kernel_memory;
int conexion_kernel_scheduler;
t_log* logger;
uint32_t PID;
t_registros* registros;
t_queue* cola_interrupts;
pthread_mutex_t mutex_cola_interrupts;
pthread_mutex_t mutex_lista_memoria;
t_list* lista_de_segmentos;
t_list* lista_de_memory_sticks; 
uint32_t TAM_MAX_SEGMENTO;
bool desalojada = false;

typedef struct {
    uint32_t direccion_fisica;
    bool hubo_segfault;
} segfaultcheck;

void desempaquetar_contexto(t_paquete* paquete){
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
    stream += sizeof(registros->SI);
    
    uint32_t* cant_segmentos = malloc(sizeof(uint32_t));
    memcpy(cant_segmentos, stream, sizeof(uint32_t));
    stream += sizeof(uint32_t);
    t_segmento* segmento_a_copiar = malloc(sizeof(t_segmento));
    for(int i = 0; i < *cant_segmentos; i++){
        memcpy(&(segmento_a_copiar->id_segmento), stream, sizeof(segmento_a_copiar->id_segmento));
        stream += sizeof(segmento_a_copiar->id_segmento);
        memcpy(&(segmento_a_copiar->base), stream, sizeof(segmento_a_copiar->base));
        stream += sizeof(segmento_a_copiar->base);
        memcpy(&(segmento_a_copiar->limite), stream, sizeof(segmento_a_copiar->limite));
        stream += sizeof(segmento_a_copiar->limite);
        list_add(lista_de_segmentos, (void*)segmento_a_copiar);
    }
    free(cant_segmentos);
    free(segmento_a_copiar);
}

char* desempaquetar_instruccion(t_paquete* paquete){
    void* stream = paquete->buffer->stream;
    char* instruccion = malloc(paquete->buffer->size + 1);
    memcpy(instruccion, stream, paquete->buffer->size);
    instruccion[paquete->buffer->size] = '\0';
    return instruccion;
}

char* fetch(){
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

void guardar_contexto(){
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

void pedir_contexto(){
    t_paquete *elpid = crear_paquete(PEDIR_CONTEXTO);
    agregar_a_paquete(elpid, (void*)&(PID), sizeof(PID));
    enviar_paquete(elpid, conexion_kernel_memory);
    eliminar_paquete(elpid);
}
void actualizar_contexto(t_paquete* elcontexto){
    list_clean(lista_de_segmentos);
    desempaquetar_contexto(elcontexto);
    eliminar_paquete(elcontexto);
}

void decode_opcode(t_instruccion* instruccion, char* opcodestring){
    if (strcmp(opcodestring, "NOOP") == 0) instruccion->opcode = NOOP;
    else if (strcmp(opcodestring, "SET") == 0) instruccion->opcode = SET;
    else if (strcmp(opcodestring, "MOV_IN") == 0) instruccion->opcode = MOV_IN;
    else if (strcmp(opcodestring, "MOV_OUT") == 0) instruccion->opcode = MOV_OUT;
    else if (strcmp(opcodestring, "SUM") == 0) instruccion->opcode = SUM;
    else if (strcmp(opcodestring, "SUB") == 0) instruccion->opcode = SUB;
    else if (strcmp(opcodestring, "JNZ") == 0) instruccion->opcode = JNZ;
    else if (strcmp(opcodestring, "COPY_MEM") == 0) instruccion->opcode = COPY_MEM;
    else if (strcmp(opcodestring, "MUTEX_CREATE") == 0) instruccion->opcode = MUTEX_CREATE;
    else if (strcmp(opcodestring, "MUTEX_LOCK") == 0) instruccion->opcode = MUTEX_LOCK;
    else if (strcmp(opcodestring, "MUTEX_UNLOCK") == 0) instruccion->opcode = MUTEX_UNLOCK;
    else if (strcmp(opcodestring, "MEM_FREE") == 0) instruccion->opcode = MEM_FREE;
    else if (strcmp(opcodestring, "MEM_ALLOC") == 0) instruccion->opcode = MEM_ALLOC;
    else if (strcmp(opcodestring, "SLEEP") == 0) instruccion->opcode = SLEEP;
    else if (strcmp(opcodestring, "STDOUT") == 0) instruccion->opcode = STDOUT;
    else if (strcmp(opcodestring, "STDIN") == 0) instruccion->opcode = STDIN;
    else if (strcmp(opcodestring, "INIT_PROC") == 0) instruccion->opcode = INIT_PROC;
    else if (strcmp(opcodestring, "EXIT") == 0) instruccion->opcode = EXIT;
}

size_t decode_registro(char* registrostring, void** operando){
    if (strcmp(registrostring, "AX") == 0) {*operando = &(registros->AX); return 1;}
    else if (strcmp(registrostring, "BX") == 0) {*operando = &(registros->BX); return 1;}
    else if (strcmp(registrostring, "CX") == 0) {*operando = &(registros->CX); return 1;}
    else if (strcmp(registrostring, "DX") == 0) {*operando = &(registros->DX); return 1;}
    else if (strcmp(registrostring, "EAX") == 0) {*operando = &(registros->EAX); return 4;}
    else if (strcmp(registrostring, "EBX") == 0) {*operando = &(registros->EBX); return 4;}
    else if (strcmp(registrostring, "ECX") == 0) {*operando = &(registros->ECX); return 4;}
    else if (strcmp(registrostring, "EDX") == 0) {*operando = &(registros->EDX); return 4;}
    else if (strcmp(registrostring, "SI") == 0) {*operando = &(registros->SI); return 4;}
    else if (strcmp(registrostring, "DI") == 0) {*operando = &(registros->DI); return 4;}
    else if (strcmp(registrostring, "PC") == 0) {*operando = &(registros->PC); return 4;}
    return 0;
}

char* decode(t_instruccion* instruccion, char* instruccionstring){

    memset(instruccion, 0, sizeof(t_instruccion));

    int i = 0;
    char* opcodestring = malloc(strlen(instruccionstring)+1);
    for(;instruccionstring[i] != ' ' && instruccionstring[i] != '\0'; i++){
        opcodestring[i] = instruccionstring[i];
    }
    opcodestring[i] = '\0';
    i++;
    decode_opcode(instruccion, opcodestring);
    
    int j = 0;

    switch(instruccion->opcode){ //chequear para decodificar registros como el primer operando
        case NOOP:
        case EXIT:
            break;
        case SET:
        case SUM:
        case SUB:
        case JNZ:
        case COPY_MEM:
        case MOV_IN:
        case MOV_OUT:
        case STDOUT:
        case STDIN:
            char* operandoreg1 = malloc(strlen(instruccionstring)+1);
            j=0;
            for(;instruccionstring[i] != ' ' && instruccionstring[i] != '\0' ; j++){
                operandoreg1[j] = instruccionstring[i];
                i++;
            }
            operandoreg1[j] = '\0';
            i++;
            instruccion->size1 = decode_registro(operandoreg1, &(instruccion->valor1));
            instruccion->puedofreear1 = false;
            free(operandoreg1);
            break;
        case MEM_ALLOC:
        case MEM_FREE:
        case SLEEP:
            uint32_t* operandonum1 = malloc(sizeof(uint32_t));
            char* operandotemp1 = malloc(strlen(instruccionstring)+1);
            j=0;
            for(;instruccionstring[i] != ' ' && instruccionstring[i] != '\0'; j++){
                operandotemp1[j] = instruccionstring[i];
                i++;
            }
            operandotemp1[j] = '\0';
            i++;
            *operandonum1 = atoi(operandotemp1);
            instruccion->valor1 = (void*)operandonum1;
            instruccion->size1 = 4;
            instruccion->puedofreear1 = true;
            free(operandotemp1);
            break;
        case MUTEX_CREATE:
        case MUTEX_LOCK:
        case MUTEX_UNLOCK:
        case INIT_PROC:
            char* operandostring1 = malloc(strlen(instruccionstring)+1);
            j = 0;
            for(;instruccionstring[i] != ' ' && instruccionstring[i] != '\0'; j++){
                operandostring1[j] = instruccionstring[i];
                i++;
            }
            operandostring1[j] = '\0';
            i++;
            instruccion->valor1 = (void*)operandostring1;
            instruccion->size1 = (strlen(operandostring1)+1);
            instruccion->puedofreear1 = true;
            break;
        default:
            break;         
    }
    ////////////////////////////////////////////////
    switch(instruccion->opcode){ //chequear para decodificar registros como el primer operando
        case NOOP:
        case EXIT:
        case MEM_FREE:
        case COPY_MEM:
        case MOV_IN:
        case MOV_OUT:
        case MUTEX_CREATE:
        case MUTEX_LOCK:
        case MUTEX_UNLOCK:   
            break;
        case SUM:
        case SUB:
        case STDOUT:
        case STDIN:
            char* operandoreg2 = malloc(strlen(instruccionstring)+1);
            j = 0;
            for(;instruccionstring[i] != '\0'; j++){
                operandoreg2[j] = instruccionstring[i];
                i++;
            }
            operandoreg2[j] = '\0';
            i++;
            instruccion->size2 = decode_registro(operandoreg2, &(instruccion->valor2));
            instruccion->puedofreear2 = false;
            free(operandoreg2);
            break;
        case SET:    
        case MEM_ALLOC:
        case SLEEP:
        case JNZ:
        case INIT_PROC:
            uint32_t* operandonum2 = malloc(sizeof(uint32_t));

            char* operandotemp2 = malloc(strlen(instruccionstring)+1);
            j = 0;
            for(;instruccionstring[i] != '\0'; j++){
                operandotemp2[j] = instruccionstring[i];
                i++;
            }
            operandotemp2[j] = '\0';
            i++;
            *operandonum2 = atoi(operandotemp2);
            instruccion->valor2 = (void*)operandonum2;
            instruccion->size2 = instruccion->size1;
            free(operandotemp2);
            instruccion->puedofreear2 = true;
            break;
        default:
            break;   
    }
    return opcodestring;
}

bool execute(t_instruccion* instruccion){
    switch(instruccion->opcode){
        case NOOP:
            break;
        case SET:
            set(instruccion->valor1, instruccion->valor2, instruccion->size1);
            break;
        case SUM:   
            sum(instruccion->valor1, instruccion->valor2, instruccion->size1, instruccion->size2);
            break;
        case SUB:
            sub(instruccion->valor1, instruccion->valor2, instruccion->size1, instruccion->size2);
            break;
        case JNZ:
            jnz(instruccion->valor1, instruccion->size1, *(uint32_t*)(instruccion->valor2));
            registros->PC--;
            break;
        case MUTEX_CREATE:
        case MUTEX_LOCK:
        case MUTEX_UNLOCK:
            mutex(instruccion->valor1, instruccion->size1, instruccion->opcode);
            break;
        case STDIN:
        case STDOUT:
            io(instruccion->valor1, instruccion->size1, instruccion->valor2, instruccion->size2,instruccion->opcode);
            break;
        case MEM_ALLOC:
            mem_alloc(*(uint32_t*)instruccion->valor1, *(uint32_t*)instruccion->valor2);
            break;
        case MEM_FREE:
            mem_free(*(uint32_t*)instruccion->valor1);
            break;
        case SLEEP:
            sleep_syscall(*(uint32_t*)instruccion->valor1);
            break;
        case INIT_PROC:
            init_proc(instruccion->valor1, instruccion->size1, *(uint32_t*)instruccion->valor2);
            break;
        case EXIT:
            exit_syscall();
            return true;
            break;
        default:
            break;
        // falta MOV_IN, MOV_OUT Y MEM_COPY, pero requieren memory stick y mmu.
    };
    registros->PC++;
    return false;
}



void* recibir_interrupts(void* puntero_kernel_scheduler){
    int conexion_kernel_scheduler = *(int*) puntero_kernel_scheduler;
    while(1){
   t_paquete* interrupcion = recibir_paquete(conexion_kernel_scheduler);
   log_info(logger, "## Interrupción recibida");
   pthread_mutex_lock(&mutex_cola_interrupts);
   queue_push(cola_interrupts, (void*)interrupcion);
   pthread_mutex_unlock(&mutex_cola_interrupts);
   }
   return NULL;
}

void check_interrupts(){
    while(!queue_is_empty(cola_interrupts)){
        pthread_mutex_lock(&mutex_cola_interrupts);
        t_paquete* paquete_interrupt = queue_pop(cola_interrupts);
        pthread_mutex_unlock(&mutex_cola_interrupts);
        atender_interrupts(paquete_interrupt, conexion_kernel_scheduler);
    }
}

void atender_interrupts(t_paquete* paquete_interrupt){
   switch(paquete_interrupt->codigo_operacion){
    case DESALOJO_CPU:
        desalojar_cpu();
        eliminar_paquete(paquete_interrupt);
        break;
    case EXEC_PROCESO:
        context_switch(paquete_interrupt, conexion_kernel_memory);
        eliminar_paquete(paquete_interrupt);
        break;
   }
   t_paquete* acknowledgement = crear_paquete(INTERRUPTION_ACK);
   enviar_paquete(acknowledgement, conexion_kernel_scheduler);
   eliminar_paquete(acknowledgement);
}

void context_switch(t_paquete* paquete_interrupt){
    void* stream = paquete_interrupt->buffer->stream;
    guardar_contexto(conexion_kernel_memory);
    memcpy(&PID, stream, sizeof(uint32_t));
    pedir_contexto(conexion_kernel_memory);
}

void recibir_pid_inicial(){
    t_paquete* pid_inicial = recibir_paquete(conexion_kernel_scheduler);
    void* stream = pid_inicial->buffer->stream;
    memcpy(&PID, stream, sizeof(uint32_t));
    eliminar_paquete(pid_inicial);
}

void recibir_tam_max_seg(){
    t_paquete* tam = recibir_paquete(conexion_kernel_memory);
    void* stream = tam->buffer->stream;
    memcpy(&TAM_MAX_SEGMENTO, stream, sizeof(uint32_t));
    eliminar_paquete(tam);
}



void* atender_paquetes_km(void* puntero_kernel_memory){
    while(1){
    t_paquete* paquete_km = recibir_paquete(*(int*)puntero_kernel_memory);
    switch (paquete_km->codigo_operacion){
        case CONTEXTO_RESP:{
            actualizar_contexto(paquete_km);
            break;
        }
        case LISTA_MS:{
            actualizar_lista_ms(paquete_km);
            break;
        }
        default:{
        log_warning(logger, "PAQUETE DESCONOCIDO KM");
        break;
    }
    }
    return NULL;
}
}
void actualizar_lista_ms(t_paquete* lista_ms){
    desempaquetar_lista_ms(lista_ms);
    eliminar_paquete(lista_ms);
}

void desempaquetar_lista_ms(t_paquete* lista_ms){
    void* stream = lista_ms->buffer->stream;
    t_memory_stick* ms_para_lista = malloc(sizeof(t_memory_stick));
    uint32_t* cant_ms = malloc(sizeof(uint32_t));
    uint32_t* strlenip = malloc(sizeof(uint32_t));
    uint32_t* strlenpuerto = malloc(sizeof(uint32_t));
    memcpy(cant_ms, stream, sizeof(uint32_t));
    stream += sizeof(uint32_t);
    for(int i = 0; i < *cant_ms; i++){
        memcpy(&ms_para_lista->id, stream, sizeof(ms_para_lista->id));
        stream += sizeof(ms_para_lista->id);
        memcpy(&ms_para_lista->base_global, stream, sizeof(ms_para_lista->base_global));
        stream += sizeof(ms_para_lista->base_global);
        memcpy(&ms_para_lista->tamanio, stream, sizeof(ms_para_lista->tamanio));
        stream += sizeof(ms_para_lista->tamanio);
        memcpy(strlenip, stream, sizeof(uint32_t));
        stream += sizeof(uint32_t);
            char* ip = malloc(*strlenip);
            memcpy(ip, stream, *strlenip);
            stream += *strlenip;
            ms_para_lista->ip = ip;
        memcpy(strlenpuerto, stream, sizeof(uint32_t));
        stream += sizeof(uint32_t);
            char* puerto = malloc(*strlenpuerto);
            memcpy(puerto, stream, *strlenpuerto);
            stream += *strlenpuerto;
            ms_para_lista->puerto = puerto;
        ms_para_lista->socket = iniciar_cliente(ms_para_lista->ip, ms_para_lista->puerto);
    list_add(lista_de_memory_sticks, (void*)ms_para_lista);
    }
    free(cant_ms);
    free(strlenip);
    free(strlenpuerto);
}



segfaultcheck* mmu(uint32_t dir_logica){

    segfaultcheck* returnvalue;
    returnvalue->hubo_segfault = false;
    returnvalue->direccion_fisica = 0;

    uint32_t num_segmento = floor(dir_logica / TAM_MAX_SEGMENTO);
    uint32_t desplazamiento_segmento = dir_logica % TAM_MAX_SEGMENTO;

    bool encontrar_segmento(void* elem){
    t_segmento* seg = elem;
    return seg->id_segmento == num_segmento;
    }

    t_segmento* segmento = list_find(lista_de_segmentos, encontrar_segmento);
    if(segmento == NULL){
        segfault("Segmento Inexistente");
        returnvalue->hubo_segfault = true;
        return returnvalue;
    }
    uint32_t dir_fisica = segmento->base + desplazamiento_segmento;
    returnvalue->direccion_fisica = dir_fisica;
    if(dir_fisica > segmento->limite + segmento->base){
        char strdir[20];
        snprintf(strdir, sizeof(strdir), "%d", dir_fisica);
        segfault(strdir);
        returnvalue->hubo_segfault = true;
    }
    return returnvalue;
}

void segfault(char* str){
    exit_syscall();
    log_error(logger, "## PID: %d - SEGMENTATION FAULT - %s", PID, str);
}

void desalojar_cpu(){
    desalojada = true;
}

int main(int argc, char* argv[]) {


    t_config* config_cpu = iniciar_config(argv[1]);
    
    char logname[20];
    snprintf (logname, sizeof(logname), "cpu%s.log", argv[2]);

    logger = iniciar_logger(logname, "CPU", log_level_from_string(config_get_string_value(config_cpu, "LOG_LEVEL")));

    int32_t numero_cpu = atoi(argv[2]);

    conexion_kernel_scheduler = iniciar_cliente(config_get_string_value(config_cpu, "IP_KERNEL_SCHEDULER"), config_get_string_value(config_cpu, "PUERTO_KERNEL_SCHEDULER"));

    if (handshake_cliente(conexion_kernel_scheduler, ID_CPU) == true){
        log_info(logger, "Conexion con Kernel Scheduler exitosa");
        send(conexion_kernel_scheduler, &numero_cpu, sizeof(int32_t), 0);
    } else{
        log_error(logger, "Error de conexion con Kernel Scheduler");
    }


   conexion_kernel_memory = iniciar_cliente(config_get_string_value(config_cpu, "IP_KERNEL_MEMORY"), config_get_string_value(config_cpu, "PUERTO_KERNEL_MEMORY"));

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

    if (conexion_kernel_memory == -1 || conexion_kernel_scheduler == -1){
        return 1;
    };
    //inicializar variables globales
        registros = malloc(sizeof(t_registros));
        cola_interrupts = queue_create();
        lista_de_segmentos = list_create();
        lista_de_memory_sticks = list_create();
        recibir_tam_max_seg(conexion_kernel_memory);
        recibir_pid_inicial(conexion_kernel_scheduler);

    //inicializar mutex
        pthread_mutex_init(&mutex_cola_interrupts, NULL);
        pthread_mutex_init(&mutex_lista_memoria, NULL);

    //inicializar hilos
        pthread_t hilo_recibir_interrupts;
        int* puntero_kernel_scheduler = malloc(sizeof(int));
        *puntero_kernel_scheduler = conexion_kernel_scheduler;
        pthread_create(&hilo_recibir_interrupts, NULL, recibir_interrupts, (void*) puntero_kernel_scheduler);

        pthread_t hilo_atender_paquetes_km;
        int* puntero_kernel_memory = malloc(sizeof(int));
        *puntero_kernel_memory = conexion_kernel_memory;
        pthread_create(&hilo_recibir_interrupts, NULL, atender_paquetes_km, (void*) puntero_kernel_memory);


   
    

 

    

    

    

    


    

    pedir_contexto(conexion_kernel_memory);

    t_instruccion* instruccion_siguiente = malloc(sizeof(t_instruccion));
    char* instruccion_string;
    char* opcode_string;

    bool hubo_exit = false;

    while (1){
        if(desalojada){
        instruccion_string = fetch();
        log_info(logger, "## PID: %u - FETCH - Program Counter: %u", PID, registros->PC);
        opcode_string = decode(instruccion_siguiente, instruccion_string);
        hubo_exit = execute(instruccion_siguiente);
        log_info(logger, "## PID: %u - Ejecutando: %s - %s", PID, opcode_string , (instruccion_string + (strlen(opcode_string + 1))));
        free(instruccion_string);
        free(opcode_string);
        if (instruccion_siguiente->puedofreear1 == true) free(instruccion_siguiente->valor1);
        if (instruccion_siguiente->puedofreear2 == true) free(instruccion_siguiente->valor2);
        }
        check_interrupts();
    }

    log_destroy(logger);
    config_destroy(config_cpu);

    close(conexion_kernel_memory);
    close(conexion_kernel_scheduler);
    close(conexion_memory_stick);

    return 0;
}
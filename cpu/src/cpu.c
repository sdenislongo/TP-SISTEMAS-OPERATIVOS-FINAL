#include "registrosEInstrucciones.h"
#include "operacionesPaquetes.h"
#include "operacionesMemoria.h"
#include "utils/utils.h"


int conexion_kernel_memory;
int conexion_kernel_scheduler;
t_log* logger;
uint32_t PID;
t_registros* registros;
t_queue* cola_interrupts;
pthread_mutex_t mutex_cola_interrupts;
pthread_mutex_t mutex_lista_memoria;
sem_t semaforo_fetch;
sem_t semaforo_contexto;
sem_t semaforo_syscalls;
t_list* lista_de_segmentos;
t_list* lista_de_memory_sticks; 
uint32_t TAM_MAX_SEGMENTO;
uint32_t NUM_SEGMENTO_COMPARACION;
uint32_t numero_cpu;
t_paquete* instruccion_fetch;
bool desalojada = false;


char* fetch(){
    t_paquete *elfetch = crear_paquete(FETCH_INSTRUCCION);
    agregar_a_paquete(elfetch, (void*)&(PID), sizeof(PID));
    agregar_a_paquete(elfetch, (void*)&(registros->PC), sizeof(registros->PC));
    enviar_paquete(elfetch, conexion_kernel_memory);
    eliminar_paquete(elfetch);
    sem_wait(&semaforo_fetch);
    char* instruccionstring = desempaquetar_instruccion(instruccion_fetch);
    eliminar_paquete(instruccion_fetch);
    return instruccionstring;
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
    else{
        instruccion->opcode = NOOP;
        log_error(logger, "## PID: %d - INSTRUCCION DESCONOCIDA", PID);
    }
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

void execute(t_instruccion* instruccion){
    bool exiteo = false;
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
        case MUTEX_LOCK:
            desalojada = true; //desalojo preeventivo de mi lado para que no siga ejecutando y reviente todo
            // mutex lock espera a recibir del KS mutex no bloqueado o desalojar.
        case MUTEX_CREATE:
        case MUTEX_UNLOCK:
            mutex(instruccion->valor1, instruccion->size1, instruccion->opcode);
            break;
        case STDIN:
        case STDOUT:
            io(instruccion->valor1, instruccion->size1, instruccion->valor2, instruccion->size2,instruccion->opcode);
            desalojada = true; //desalojo preeventivo de mi lado para que no siga ejecutando y reviente todo
            // tarde o temprano va a recibir del KS desalojar
            break;
        case MEM_ALLOC:
            mem_alloc(*(uint32_t*)instruccion->valor1, *(uint32_t*)instruccion->valor2);
            break;
        case MEM_FREE:
            mem_free(*(uint32_t*)instruccion->valor1);
            break;
        case SLEEP:
            sleep_syscall(*(uint32_t*)instruccion->valor1);
            desalojada = true; //desalojo preeventivo de mi lado para que no siga ejecutando y reviente todo
            // tarde o temprano va a recibir del KS desalojar
            break;
        case INIT_PROC:
            init_proc(instruccion->valor1, instruccion->size1, *(uint32_t*)instruccion->valor2);
            break;
        case EXIT:
            exit_syscall("EXIT");
            exiteo = true; 
            break;
        case MOV_IN:
            exiteo = mov_in(instruccion->valor1, instruccion->size1);
            break;
         case MOV_OUT:
            exiteo = mov_out(instruccion->valor1, instruccion->size1);
            break;
         case COPY_MEM:
            exiteo = copy_mem(instruccion->valor1, instruccion->size1);
            break;
        default:
            break;
    };

    if (instruccion->opcode >= MUTEX_CREATE) sem_wait(&semaforo_syscalls);  //es una syscall
    if (exiteo){
        desalojada = true;
    }
    else{
    registros->PC++;
    if (instruccion->opcode == MEM_ALLOC || MEM_FREE){ //hay que actualizar la tabla de segmentos
        guardar_contexto();
        pedir_contexto();
        sem_wait(&semaforo_contexto);
    }
    }
    
}

int main(int argc, char* argv[]) {


    t_config* config_cpu = iniciar_config(argv[1]);
    
    char logname[20];
    snprintf (logname, sizeof(logname), "cpu%s.log", argv[2]);

    logger = iniciar_logger(logname, "CPU", log_level_from_string(config_get_string_value(config_cpu, "LOG_LEVEL")));

    numero_cpu = atoi(argv[2]);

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

    //inicializar semaforos
        pthread_mutex_init(&mutex_cola_interrupts, NULL);
        pthread_mutex_init(&mutex_lista_memoria, NULL);
        sem_init(&semaforo_fetch, 0, 0);
        sem_init(&semaforo_syscalls, 0, 0);
        sem_init(&semaforo_contexto, 0, 0);


    //inicializar hilos
        pthread_t hilo_recibir_interrupts;
        int* puntero_kernel_scheduler = malloc(sizeof(int));
        *puntero_kernel_scheduler = conexion_kernel_scheduler;
        pthread_create(&hilo_recibir_interrupts, NULL, recibir_interrupts, (void*) puntero_kernel_scheduler);

        pthread_t hilo_atender_paquetes_km;
        int* puntero_kernel_memory = malloc(sizeof(int));
        *puntero_kernel_memory = conexion_kernel_memory;
        pthread_create(&hilo_atender_paquetes_km, NULL, atender_paquetes_km, (void*) puntero_kernel_memory);

    pedir_contexto(conexion_kernel_memory);
    sem_wait(&semaforo_contexto);

    t_instruccion* instruccion_siguiente = malloc(sizeof(t_instruccion));
    char* instruccion_string;
    char* opcode_string;

    while (1){
        if(!desalojada){
        instruccion_string = fetch();
        log_info(logger, "## PID: %u - FETCH - Program Counter: %u", PID, registros->PC);
        opcode_string = decode(instruccion_siguiente, instruccion_string);
        execute(instruccion_siguiente);
        log_info(logger, "## PID: %u - Ejecutando: %s - %s", PID, opcode_string , (instruccion_string + (strlen(opcode_string) + 1)));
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

    return 0;
}
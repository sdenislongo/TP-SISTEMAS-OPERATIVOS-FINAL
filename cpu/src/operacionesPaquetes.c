#include "operacionesPaquetes.h"
#include "operacionesMemoria.h"

void desalojar_cpu(){
    guardar_contexto();
    sem_wait(&semaforo_guardar_contexto);
    pthread_mutex_lock(&mutex_estado_cpu);
    desalojada = true;
    pthread_mutex_unlock(&mutex_estado_cpu);
}

void alojar_cpu(){
    pthread_mutex_lock(&mutex_estado_cpu);
    desalojada = false;
    pthread_mutex_unlock(&mutex_estado_cpu);
}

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
    stream += sizeof(registros->DI);
    
    uint32_t* cant_segmentos = malloc(sizeof(uint32_t));
    memcpy(cant_segmentos, stream, sizeof(uint32_t));
    stream += sizeof(uint32_t);
    
    t_segmento* segmento_a_copiar;
    for(int i = 0; i < *cant_segmentos; i++){
        segmento_a_copiar = malloc(sizeof(t_segmento));
        memcpy(&(segmento_a_copiar->id_segmento), stream, sizeof(segmento_a_copiar->id_segmento));
        stream += sizeof(segmento_a_copiar->id_segmento);
        memcpy(&(segmento_a_copiar->base), stream, sizeof(segmento_a_copiar->base));
        stream += sizeof(segmento_a_copiar->base);
        memcpy(&(segmento_a_copiar->limite), stream, sizeof(segmento_a_copiar->limite));
        stream += sizeof(segmento_a_copiar->limite);
        
        list_add(lista_de_segmentos, (void*)segmento_a_copiar);
    }
    free(cant_segmentos);
}

char* desempaquetar_instruccion(t_paquete* paquete){
    void* stream = paquete->buffer->stream;
    char* instruccion = malloc(paquete->buffer->size + 1);
    memcpy(instruccion, stream, paquete->buffer->size);
    instruccion[paquete->buffer->size] = '\0';
    return instruccion;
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
    list_clean_and_destroy_elements(lista_de_segmentos, free);
    desempaquetar_contexto(elcontexto);
    eliminar_paquete(elcontexto);
}

void* recibir_interrupts(void* puntero_kernel_scheduler){
    int socket_ks = *(int*) puntero_kernel_scheduler;
    free(puntero_kernel_scheduler);
    while(1){
   t_paquete* interrupcion = recibir_paquete(socket_ks);
   if (interrupcion == NULL){
        log_error(logger, "Se cayó Kernel Scheduler");
        return NULL;
    }
   log_info(logger, "## Interrupción recibida");
   pthread_mutex_lock(&mutex_cola_interrupts);
   queue_push(cola_interrupts, (void*)interrupcion);
   pthread_mutex_unlock(&mutex_cola_interrupts);
   sem_post(&semaforo_interrupciones);
   }
   
}

void check_interrupts(){
    if (desalojada) sem_wait(&semaforo_interrupciones);
    while(!queue_is_empty(cola_interrupts)){
        if (!desalojada) sem_wait(&semaforo_interrupciones);
        pthread_mutex_lock(&mutex_cola_interrupts);
        t_paquete* paquete_interrupt = queue_pop(cola_interrupts);
        pthread_mutex_unlock(&mutex_cola_interrupts);
        atender_interrupts(paquete_interrupt);
        if (desalojada && !queue_is_empty(cola_interrupts)) sem_wait(&semaforo_interrupciones);
    }
}

void atender_interrupts(t_paquete* paquete_interrupt){
   switch(paquete_interrupt->codigo_operacion){
    case DESALOJO_CPU:
        desalojar_cpu();
        enviar_acknowledgement();
        break;
    case EXEC_PROCESO:
        context_switch(paquete_interrupt);
        alojar_cpu();
        break;
    default:
    log_warning(logger, "PAQUETE DESCONOCIDO KS %u", paquete_interrupt->codigo_operacion);
        break;
   }
   eliminar_paquete(paquete_interrupt);
   
}

void enviar_acknowledgement(){
   t_paquete* acknowledgement = crear_paquete(INTERRUPTION_ACK);
   agregar_a_paquete(acknowledgement, &PID, sizeof(PID));
   enviar_paquete(acknowledgement, conexion_kernel_scheduler);
   eliminar_paquete(acknowledgement);
}

void context_switch(t_paquete* paquete_interrupt){
    void* stream = paquete_interrupt->buffer->stream;
    memcpy(&PID, stream, sizeof(uint32_t));
    pedir_contexto();
    sem_wait(&semaforo_pedir_contexto);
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
    int socket_km = *(int*)puntero_kernel_memory;
    free(puntero_kernel_memory);
    while(1){
    t_paquete* paquete_km = recibir_paquete(socket_km);
    if (paquete_km == NULL){
        log_error(logger, "Se cayo Kernel Memory");
        return NULL;
    }
    switch (paquete_km->codigo_operacion){
        case CONTEXTO_RESP:{
            pthread_mutex_lock(&mutex_lista_segmentos);
            actualizar_contexto(paquete_km);
            pthread_mutex_unlock(&mutex_lista_segmentos);
            sem_post(&semaforo_pedir_contexto);
            break;
        }
        case LISTA_MS:{
            pthread_mutex_lock(&mutex_lista_memoria);
            actualizar_lista_ms(paquete_km);
            pthread_mutex_unlock(&mutex_lista_memoria);
            break;
        }
        case INSTRUCCION_RESP:{
            instruccion_fetch = paquete_km;
            sem_post(&semaforo_fetch);
            break;
        }
        case MEMORIA_OK:
            sem_post(&semaforo_guardar_contexto);
            eliminar_paquete(paquete_km);
            break;
        case HANDSHAKE_FAIL:
            log_warning(logger, "No se guardo el contexto del PID %u porque ya habia finalizado", PID);
            sem_post(&semaforo_guardar_contexto);
            eliminar_paquete(paquete_km);
            break;
        default:{
        log_warning(logger, "PAQUETE DESCONOCIDO KM %u", paquete_km->codigo_operacion);
        eliminar_paquete(paquete_km);
        break;
    }
    }   
}
}

void actualizar_lista_ms(t_paquete* lista_ms){
    desempaquetar_lista_ms(lista_ms);
    eliminar_paquete(lista_ms);
}

void desempaquetar_lista_ms(t_paquete* lista_ms){
    void* stream = lista_ms->buffer->stream;
    uint32_t* cant_ms = malloc(sizeof(uint32_t));
    uint32_t* strlenip = malloc(sizeof(uint32_t));
    uint32_t* strlenpuerto = malloc(sizeof(uint32_t));
    memcpy(cant_ms, stream, sizeof(uint32_t));
    stream += sizeof(uint32_t);
    for(int i = 0; i < *cant_ms; i++){
        t_memory_stick* ms_para_lista = malloc(sizeof(t_memory_stick));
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
         if (handshake_cliente(ms_para_lista->socket, ID_CPU) == true){
        log_debug(logger, "Conexion con Memory Stick #%u exitosa", ms_para_lista->id);
        send(ms_para_lista->socket, &numero_cpu, sizeof(int32_t), 0);
    } else{
        log_error(logger, "Error de conexion con Memory Stick #%u", ms_para_lista->id);
        }
    list_add(lista_de_memory_sticks, (void*)ms_para_lista);
    }
    free(cant_ms);
    free(strlenip);
    free(strlenpuerto);
}

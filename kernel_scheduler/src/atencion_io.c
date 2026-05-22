#include "atencion_io.h"

#include "schedulerMain.h"
#include "procesos.h"
#include "atencion_io_cpu.h"

void atender_IO(uint32_t id_io, int socket_cliente){
    t_paquete* tipo_io = recibir_paquete(socket_cliente); 

    void* stream = tipo_io->buffer->stream;
    tipo_de_io tipo;
    memcpy(&tipo, stream, sizeof(tipo_de_io));
    eliminar_paquete(tipo_io);

    switch (tipo)
    {
    case IO_STDIN:{
        /* code */
        break;
    }
        
    case IO_STDOUT:{
        sem_wait(&sem_hay_io_en_cola);
        t_pedido_io* data_stdout = queue_peek(cola_io); 
        // ESTO SOLO FUNCIONA SI HAY UNA SOLA INSTANCIA POR TIPO DE IO, SI NO SE TENDRIAN QUE HACER UNA COLA POR TIPO DE IO Y POPEAR DIRECTO
        if(data_stdout->tipo == IO_STDOUT){
            pthread_mutex_lock(&mutex_cola_io);
            queue_pop(cola_io);
            pthread_mutex_unlock(&mutex_cola_io);

// -------- Enviar paquete a kernel memory para leer de memoria la cadena que debo enviar a IO ---------------------------------------------------
            t_paquete* paquete_a_kernel_memory = crear_paquete(DATA_IO);
            agregar_a_paquete(paquete_a_kernel_memory, &data_stdout->pid, sizeof(uint32_t));
            agregar_a_paquete(paquete_a_kernel_memory, &data_stdout->tamanio, sizeof(uint32_t));
            agregar_a_paquete(paquete_a_kernel_memory, &data_stdout->cadena, sizeof(uint32_t));
            enviar_paquete(paquete_a_kernel_memory, socket_km_servidor);
            /* Le manda al kernel memory el tamanio a leer y la direccion logica fisica
            (tamanio = tamanio a leer, cadena = direccion logica fisica) */
            eliminar_paquete(paquete_a_kernel_memory);

// -------- Recibir paquete de kernel memory con los datos que debo enviar a IO ---------------------------------------------------
            t_paquete* paquete_datos_stdout_km = recibir_paquete(socket_km_servidor);
            void* stream = paquete_datos_stdout_km->buffer->stream;

            uint32_t pid;
            deserializar_numero(stream, &pid);
            uint32_t tamanio_cadena;
            deserializar_numero(stream, &tamanio_cadena);
            char* cadena = malloc(sizeof(tamanio_cadena));
            deserializar_cadena(stream, &cadena);
            
            eliminar_paquete(paquete_datos_stdout_km);

// --------- Crear y enviar paquete a IO -------------------------------------------------------------------------------------------
            t_paquete* paquete_stdout = crear_paquete(LEER_MEMORIA);
            agregar_a_paquete(paquete_stdout, &pid, sizeof(uint32_t));
            agregar_a_paquete(paquete_stdout, &tamanio_cadena, sizeof(uint32_t));
            agregar_a_paquete(paquete_stdout, &cadena, tamanio_cadena);
            enviar_paquete(paquete_stdout, socket_cliente);
            eliminar_paquete(paquete_stdout);
            
// --------- Esperar respuesta de IO -------------------------------------------------------------------------------------------
            t_paquete* paquete_respuesta = recibir_paquete(socket_cliente);
            op_code codigo = paquete_respuesta->codigo_operacion;

            log_info(logger,":## %d finalizó IO y pasa a READY / SUSP. READY", data_sleep->pid); // Aca hay que evaluar si esta suspendido o no
        }
        free(data_sleep);
        break;
    }
    case IO_SLEEP:{
        sem_wait(&sem_hay_io_en_cola);
        t_pedido_io* data_sleep = queue_peek(cola_io); 
        // ESTO SOLO FUNCIONA SI HAY UNA SOLA INSTANCIA POR TIPO DE IO, SI NO SE TENDRIAN QUE HACER UNA COLA POR TIPO DE IO Y POPEAR DIRECTO
        if(data_sleep->tipo == IO_SLEEP){
            pthread_mutex_lock(&mutex_cola_io);
            queue_pop(cola_io);
            pthread_mutex_unlock(&mutex_cola_io);

            t_paquete* paquete_sleep = crear_paquete(DATA_IO);
            agregar_a_paquete(paquete_sleep, &data_sleep->pid, sizeof(uint32_t));
            agregar_a_paquete(paquete_sleep, &data_sleep->milisegundos, sizeof(uint32_t));
            enviar_paquete(paquete_sleep, socket_cliente);
            eliminar_paquete(paquete_sleep);

            t_paquete* paquete_respuesta = recibir_paquete(socket_cliente);
            op_code codigo = paquete_respuesta->codigo_operacion;

            log_info(logger,":## %d finalizó IO y pasa a READY / SUSP. READY", data_sleep->pid); // Aca hay que evaluar si esta suspendido o no
        }
        free(data_sleep);
        break;
    }
    default:{
        log_error(logger, "La IO %s no pertenece a ningun tipo de IO o no llego bien el paquete", id_io);
        break;
    }
    }
}
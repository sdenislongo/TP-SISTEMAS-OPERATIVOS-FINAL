#include "atencion_io.h"

#include "schedulerMain.h"
#include "procesos.h"
#include "atencion_io_cpu.h"

void atender_IO(uint32_t id_io, int socket_cliente){
    t_paquete* tipo_io = recibir_paquete(socket_cliente); 
    verificar_paquete(tipo_io,TIPO_IO);

    void* stream = tipo_io->buffer->stream;
    tipo_de_io tipo;
    memcpy(&tipo, stream, sizeof(tipo_de_io));
    eliminar_paquete(tipo_io);

    while(1){
/*  LA IMPLEMENTACION SOLO FUNCIONA SI HAY UNA SOLA INSTANCIA POR TIPO DE IO, 
    SI NO SE TENDRIAN QUE HACER UNA COLA POR TIPO DE IO Y POPEAR DIRECTO EN ESA */
        switch (tipo){
        case IO_STDIN:{
            sem_wait(&sem_hay_io_en_cola);
            t_pedido_io* data_stdin = queue_peek(cola_io); 
            if(data_stdin->tipo != IO_STDIN){
                sem_post(&sem_hay_io_en_cola);
                free(data_stdin);
                break;
            }
            
            pthread_mutex_lock(&mutex_cola_io);
            queue_pop(cola_io);
            pthread_mutex_unlock(&mutex_cola_io);

            t_paquete* paquete_a_io = crear_paquete(DATA_IO);
            agregar_a_paquete(paquete_a_io, &data_stdout->pid, sizeof(uint32_t));
            agregar_a_paquete(paquete_a_io, &data_stdout->tamanio, sizeof(uint32_t));
            enviar_paquete(paquete_a_io, socket_km_servidor);
            /* Le manda al IO el tamanio a leer y la direccion logica fisica
            (tamanio = cantidad de caracteres a escribir) */
            eliminar_paquete(paquete_a_io);
            
        }
        case IO_STDOUT:{
            sem_wait(&sem_hay_io_en_cola);
            t_pedido_io* data_stdout = queue_peek(cola_io); 
            if(data_stdout->tipo != IO_STDOUT){
                sem_post(&sem_hay_io_en_cola);
                free(data_stdout);
                break;
            }
            
            pthread_mutex_lock(&mutex_cola_io);
            queue_pop(cola_io);
            pthread_mutex_unlock(&mutex_cola_io);

    // -------- Enviar paquete a kernel memory para leer de memoria la cadena que debo enviar a IO ---------------------------------------------------
            t_paquete* paquete_a_kernel_memory = crear_paquete(LECTURA_STDOUT);
            agregar_a_paquete(paquete_a_kernel_memory, &data_stdout->pid, sizeof(uint32_t));
            agregar_a_paquete(paquete_a_kernel_memory, &data_stdout->tamanio, sizeof(uint32_t));
            agregar_a_paquete(paquete_a_kernel_memory, &data_stdout->cadena, sizeof(uint32_t));
            enviar_paquete(paquete_a_kernel_memory, socket_km_servidor);
            /* Le manda al kernel memory el tamanio a leer y la direccion logica fisica
            (tamanio = tamanio a leer, cadena = direccion logica fisica) */
            eliminar_paquete(paquete_a_kernel_memory);

    // -------- Recibir paquete de kernel memory con los datos que debo enviar a IO ---------------------------------------------------
            t_paquete* paquete_datos_stdout_km = recibir_paquete(socket_km_servidor);
            verificar_paquete(paquete_datos_stdout_km, MEMORIA_OK);
            enviar_paquete(paquete_datos_stdout_km, socket_cliente);
            eliminar_paquete(paquete_datos_stdout_km);
                
    // --------- Esperar respuesta de IO -------------------------------------------------------------------------------------------
            t_paquete* paquete_respuesta = recibir_paquete(socket_cliente);
            verificar_paquete(paquete_respuesta, IO_FINALIZADA);

                // HAGO ALGO CON EL PAQUETE?

            eliminar_paquete(paquete_respuesta);

            log_info(logger,":## %d finalizó IO y pasa a READY / SUSP. READY", data_stdout->pid); // Aca hay que evaluar si esta suspendido o no
                
            free(data_stdout);
            break;
        }
        case IO_SLEEP:{
            sem_wait(&sem_hay_io_en_cola);
            t_pedido_io* data_sleep = queue_peek(cola_io); 
            if(data_sleep->tipo != IO_SLEEP){
                sem_post(&sem_hay_io_en_cola);
                free(data_sleep);
                break;
            }
            pthread_mutex_lock(&mutex_cola_io);
            pthread_mutex_unlock(&mutex_cola_io);
            queue_pop(cola_io);

            t_paquete* paquete_sleep = crear_paquete(DATA_IO);
            agregar_a_paquete(paquete_sleep, &data_sleep->pid, sizeof(uint32_t));
            agregar_a_paquete(paquete_sleep, &data_sleep->milisegundos, sizeof(uint32_t));
            enviar_paquete(paquete_sleep, socket_cliente);
            eliminar_paquete(paquete_sleep);

            t_paquete* paquete_respuesta = recibir_paquete(socket_cliente);
            verificar_paquete(paquete_respuesta, IO_FINALIZADA);
        
            log_info(logger,":## %d finalizó IO y pasa a READY / SUSP. READY", data_sleep->pid); // Aca hay que evaluar si esta suspendido o no
            
        }
        default:{
            log_error(logger, "La IO %s no pertenece a ningun tipo de IO o no llego bien el paquete", id_io);
            break;
        }
        }
    }
}
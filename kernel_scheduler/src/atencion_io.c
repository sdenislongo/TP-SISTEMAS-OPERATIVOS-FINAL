#include "utils/utils.h"

#include "atencion_io.h"
#include "schedulerMain.h"
#include "procesos.h"
#include "atencion_io_cpu.h"
#include "estructuras.h"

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
            pthread_mutex_lock(&mutex_cola_io);

            t_pedido_io* data_stdin = queue_peek(cola_io); 
            if(data_stdin == NULL || data_stdin->tipo != IO_STDIN){
                pthread_mutex_unlock(&mutex_cola_io);
                sem_post(&sem_hay_io_en_cola);
                break;
            }
            
            queue_pop(cola_io);
            pthread_mutex_unlock(&mutex_cola_io);

            t_paquete* paquete_a_io = crear_paquete(DATA_IO);
            agregar_a_paquete(paquete_a_io, &data_stdin->pid, sizeof(uint32_t));
            agregar_a_paquete(paquete_a_io, &data_stdin->tamanio, sizeof(uint32_t));
            enviar_paquete(paquete_a_io, socket_cliente);
            /* Le manda al IO el tamanio a leer y la direccion logica fisica
            (tamanio = cantidad de caracteres a escribir) */
            eliminar_paquete(paquete_a_io);

            // Recibo datos de STDIN de la IO finalizada
            t_paquete* paquete_datos_de_stdin = recibir_paquete(socket_cliente);
            verificar_paquete(paquete_datos_de_stdin, IO_FINALIZADA);

            void* stream = paquete_datos_de_stdin->buffer->stream;

            uint32_t pid;
            deserializar_numero(&stream, &pid);
            char* cadena_escrita;
            deserializar_cadena(&stream, &cadena_escrita);
            
            eliminar_paquete(paquete_datos_de_stdin);

            /* Le manda al KM la direccion logica fisica y la cadena a escribir
            (tamanio = cantidad de caracteres a escribir) */
            t_paquete* paquete_resultados_a_km = crear_paquete(ESCRITURA_STDIN);
            uint32_t tamanio_escrito = strlen(cadena_escrita);
            tamanio_escrito++;
            agregar_a_paquete(paquete_resultados_a_km, &tamanio_escrito, sizeof(uint32_t));
            agregar_a_paquete(paquete_resultados_a_km, cadena_escrita, tamanio_escrito);
            agregar_a_paquete(paquete_resultados_a_km, &data_stdin->direccion_logica, sizeof(uint32_t));

            enviar_paquete(paquete_resultados_a_km, socket_km_servidor);

            eliminar_paquete(paquete_resultados_a_km);
            free(cadena_escrita);   

            sem_post(sem_finalizo_io_stdin);

            log_info(logger,":## %d finalizó IO y pasa a READY / SUSP. READY", data_stdin->pid); // Aca hay que evaluar si esta suspendido o no

            free(data_stdin);
            break;
        }
        case IO_STDOUT:{
            sem_wait(&sem_hay_io_en_cola);
            pthread_mutex_lock(&mutex_cola_io);

            t_pedido_io* data_stdout = queue_peek(cola_io); 
            if(data_stdout == NULL || data_stdout->tipo != IO_STDOUT){
                pthread_mutex_unlock(&mutex_cola_io);
                sem_post(&sem_hay_io_en_cola);
                break;
            }
        
            queue_pop(cola_io);
            pthread_mutex_unlock(&mutex_cola_io);

    // -------- Enviar paquete a kernel memory para leer de memoria la cadena que debo enviar a IO ---------------------------------------------------
            t_paquete* paquete_a_kernel_memory = crear_paquete(LECTURA_STDOUT);
            agregar_a_paquete(paquete_a_kernel_memory, &data_stdout->pid, sizeof(uint32_t));
            agregar_a_paquete(paquete_a_kernel_memory, &data_stdout->tamanio, sizeof(uint32_t));
            agregar_a_paquete(paquete_a_kernel_memory, &data_stdout->direccion_logica, sizeof(uint32_t));
            enviar_paquete(paquete_a_kernel_memory, socket_km_servidor);
            /* Le manda al kernel memory el tamanio a leer y la direccion logica fisica
            (tamanio = tamanio a leer, direccion_logica = direccion logica fisica) */
            eliminar_paquete(paquete_a_kernel_memory);

    // -------- Recibir paquete de kernel memory con los datos que debo enviar a IO ---------------------------------------------------
            t_paquete* paquete_datos_stdout_km = recibir_paquete(socket_km_servidor); // Recibo PID, Tamanio de cadena y cadena (en ese orden)
            verificar_paquete(paquete_datos_stdout_km, MEMORIA_OK);
            enviar_paquete(paquete_datos_stdout_km, socket_cliente);
            eliminar_paquete(paquete_datos_stdout_km);
                
    // --------- Esperar respuesta de IO -------------------------------------------------------------------------------------------
            t_paquete* paquete_respuesta = recibir_paquete(socket_cliente);
            verificar_paquete(paquete_respuesta, IO_FINALIZADA);

                // HAGO ALGO CON EL PAQUETE?

            eliminar_paquete(paquete_respuesta);

            sem_post(sem_finalizo_io_stdout);

            log_info(logger,":## %d finalizó IO y pasa a READY / SUSP. READY", data_stdout->pid); 
            // Aca hay que evaluar si esta suspendido o no y falta liberarlo

            free(data_stdout);
            break;
        }
        case IO_SLEEP:{
            sem_wait(&sem_hay_io_en_cola);
            pthread_mutex_lock(&mutex_cola_io);
            t_pedido_io* data_sleep = queue_peek(cola_io); 
            if(data_sleep == NULL || data_sleep->tipo != IO_SLEEP){
                pthread_mutex_unlock(&mutex_cola_io);
                sem_post(&sem_hay_io_en_cola);
                break;
            }
            queue_pop(cola_io);
            pthread_mutex_unlock(&mutex_cola_io);

            t_paquete* paquete_sleep = crear_paquete(DATA_IO);
            agregar_a_paquete(paquete_sleep, &data_sleep->pid, sizeof(uint32_t));
            agregar_a_paquete(paquete_sleep, &data_sleep->milisegundos, sizeof(uint32_t));
            enviar_paquete(paquete_sleep, socket_cliente);
            eliminar_paquete(paquete_sleep);

            t_paquete* paquete_respuesta = recibir_paquete(socket_cliente);
            verificar_paquete(paquete_respuesta, IO_FINALIZADA);
            eliminar_paquete(paquete_respuesta); 

            sem_post(sem_finalizo_io_sleep);

            log_info(logger,":## %d finalizó IO y pasa a READY / SUSP. READY", data_sleep->pid); // Aca hay que evaluar si esta suspendido o no
            free(data_sleep);
            break;  
        }
        default:{
            log_error(logger, "La IO %d no pertenece a ningun tipo de IO o no llego bien el paquete", id_io);
            break;
        }
        }
    }
}
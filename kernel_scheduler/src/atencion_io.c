#include "utils/utils.h"

#include "atencion_io.h"
#include "schedulerMain.h"
#include "procesos.h"
#include "planificador.h"
#include "estructuras.h"
#include "atencion_km.h"
#include "medianoPlazo.h"


void atender_IO(tipo_de_io tipo_io, int socket_io){

    while(1){
/*  LA IMPLEMENTACION SOLO FUNCIONA SI HAY UNA SOLA INSTANCIA POR TIPO DE IO, 
    SI NO SE TENDRIAN QUE HACER UNA COLA POR TIPO DE IO Y POPEAR DIRECTO EN ESA */
        switch (tipo_io){
        case IO_STDIN:{
            sem_wait(&sem_hay_io_stdin_en_cola);
            pthread_mutex_lock(&mutex_cola_io_stdin);

            t_pedido_io* data_stdin = queue_peek(cola_io_stdin); 
            if(data_stdin == NULL || data_stdin->tipo != IO_STDIN){
                pthread_mutex_unlock(&mutex_cola_io_stdin);
                sem_post(&sem_hay_io_stdin_en_cola);
                break;
            }
            
            queue_pop(cola_io_stdin);
            pthread_mutex_unlock(&mutex_cola_io_stdin);

            t_paquete* paquete_a_io = crear_paquete(DATA_IO);
            agregar_a_paquete(paquete_a_io, &data_stdin->proceso->PID, sizeof(uint32_t));
            agregar_a_paquete(paquete_a_io, &data_stdin->tamanio, sizeof(uint32_t));
            enviar_paquete(paquete_a_io, socket_io);
            /* Le manda al IO el tamanio a leer y la direccion logica fisica
            (tamanio = cantidad de caracteres a escribir) */
            eliminar_paquete(paquete_a_io);

            // Recibo datos de STDIN de la IO finalizada
            t_paquete* paquete_datos_de_stdin = recibir_paquete(socket_io);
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
            uint32_t tamanio_escrito = data_stdin->tamanio;
            //tamanio_escrito++;
            agregar_a_paquete(paquete_resultados_a_km, &pid , sizeof(uint32_t));
            agregar_a_paquete(paquete_resultados_a_km, &data_stdin->direccion_logica, sizeof(uint32_t));
            agregar_a_paquete(paquete_resultados_a_km, &tamanio_escrito, sizeof(uint32_t));
            agregar_a_paquete(paquete_resultados_a_km, cadena_escrita, tamanio_escrito);
            
            t_paquete* paquete_respuesta_km = enviar_y_esperar_km(paquete_resultados_a_km); // Recibo PID, Tamanio de cadena y cadena (en ese orden)

            
            if(paquete_respuesta_km->codigo_operacion != MEMORIA_OK) {
                log_error(logger, "## No se ha podido realizar STDIN en proceso (%d)", data_stdin->proceso->PID);
                finalizar_proceso(data_stdin->proceso, "SEG_FAULT");
                //break;
            }
            //Al finalizar la IO se desbloquea el proceso
            else{
                estado_proceso estado_final = finalizar_bloqueo_proceso(data_stdin->proceso);
                log_info(logger,"## (%d) finalizó IO y pasa a %s", data_stdin->proceso->PID , estado_to_string(estado_final));
            }
            
            free(data_stdin);

            eliminar_paquete(paquete_respuesta_km);
            free(cadena_escrita);
            break;

        }
        case IO_STDOUT:{
            sem_wait(&sem_hay_io_stdout_en_cola);
            pthread_mutex_lock(&mutex_cola_io_stdout);

            t_pedido_io* data_stdout = queue_peek(cola_io_stdout); 
            if(data_stdout == NULL || data_stdout->tipo != IO_STDOUT){
                pthread_mutex_unlock(&mutex_cola_io_stdout);
                sem_post(&sem_hay_io_stdout_en_cola);
                break;
            }
        
            queue_pop(cola_io_stdout);
            pthread_mutex_unlock(&mutex_cola_io_stdout);

    // -------- Enviar paquete a kernel memory para leer de memoria la cadena que debo enviar a IO ---------------------------------------------------
            
            t_paquete* paquete_a_kernel_memory = crear_paquete(LECTURA_STDOUT);
            agregar_a_paquete(paquete_a_kernel_memory, &data_stdout->proceso->PID, sizeof(uint32_t));
            agregar_a_paquete(paquete_a_kernel_memory, &data_stdout->direccion_logica, sizeof(uint32_t));
            agregar_a_paquete(paquete_a_kernel_memory, &data_stdout->tamanio, sizeof(uint32_t));
            /* Le manda al kernel memory el tamanio a leer y la direccion logica fisica
            (tamanio = tamanio a leer, direccion_logica = direccion logica fisica) */;

    // -------- Recibir paquete de kernel memory con los datos que debo enviar a IO ---------------------------------------------------
            t_paquete* paquete_datos_stdout_km = enviar_y_esperar_km(paquete_a_kernel_memory); // Recibo PID, Tamanio de cadena y cadena (en ese orden)
            if(!verificar_paquete(paquete_datos_stdout_km, LECTURA_STDOUT)){
                log_error(logger, "## No se ha podido realizar un STDOUT en el proceso (%d)",data_stdout->proceso->PID); 
                finalizar_proceso(data_stdout->proceso, "SEG_FAULT");
                eliminar_paquete(paquete_datos_stdout_km);
                free(data_stdout);
                break;
            }
            enviar_paquete(paquete_datos_stdout_km, socket_io);
            eliminar_paquete(paquete_datos_stdout_km);

    // --------- Esperar respuesta de IO -------------------------------------------------------------------------------------------
            t_paquete* paquete_respuesta = recibir_paquete(socket_io);
            verificar_paquete(paquete_respuesta, IO_FINALIZADA);
            eliminar_paquete(paquete_respuesta);

            //Al finalizar la IO se desbloquea el proceso
            estado_proceso estado_final = finalizar_bloqueo_proceso(data_stdout->proceso);
            log_info(logger,"## (%d) finalizó IO y pasa a %s", data_stdout->proceso->PID , estado_to_string(estado_final));
            free(data_stdout);
            break;
        }
        case IO_SLEEP:{
            sem_wait(&sem_hay_io_sleep_en_cola);
            pthread_mutex_lock(&mutex_cola_io_sleep);
            t_pedido_io* data_sleep = queue_peek(cola_io_sleep); 
            if(data_sleep == NULL || data_sleep->tipo != IO_SLEEP){
                pthread_mutex_unlock(&mutex_cola_io_sleep);
                sem_post(&sem_hay_io_sleep_en_cola);
                break;
            }
            queue_pop(cola_io_sleep);
            pthread_mutex_unlock(&mutex_cola_io_sleep);

            t_paquete* paquete_sleep = crear_paquete(DATA_IO);
            agregar_a_paquete(paquete_sleep, &data_sleep->proceso->PID, sizeof(uint32_t));
            agregar_a_paquete(paquete_sleep, &data_sleep->milisegundos, sizeof(uint32_t));
            enviar_paquete(paquete_sleep, socket_io);
            eliminar_paquete(paquete_sleep);

            t_paquete* paquete_respuesta = recibir_paquete(socket_io);
            verificar_paquete(paquete_respuesta, IO_FINALIZADA);
            eliminar_paquete(paquete_respuesta); 

            //Al finalizar la IO se desbloquea el proceso
            estado_proceso estado_final = finalizar_bloqueo_proceso(data_sleep->proceso);
            log_info(logger,"## (%d) finalizó IO y pasa a %s", data_sleep->proceso->PID , estado_to_string(estado_final));

            free(data_sleep);
            break;  
        }
        default:{
            log_error(logger, "La IO %d no pertenece a ningun tipo de IO o no llego bien el paquete", tipo_io);
            break;
        }
        }
    }
}
#include "operaciones.h"
#include "memoryStick.h"

bool direccion_valida(uint32_t direccion_fisica, uint32_t tamanio) {
    if (tamanio == 0) {
        log_error(logger, "Tamanio invalido: %u", tamanio);
        return false;
    }

    if (direccion_fisica >= (uint32_t)tamanio_memoria) {
        log_error(logger, "Direccion fuera de rango - Dir. Fisica: %u - Tamanio Memory Stick: %d", direccion_fisica, tamanio_memoria );
        return false;
    }

    if (tamanio > (uint32_t)tamanio_memoria - direccion_fisica) {
        log_error(logger, "Acceso fuera de rango - Dir. Fisica: %u - Tamanio: %u - Tamanio Memory Stick: %d", direccion_fisica, tamanio, tamanio_memoria );
        return false;
    }

    return true;
}

void atender_lectura_memoria(int socket_cliente) {
    int tamanio_buffer;

    void* buffer = recibir_buffer(&tamanio_buffer, socket_cliente);

    if (buffer == NULL) {
        enviar_respuesta_memoria(socket_cliente, MEMORIA_CORRUPTA);
        log_error(logger, "No se pudo recibir el paquete de lectura");
        return;
    }

    int tamanio_minimo = (int)(sizeof(uint32_t) * 2);

    if (tamanio_buffer < tamanio_minimo) {
        enviar_respuesta_memoria(socket_cliente, MEMORIA_CORRUPTA);
        log_error(
            logger,
            "Paquete de lectura truncado - Tamanio recibido: %d - Tamanio minimo esperado: %d",
            tamanio_buffer,
            tamanio_minimo
        );
        free(buffer);
        return;
    }

    void* stream = buffer;

    uint32_t direccion_fisica;
    uint32_t tamanio_a_leer;

    memcpy(&direccion_fisica, stream, sizeof(uint32_t));
    memcpy(&tamanio_a_leer, (char*)stream + sizeof(uint32_t), sizeof(uint32_t));

    free(buffer);

    usleep(memory_delay * 1000);

    if (!direccion_valida(direccion_fisica, tamanio_a_leer)) {
        enviar_respuesta_memoria(socket_cliente, MEMORIA_CORRUPTA);
        return;
    }

    void* datos_leidos = malloc(tamanio_a_leer);

    if (datos_leidos == NULL) {
        enviar_respuesta_memoria(socket_cliente, MEMORIA_CORRUPTA);
        log_error(logger, "No se pudo reservar espacio para guardar la lectura");
        return;
    }

    pthread_mutex_lock(&mutex_memoria);
    memcpy(datos_leidos, (char*)memoria + direccion_fisica, tamanio_a_leer);
    pthread_mutex_unlock(&mutex_memoria);

    enviar_lectura_ok(socket_cliente, datos_leidos, tamanio_a_leer);

    log_info(logger, "## Lectura de %u bytes", tamanio_a_leer);

    free(datos_leidos);
}

void atender_escritura_memoria(int socket_cliente) {
    int tamanio_buffer;

    void* buffer = recibir_buffer(&tamanio_buffer, socket_cliente);

    if (buffer == NULL) {
        enviar_respuesta_memoria(socket_cliente, MEMORIA_CORRUPTA);
        log_error(logger, "No se pudo recibir el paquete de escritura");
        return;
    }

    int tamanio_minimo = (int)(sizeof(uint32_t) * 2);

    if (tamanio_buffer < tamanio_minimo) {
        enviar_respuesta_memoria(socket_cliente, MEMORIA_CORRUPTA);
        log_error(
            logger,
            "Paquete de escritura truncado - Tamanio recibido: %d - Tamanio minimo esperado: %d",
            tamanio_buffer,
            tamanio_minimo
        );
        free(buffer);
        return;
    }

    void* stream = buffer;

    uint32_t direccion_fisica;
    uint32_t tamanio_a_escribir;

    memcpy(&direccion_fisica, stream, sizeof(uint32_t));
    memcpy(&tamanio_a_escribir, (char*)stream + sizeof(uint32_t), sizeof(uint32_t));

    int bytes_disponibles = tamanio_buffer - tamanio_minimo;

    if (tamanio_a_escribir > (uint32_t)bytes_disponibles) {
        enviar_respuesta_memoria(socket_cliente, MEMORIA_CORRUPTA);
        log_error(
            logger,
            "Paquete de escritura truncado - Bytes indicados: %u - Bytes disponibles: %d",
            tamanio_a_escribir,
            bytes_disponibles
        );
        free(buffer);
        return;
    }

    void* contenido = (char*)stream + tamanio_minimo;

    usleep(memory_delay * 1000);

    if (!direccion_valida(direccion_fisica, tamanio_a_escribir)) {
        enviar_respuesta_memoria(socket_cliente, MEMORIA_CORRUPTA);
        free(buffer);
        return;
    }

    pthread_mutex_lock(&mutex_memoria);
    memcpy((char*)memoria + direccion_fisica, contenido, tamanio_a_escribir);
    pthread_mutex_unlock(&mutex_memoria);

    enviar_respuesta_memoria(socket_cliente, MEMORIA_OK);

    log_info(logger, "## Escritura de %u bytes", tamanio_a_escribir);

    free(buffer);
}

// El codigo de operacion viaja en la cabecera del paquete (op_code); el
// receptor (Kernel Memory) lo identifica ahi, no hace falta duplicarlo en el payload.
void enviar_respuesta_memoria(int socket_cliente, op_code codigo) {
    t_paquete* paquete = crear_paquete(codigo);

    uint32_t confirmacion = 1;

    agregar_a_paquete(paquete, &confirmacion, sizeof(uint32_t));

    enviar_paquete(paquete, socket_cliente);
    eliminar_paquete(paquete);
}


// El solicitante espera un paquete cuyo payload sean exactamente los bytes leidos
void enviar_lectura_ok(int socket_cliente, void* datos, uint32_t tamanio) {
    t_paquete* paquete = crear_paquete(MEMORIA_OK);

    agregar_a_paquete(paquete, datos, tamanio);

    enviar_paquete(paquete, socket_cliente);
    eliminar_paquete(paquete);
}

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

    if (direccion_fisica + tamanio > (uint32_t)tamanio_memoria) {
        log_error(logger, "Acceso fuera de rango - Dir. Fisica: %u - Tamanio: %u - Tamanio Memory Stick: %d", direccion_fisica, tamanio, tamanio_memoria );
        return false;
    }

    return true;
}

void atender_lectura_memoria(int socket_cliente, t_paquete* paquete) {
    
    int offset = 0;

    uint32_t direccion_fisica;
    memcpy(&direccion_fisica, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    uint32_t tamanio_a_leer;
    memcpy(&tamanio_a_leer, paquete->buffer->stream + offset, sizeof(uint32_t));

    // Simulo el tiempo que tarda la memoria en responder
    usleep(memory_delay * 1000);

    // Antes de leer, verifico que no me pidan una posicion invalida
    if (!direccion_valida(direccion_fisica, tamanio_a_leer)) {
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    // Reservo un lugar temporal para guardar lo que voy a leer
    void* datos_leidos = malloc(tamanio_a_leer);

    if (datos_leidos == NULL) {
        int respuesta = -1;
        send(socket_cliente, &respuesta, sizeof(int), 0);
        log_error(logger, "No se pudo reservar espacio para guardar la lectura");
        return;
    }

    // Copio desde mi memoria hacia el buffer temporal
    pthread_mutex_lock(&mutex_memoria);
    memcpy(datos_leidos, (char*)memoria + direccion_fisica, tamanio_a_leer);
    pthread_mutex_unlock(&mutex_memoria);

    // Aviso que salio bien y mando los bytes leidos
    t_paquete* resp = crear_paquete(MEMORIA_OK);
    agregar_a_paquete(resp, datos_leidos, tamanio_a_leer);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);

    log_info(logger, "## Lectura de %u bytes", tamanio_a_leer);

    free(datos_leidos);
}

void atender_escritura_memoria(int socket_cliente, t_paquete* paquete) {
    int offset = 0;

    uint32_t direccion_fisica;
    memcpy(&direccion_fisica, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    uint32_t tamanio_a_escribir;
    memcpy(&tamanio_a_escribir, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    void* contenido = paquete->buffer->stream + offset;

    // Simulo el tiempo que tarda la memoria en responder
    usleep(memory_delay * 1000);

    // Antes de escribir, verifico que la direccion sea valida
    if (!direccion_valida(direccion_fisica, tamanio_a_escribir)) {
        t_paquete* resp = crear_paquete(HANDSHAKE_FAIL);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    // Copio los bytes recibidos dentro de mi memoria
    pthread_mutex_lock(&mutex_memoria);
    memcpy((char*)memoria + direccion_fisica, contenido, tamanio_a_escribir);
    pthread_mutex_unlock(&mutex_memoria);

    // Aviso que la escritura salio bien
    t_paquete* resp = crear_paquete(MEMORIA_OK);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);

    log_info(logger, "## Escritura de %u bytes", tamanio_a_escribir);

}
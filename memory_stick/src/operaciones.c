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

void atender_lectura_memoria(int socket_cliente) {
    int tamanio_buffer;

    // Recibo los datos que vinieron dentro del paquete
    void* buffer = recibir_buffer(&tamanio_buffer, socket_cliente);

    if (buffer == NULL) {
        int respuesta = -1;
        send(socket_cliente, &respuesta, sizeof(int), 0);
        log_error(logger, "No se pudo recibir el paquete de lectura");
        return;
    }

    // Uso stream para ir leyendo los datos del paquete en orden
    void* stream = buffer;

    uint32_t direccion_fisica;
    uint32_t tamanio_a_leer;

    // El paquete trae primero la direccion y despues el tamaño
    deserializar_numero(&stream, &direccion_fisica);
    deserializar_numero(&stream, &tamanio_a_leer);

    // Ya saque los datos que necesitaba del paquete
    free(buffer);

    // Simulo el tiempo que tarda la memoria en responder
    usleep(memory_delay * 1000);

    // Antes de leer, verifico que no me pidan una posicion invalida
    if (!direccion_valida(direccion_fisica, tamanio_a_leer)) {
        int respuesta = -1;
        send(socket_cliente, &respuesta, sizeof(int), 0);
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
    int respuesta = 1;
    send(socket_cliente, &respuesta, sizeof(int), 0);
    send(socket_cliente, &tamanio_a_leer, sizeof(uint32_t), 0);
    send(socket_cliente, datos_leidos, tamanio_a_leer, 0);

    log_info(logger, "## Lectura de %u bytes", tamanio_a_leer);

    free(datos_leidos);
}

void atender_escritura_memoria(int socket_cliente) {
    int tamanio_buffer;

    // Recibo los datos que vinieron dentro del paquete
    void* buffer = recibir_buffer(&tamanio_buffer, socket_cliente);

    if (buffer == NULL) {
        int respuesta = -1;
        send(socket_cliente, &respuesta, sizeof(int), 0);
        log_error(logger, "No se pudo recibir el paquete de escritura");
        return;
    }

    // Uso stream para ir leyendo el paquete en orden
    void* stream = buffer;

    uint32_t direccion_fisica;
    uint32_t tamanio_a_escribir;

    // El paquete trae direccion, tamaño y luego los bytes a escribir
    deserializar_numero(&stream, &direccion_fisica);
    deserializar_numero(&stream, &tamanio_a_escribir);

    // En este punto, stream ya apunta al contenido
    void* contenido = stream;

    // Simulo el tiempo que tarda la memoria en responder
    usleep(memory_delay * 1000);

    // Antes de escribir, verifico que la direccion sea valida
    if (!direccion_valida(direccion_fisica, tamanio_a_escribir)) {
        int respuesta = -1;
        send(socket_cliente, &respuesta, sizeof(int), 0);
        free(buffer);
        return;
    }

    // Copio los bytes recibidos dentro de mi memoria
    pthread_mutex_lock(&mutex_memoria);
    memcpy((char*)memoria + direccion_fisica, contenido, tamanio_a_escribir);
    pthread_mutex_unlock(&mutex_memoria);

    // Aviso que la escritura salio bien
    int respuesta = 1;
    send(socket_cliente, &respuesta, sizeof(int), 0);

    log_info(logger, "## Escritura de %u bytes", tamanio_a_escribir);

    free(buffer);
}
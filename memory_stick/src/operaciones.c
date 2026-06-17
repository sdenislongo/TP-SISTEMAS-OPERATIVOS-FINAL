#include "operaciones.h"
#include "memoryStick.h"

bool direccion_valida(int direccion_fisica, int tamanio) {
    if (direccion_fisica < 0) {
        log_error(logger, "Direccion invalida: direccion fisica negativa (%d)", direccion_fisica);
        return false;
    }

    if (tamanio <= 0) {
        log_error(logger, "Tamanio invalido: %d", tamanio);
        return false;
    }

    if (direccion_fisica + tamanio > tamanio_memoria) {
        log_error(
            logger,
            "Acceso fuera de rango - Dir. Fisica: %d - Tamanio: %d - Tamanio Memory Stick: %d",
            direccion_fisica,
            tamanio,
            tamanio_memoria
        );
        return false;
    }

    return true;
}

void atender_lectura_memoria(int socket_cpu) {
    int direccion_fisica;
    int tamanio_a_leer;

    // 1. Recibo la dirección física
    recv(socket_cpu, &direccion_fisica, sizeof(int), MSG_WAITALL);

    // 2. Recibo cuántos bytes tengo que leer
    recv(socket_cpu, &tamanio_a_leer, sizeof(int), MSG_WAITALL);

    // 3. Espero el delay configurado
    usleep(memory_delay * 1000);

    // 4. Valido que la dirección esté dentro de la memoria
    if (!direccion_valida(direccion_fisica, tamanio_a_leer)) {
        int respuesta = -1;
        send(socket_cpu, &respuesta, sizeof(int), 0);
        return;
    }

    // 5. Reservo un buffer temporal para guardar lo leído
    void* datos_leidos = malloc(tamanio_a_leer);

    if (datos_leidos == NULL) {
        int respuesta = -1;
        send(socket_cpu, &respuesta, sizeof(int), 0);
        log_error(logger, "No se pudo reservar buffer para lectura");
        return;
    }

    // 6. Copio desde la memoria del Memory Stick hacia el buffer
    pthread_mutex_lock(&mutex_memoria);
    memcpy(datos_leidos, (char*)memoria + direccion_fisica, tamanio_a_leer);
    pthread_mutex_unlock(&mutex_memoria);

    // 7. Respondo OK + tamaño + datos leídos
    int respuesta = 1;
    send(socket_cpu, &respuesta, sizeof(int), 0);
    send(socket_cpu, &tamanio_a_leer, sizeof(int), 0);
    send(socket_cpu, datos_leidos, tamanio_a_leer, 0);

    // 8. Log obligatorio
    log_info(logger, "## Lectura de %d bytes", tamanio_a_leer);

    // 9. Libero el buffer temporal
    free(datos_leidos);
}

void atender_escritura_memoria(int socket_cpu) {
    int direccion_fisica;
    int tamanio_a_escribir;

    // 1. Recibo la dirección física donde voy a escribir
    recv(socket_cpu, &direccion_fisica, sizeof(int), MSG_WAITALL);

    // 2. Recibo cuántos bytes tengo que escribir
    recv(socket_cpu, &tamanio_a_escribir, sizeof(int), MSG_WAITALL);

    // 3. Reservo un buffer temporal para recibir el contenido
    void* contenido = malloc(tamanio_a_escribir);

    if (contenido == NULL) {
        int respuesta = -1;
        send(socket_cpu, &respuesta, sizeof(int), 0);
        log_error(logger, "No se pudo reservar buffer para escritura");
        return;
    }

    // 4. Recibo los bytes que la CPU quiere escribir
    recv(socket_cpu, contenido, tamanio_a_escribir, MSG_WAITALL);

    // 5. Espero el delay configurado
    usleep(memory_delay * 1000);

    // 6. Valido que la dirección esté dentro de la memoria
    if (!direccion_valida(direccion_fisica, tamanio_a_escribir)) {
        int respuesta = -1;
        send(socket_cpu, &respuesta, sizeof(int), 0);
        free(contenido);
        return;
    }

    // 7. Escribo en la memoria del Memory Stick
    pthread_mutex_lock(&mutex_memoria);
    memcpy((char*)memoria + direccion_fisica, contenido, tamanio_a_escribir);
    pthread_mutex_unlock(&mutex_memoria);

    // 8. Confirmo que la escritura salió bien
    int respuesta = 1;
    send(socket_cpu, &respuesta, sizeof(int), 0);

    // 9. Log obligatorio
    log_info(logger, "## Escritura de %d bytes", tamanio_a_escribir);

    // 10. Libero el buffer temporal
    free(contenido);
}
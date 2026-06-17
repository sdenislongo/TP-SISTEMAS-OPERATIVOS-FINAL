#include "operaciones.h"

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
#include "atencion_km.h"
#include "schedulerMain.h"

pthread_mutex_t mutex_km;

static pthread_mutex_t mutex_respuesta_km;
static pthread_cond_t cond_respuesta_km;
static t_paquete* respuesta_km_pendiente;
static bool hay_respuesta_pendiente;

static void* atender_KM(void* arg);

//Pone en marcha el hilo que atiende a KM
void iniciar_hilo_atencion_km(void)
{
    //iniciamos mutex que toma los pedidos de KM
    pthread_mutex_init(&mutex_km, NULL);

    // iniciamos el mutex que protege la casilla de respuesta de KM
    pthread_mutex_init(&mutex_respuesta_km, NULL);

    // cond_respuesta_km es la condicion que indica que hay respuesta pendiente
    pthread_cond_init(&cond_respuesta_km, NULL);

    // Inicializa la casilla de respuesta
    hay_respuesta_pendiente = false;
    
    // Inicializa la casilla de respuesta
    respuesta_km_pendiente = NULL;


    pthread_t hilo;
    // Crea un hilo que se encarga de leer el socket de KM y despachar avisos espontaneos
    pthread_create(&hilo, NULL, atender_KM, NULL);
    // Desvincula el hilo para que se ejecute en segundo plano y no bloquee la terminación del programa
    pthread_detach(hilo);
}

// Manda un paquete a KM y espera su respuesta
t_paquete* enviar_y_esperar_km(t_paquete* paquete)
{
    //mutex que serializa los pedidos hacia KM (solo un pedido en vuelo a la vez)
    pthread_mutex_lock(&mutex_km);

    // Envia el paquete a KM y espera su respuesta
    enviar_paquete(paquete, socket_km_servidor);

    eliminar_paquete(paquete);

    // Espera a que haya una respuesta pendiente en la casilla de respuesta
    pthread_mutex_lock(&mutex_respuesta_km);
    //mientras no haya respuesta pendiente, espera a que el hilo lector de KM la ponga en la casilla
    while (!hay_respuesta_pendiente) {
        pthread_cond_wait(&cond_respuesta_km, &mutex_respuesta_km);
    }

    // Toma la respuesta de la casilla y la devuelve
    t_paquete* respuesta = respuesta_km_pendiente;
    respuesta_km_pendiente = NULL;
    hay_respuesta_pendiente = false;
    pthread_mutex_unlock(&mutex_respuesta_km);

    pthread_mutex_unlock(&mutex_km);

    return respuesta;
}

//hilo que lee el socket de km 
static void* atender_KM(void* arg)
{
    while (1) {
        t_paquete* paquete = recibir_paquete(socket_km_servidor);

        if (paquete == NULL) {
            log_error(logger, "Se perdió la conexión con Kernel Memory");
            break;
        }

        switch (paquete->codigo_operacion) {
            // Avisos de KM: los resuelve el propio hilo lector, sin pasar por la casilla
            case NUEVA_MEMORIA:
                log_debug(logger, "## KM avisó que hay más memoria disponible");
                break;
            case MEMORIA_CORRUPTA:
                log_error(logger, "## KM avisó memoria corrupta - Blue Screen of Death (BSOD)");
                break;
            case INICIAR_COMPACTACION:
                log_debug(logger, "## KM solicitó compactación - desalojo de CPUs pendiente");
                break;
            case FIN_COMPACTACION:
                log_debug(logger, "## KM avisó fin de compactación - se reanuda la planificación");
                break;
            default:
                //si no es ninguna de esas guardamos lo que envion km para luego pasarselo a los otros hilos
                pthread_mutex_lock(&mutex_respuesta_km);
                respuesta_km_pendiente = paquete;
                hay_respuesta_pendiente = true;
                pthread_cond_signal(&cond_respuesta_km);
                pthread_mutex_unlock(&mutex_respuesta_km);
                continue; // el paquete lo libera quien lo consume de la casilla, no acá
        }

        eliminar_paquete(paquete);
    }

    return NULL;
}

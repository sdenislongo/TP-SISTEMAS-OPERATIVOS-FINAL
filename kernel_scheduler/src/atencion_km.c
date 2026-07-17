#include "atencion_km.h"
#include "schedulerMain.h"
#include "medianoPlazo.h"

pthread_mutex_t mutex_km;

// Casilla de respuesta: como mutex_km garantiza que solo hay un pedido
// pendiente a la vez, alcanza con una variable + un semaforo (sin cond_wait).
static t_paquete* respuesta_km_pendiente;
static sem_t sem_respuesta_km;

static void* atender_KM(void* arg);

//Pone en marcha el hilo que atiende a KM
void iniciar_hilo_atencion_km(void)
{
    //iniciamos mutex que toma los pedidos de KM
    pthread_mutex_init(&mutex_km, NULL);

    // arranca en 0: nadie puede "tomar" una respuesta hasta que el lector haga sem_post
    sem_init(&sem_respuesta_km, 0, 0);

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

    // Envia el paquete a KM
    enviar_paquete(paquete, socket_km_servidor);
    eliminar_paquete(paquete);

    // Se duerme hasta que el hilo atender_KM deje la respuesta y haga sem_post
    sem_wait(&sem_respuesta_km);

    t_paquete* respuesta = respuesta_km_pendiente;
    respuesta_km_pendiente = NULL;
    
    if (respuesta != NULL && respuesta->codigo_operacion == INICIAR_COMPACTACION) {
        return respuesta;             // mutex_km queda tomado a propósito, para que no se meta un MEM_FREE o EXIT de otra CPU
    }

    pthread_mutex_unlock(&mutex_km);

    return respuesta;
}

t_paquete* enviar_cpus_desalojadas_y_esperar(t_paquete* paquete){
    enviar_paquete(paquete, socket_km_servidor);
    eliminar_paquete(paquete);
    sem_wait(&sem_respuesta_km);
    t_paquete* r = respuesta_km_pendiente;
    respuesta_km_pendiente = NULL;
    pthread_mutex_unlock(&mutex_km);
    return r;
}

//hilo que lee el socket de km 
static void* atender_KM(void* arg)
{
    while (1) {
        t_paquete* paquete = recibir_paquete(socket_km_servidor);

        if (paquete == NULL) {
            // Se corto la conexion con KM: sin KM el sistema no puede seguir
            // (nadie puede crear procesos, leer instrucciones, ni pedir memoria),
            // asi que cerramos todo de forma prolija con la misma funcion que
            // ya se usa para MEMORIA_CORRUPTA, en vez de dejar el hilo morir en
            // silencio y que otros pedidos se queden esperando una respuesta que
            // ya nunca va a llegar
            finalizar_scheduler("Se perdió la conexión con Kernel Memory");
            break;
        }

        switch (paquete->codigo_operacion) {
            // Avisos de KM: los resuelve el propio hilo lector, sin pasar por la casilla
            case NUEVA_MEMORIA:
                log_debug(logger, "## KM avisó que hay más memoria disponible");
                // Hay mas memoria: le avisamos al hilo de mediano plazo para que
                // revise los suspendidos. No lo hacemos aca porque ese chequeo
                // manda pedidos a KM y espera respuesta, y este mismo hilo es
                // el unico que puede leer esa respuesta: se colgaria esperandose a si mismo
                avisar_nueva_memoria();
                break;
            case MEMORIA_CORRUPTA:
                finalizar_scheduler("Memoria corrupta");
                break;
            case FIN_COMPACTACION:
                log_info(logger, "## Fin de compactación");
                break;
            default:
                // No es un aviso: es la respuesta al unico pedido pendiente (mutex_km lo garantiza)
                respuesta_km_pendiente = paquete;
                sem_post(&sem_respuesta_km); // avisa a enviar_y_esperar_km que ya puede leer la casilla
                continue; // el paquete lo libera quien lo consume de la casilla, no acá
        }

        eliminar_paquete(paquete);
    }

    return NULL;
}

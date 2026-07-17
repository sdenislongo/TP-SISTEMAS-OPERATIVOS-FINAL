#ifndef ATENCION_KM_H
#define ATENCION_KM_H

#include "utils/utils.h"

// Mutex que serializa los pedidos hacia KM (solo un pedido en vuelo a la vez)
extern pthread_mutex_t mutex_km;

void iniciar_hilo_atencion_km(void);

t_paquete* enviar_y_esperar_km(t_paquete* paquete);
t_paquete* enviar_cpus_desalojadas_y_esperar(t_paquete* paquete);

#endif

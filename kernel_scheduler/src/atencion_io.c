#include "atencion_io.h"

#include "schedulerMain.h"
#include "procesos.h"

void atender_IO(uint32_t id_io, int socket_cliente){
    t_paquete* tipo_io = recibir_paquete(socket_cliente); 

    void* stream = tipo_io->buffer->stream;
    tipo_de_io tipo;
    memcpy(&tipo, stream, sizeof(tipo_de_io));
    eliminar_paquete(tipo_io);

    switch (tipo)
    {
    case IO_STDIN:{
        /* code */
        break;
    }
        
    case IO_STDOUT:{
        /* code */
        break;
    }
    case IO_SLEEP:{
        /* code */
        break;
    }
    default:{
        log_error(logger, "La IO %s no pertenece a ningun tipo de IO o no llego bien el paquete", id_io);
        break;
    }
    }
}
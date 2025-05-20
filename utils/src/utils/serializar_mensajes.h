#ifndef SERIALIZAR_MENSAJES_H
#define SERIALIZAR_MENSAJES_H

#include "../../kernel/src/procesos.h"
#include "structs_hs.h"
#include <string.h>

#include <sys/socket.h>

typedef struct{
    uint32_t size;
    void *stream;
} t_buffer;

typedef struct{
    uint8_t codigo_operacion;
    t_buffer *buffer;
} t_package;

t_buffer* buffer_vacio();
void agregar_a_buffer(t_buffer*, void*, uint32_t);
void quitar_de_buffer(t_buffer*, void*, uint32_t);
void eliminar_buffer(t_buffer*);

t_package* crear_paquete(uint8_t, t_buffer*);
void agregar_a_paquete(t_package*, void*, uint32_t);
void enviar_paquete(t_package*, int);
t_package* recibir_paquete(int); // CHECK
t_list* deserealizar_paquete(t_package*);
void eliminar_paquete(t_package*);

#endif /* SERIALIZAR_MENSAJES_H_ */
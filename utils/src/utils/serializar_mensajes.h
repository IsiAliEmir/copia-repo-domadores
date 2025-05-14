#ifndef SERIALIZAR_MENSAJES_H
#define SERIALIZAR_MENSAJES_H

#include "../../kernel/src/procesos.h"
#include "structsHS.h"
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

typedef enum{
    CREAR_PROCESO,
    SUCCESS,
    MAX_SIZE_ERROR,
    SIZE_ERROR
    //PATH_ERROR
} op_code;

t_pcb* buscar_proceso_por_pid(uint32_t);

t_package* recibir_paquete(int);


void agregar_a_buffer(t_buffer*, void*, uint32_t);
void quitar_de_buffer(t_buffer*, void*, uint32_t);

t_list* deserealizar_paquete(t_package*);

t_buffer* buffer_vacio();

t_package* crear_paquete(uint8_t, t_buffer*);

void agregar_a_paquete(t_package*, void*, uint32_t);

op_code pedir_crear_proceso_en_memoria(t_pcb*, int);

char* obtener_codigo_operacion(op_code);

void eliminar_paquete(t_package*);

void eliminar_buffer(t_buffer*);


void enviar_paquete(t_package*, int);



#endif /* SERIALIZAR_MENSAJES_H_ */
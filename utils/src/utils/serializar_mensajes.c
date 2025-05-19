#include "serializar_mensajes.h"

/*-------Funciones BUFFER-------*/
t_buffer* buffer_vacio(){
    t_buffer* buffer = (t_buffer*)malloc(sizeof(t_buffer));
    buffer->size = 0;
    buffer->stream = NULL;
    return buffer;
}

void agregar_a_buffer(t_buffer* buffer, void* src, uint32_t size){
    buffer->stream = realloc(buffer->stream, buffer->size + size);
    memcpy(buffer->stream + buffer->size, src, size);
    buffer->size += size;
}

void quitar_de_buffer(t_buffer* buffer, void* dest, uint32_t size){
    memcpy(dest, buffer->stream, size);
    buffer->size -= size;
    memmove(buffer->stream, buffer->stream + size, buffer->size);
    buffer->stream = realloc(buffer->stream, buffer->size);
}

void eliminar_buffer(t_buffer* buffer){
    free(buffer->stream);
    free(buffer);
}

/*-------Funciones PAQUETE-------*/
//Crea paquete y le pone el code de operacion
t_package* crear_paquete(uint8_t codigo_operacion, t_buffer* buffer){
	t_package* paquete = (t_package*)malloc(sizeof(t_package));

	paquete->codigo_operacion = codigo_operacion;
	paquete->buffer = buffer;

	return paquete;
}

//Sumas un elemento y su tamanio
void agregar_a_paquete(t_package* paquete, void* dato, uint32_t tamanio){
	agregar_a_buffer(paquete->buffer, &tamanio, sizeof(uint32_t));
	agregar_a_buffer(paquete->buffer, dato, tamanio);
}
//Nota: Info para des-serializar:
//1- el tamanio del dato
//2- el dato propiamente dicho

//#include <sys/socket.h> tiene MSG_NOSIGNAL. -CHECK-
void enviar_paquete(t_package *paquete, int socket_conexion) {
	//t_buffer *a_enviar = serializar_paquete(paquete);

	//send(socket_conexion, a_enviar->stream, a_enviar->size, 0);

    void *a_enviar = malloc(paquete->buffer->size + sizeof(uint32_t) + sizeof(uint8_t));
    int offset = 0;
    memcpy(a_enviar + offset, &(paquete->codigo_operacion), sizeof(uint8_t));
    offset += sizeof(uint8_t);
    memcpy(a_enviar + offset, &(paquete->buffer->size), sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(a_enviar + offset, paquete->buffer->stream, paquete->buffer->size);

    if (send(socket_conexion, a_enviar, paquete->buffer->size + sizeof(uint32_t) + sizeof(uint8_t), MSG_NOSIGNAL) == -1)
    {
        printf("Error al enviar el paquete"); //Era logger, printf momentaneamente
        free(a_enviar);
        return;
    }
    free(a_enviar);
    return;

}

//Usado por ejemplo en kernel funcion pedir_crear_proceso_en_memoria()
t_package* recibir_paquete(int socket_cliente){
    t_package* paquete = malloc(sizeof(t_package));
    paquete->buffer = malloc(sizeof(t_buffer));

    //Recibo codigo de operacion
    recv(socket_cliente, &(paquete->codigo_operacion), sizeof(uint8_t), 0);
    // log_debug(logger, "Recibido codigo de operacion: %d", paquete->codigo_operacion);

    //Recibo buffer.
    //1- su tamanio
    recv(socket_cliente, &(paquete->buffer->size), sizeof(uint32_t), 0);
    paquete->buffer->stream = malloc(paquete->buffer->size);
    if (paquete->buffer->size > 0)
        //2- el contenido
        recv(socket_cliente, paquete->buffer->stream, paquete->buffer->size, 0);

    return paquete;
}

//Funcion para des-serializar paquete. Retorna una lista donde cada nodo ya fue reservado con su respectivo tamanio de memoria y que contiene al dato de valor
t_list* deserealizar_paquete(t_package* paquete){
	t_list* lista = list_create();
	t_buffer* buffer = paquete->buffer;

	while(buffer->size > 0){
		uint32_t tamanio;
		quitar_de_buffer(buffer, &tamanio, sizeof(uint32_t));
		void *dato = malloc(tamanio);
		quitar_de_buffer(buffer, dato, tamanio);
		list_add(lista, dato);
	}

	return lista;
}

void eliminar_paquete(t_package* paquete){
	eliminar_buffer(paquete->buffer);
	free(paquete);
}


//NOTA: Check last enviar_paquete
//NOTA: Check last eliminar_paquete
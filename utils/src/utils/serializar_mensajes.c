#include "serializar_mensajes.h"

/*
t_pcb* buscar_proceso_por_pid(uint32_t pid){
    t_pcb *proceso_buscado = NULL;
    for (int i = 0; i < list_size(procesos_existentes_en_sistema); i++){
        proceso_buscado = (t_pcb*)list_get(procesos_existentes_en_sistema, i); //casteo a pcb porque devuelve un void*. Uno a uno obtengo con list_get. Aquel que su pid coincida con el pid buscado, lo retorno
        if (proceso_buscado != NULL && proceso_buscado->pid == pid){
            return proceso_buscado;
        }
    }
    return NULL;
}
//Rompe momentaneamente por procesos_existentes_en_sistema. Esta en ../../kernel/src/procesos.h y no la encuentra al estar en utils. por makefile
//Corregible acomodando funciones genericas en utils y propias a kernel en la carpeta /kernel
*/

t_package* recibir_paquete(int socket_cliente){
    //Caso handshake failure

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

	return lista; //Retorna una lista donde cada nodo ya fue reservado con su respectivo tamanio de memoria y que contiene al dato de valor
}

//Podria hacer una funcion que solo sea des-serializar codigo de operacion para distinguir en el handshake de memoria si es cpu o kernel







t_buffer* buffer_vacio(){
    t_buffer* buffer = (t_buffer*)malloc(sizeof(t_buffer));
    buffer->size = 0;
    buffer->stream = NULL;
    return buffer;
}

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



//Envio un proceso serializado con pid, ruta de archivo y tamanio a memoria. Memoria me responde en el return si puede crear el proceso o no
op_code pedir_crear_proceso_en_memoria(t_pcb* proceso_a_crear, int socket_memoria){
    //t_pcb* proceso = buscar_proceso_por_pid(proceso_a_crear->pid);
    //comente esta linea de arriba por la funcion buscar_proceso_por_id() estaba rompiendo momentaneamente
    //reemplaze proceso por proceso_a_crear

    //t_package* paquete_envio = crear_paquete(CREAR_PROCESO, buffer_vacio());
    t_package* paquete_envio = crear_paquete(CREAR_PROCESO, buffer_vacio()); //Memoria sabra que hacer con el codigo de operacion HSKERNEL. Esto le permite distinguir una solicitud de kernel y de cpu

    agregar_a_paquete(paquete_envio, &(proceso_a_crear->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete_envio, &(proceso_a_crear->tamanio), sizeof(uint32_t));
    agregar_a_paquete(paquete_envio, proceso_a_crear->pc, string_length(proceso_a_crear->pc) + 1);
    enviar_paquete(paquete_envio, socket_memoria);

    eliminar_paquete(paquete_envio);

    t_package* paquete_respuesta = recibir_paquete(socket_memoria);
    op_code codigo_operacion = paquete_respuesta->codigo_operacion;

    eliminar_paquete(paquete_respuesta);
    return codigo_operacion;
}

//Kernel envia en un send()
//TAMANIO PID
//PID
//TAMANIO RUTA
//RUTA DEL ARCHIVO
//TAMANIO DE TAMANIO
//TAMANIO

//Todo esto antes de crear un proceso nuevo en new?

//Funcion para logs. Devuelve el codigo de operacion en string
char* obtener_codigo_operacion(op_code codigo_operacion){
    char *cod_op;
    switch (codigo_operacion){
        case CREAR_PROCESO:
            cod_op = "CREAR_PROCESO";
            break;
        //case FIN_PROCESO:
        //    cod_op = "FIN_PROCESO";
        //    break;
        default:
            break;
    }
    return cod_op;
}


void eliminar_paquete(t_package* paquete){
	eliminar_buffer(paquete->buffer);
	free(paquete);
}

void eliminar_buffer(t_buffer* buffer){
    free(buffer->stream);
    free(buffer);
}


//Check last
//#include <sys/socket.h>
//tiene MSG_NOSIGNAL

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

#include "servidor.h"
#include "logger.h" //12-05 Modificacion de log <- Mauri. Hacer en todos los demas, quitando los parametros

//t_log* logger; // ??

int iniciar_servidor(char* puerto, t_log* logger)
{
	struct addrinfo hints, *server_info;
	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	if(getaddrinfo(NULL, puerto, &hints, &server_info) != 0)
	{
		log_error(logger, "Error. Fallo la funcion getaddrinfo (%s).", strerror(errno));
        return -1;
	}
	int fd_escucha = socket(server_info->ai_family,
                    		server_info->ai_socktype,
                        	server_info->ai_protocol);
	if(fd_escucha == -1)
    {
        log_error(logger, "Error. No se pudo crear el socket (%s).", strerror(errno));
		freeaddrinfo(server_info);
        return -1;
    }
	if(bind(fd_escucha, server_info->ai_addr, server_info->ai_addrlen) == -1)
	{
        log_error(logger, "Error. No se pudo asociar la direccion al socket (%s).", strerror(errno));
        freeaddrinfo(server_info);
		close(fd_escucha);
        return -1;
    }
	if(listen(fd_escucha, SOMAXCONN) == -1)
	{
        log_error(logger, "Error. No se puede escuchar en el puerto ingresado (%s).", strerror(errno));
        freeaddrinfo(server_info);
		close(fd_escucha);
        return -1;
    }
	log_info(logger, "Servidor escuchando en %s, socket %d.", puerto, fd_escucha);
	freeaddrinfo(server_info);
	return fd_escucha;
}

int esperar_cliente(int fd_escucha, t_log* logger){
	int fd_conexion = accept(fd_escucha, NULL, NULL);
	if(fd_conexion == -1)
	{
		log_error(logger, "Error. No se pudo conectar con el cliente.");
		return -1;
	}
	log_info(logger, "Se conecto un cliente por el socket %d.", fd_conexion);
	return fd_conexion;
}

/*Funciones provisionales para recibir mensajes y comprobar la conexion*/

int recibir_operacion(int socket_cliente){
	int cod_op;
	if(recv(socket_cliente, &cod_op, sizeof(int), MSG_WAITALL) > 0)
		return cod_op;
	else
	{	
		close(socket_cliente);
		return -1;
	}
}

void* recibir_buffer(int* size, int socket_cliente){
	void * buffer;

	recv(socket_cliente, size, sizeof(int), MSG_WAITALL);
	buffer = malloc(*size);
	recv(socket_cliente, buffer, *size, MSG_WAITALL);

	return buffer;
}

void recibir_mensaje(int socket_cliente, t_log* logger){
	int size;
	char* buffer = recibir_buffer(&size, socket_cliente);
	log_info(logger, "Me llego el mensaje %s", buffer);
	free(buffer);
}

t_list* recibir_paquete(int socket_cliente)
{
	int size;
	int desplazamiento = 0;
	void * buffer;
	t_list* valores = list_create();
	int tamanio;

	buffer = recibir_buffer(&size, socket_cliente);
	while(desplazamiento < size)
	{
		memcpy(&tamanio, buffer + desplazamiento, sizeof(int));
		desplazamiento+=sizeof(int);
		char* valor = malloc(tamanio);
		memcpy(valor, buffer+desplazamiento, tamanio);
		desplazamiento+=tamanio;
		list_add(valores, valor);
	}
	free(buffer);
	return valores;
}

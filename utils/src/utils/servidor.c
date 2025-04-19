#include "servidor.h"

t_log* logger;

int iniciar_servidor(char* puerto, t_log* logger){
    int err;

	struct addrinfo hints, *server_info;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	err = getaddrinfo(NULL, puerto, &hints, &server_info);

	int fd_escucha = socket(server_info->ai_family,
                        server_info->ai_socktype,
                        server_info->ai_protocol);

	err = bind(fd_escucha, server_info->ai_addr, server_info->ai_addrlen);

	err = listen(fd_escucha, SOMAXCONN);
	log_info(logger, "Servidor escuchando en %s, socket %d.", puerto, fd_escucha);

	/*err = */
	freeaddrinfo(server_info);

	log_trace(logger, "Listo para escuchar a mi cliente");

	return fd_escucha;
}


int esperar_cliente(int fd_escucha, t_log* logger){
	log_info(logger, "Esperando solicitudes de conexion...");
	int fd_conexion = accept(fd_escucha, NULL, NULL);
	if(fd_conexion == -1)
	{
		log_error(logger, "Error. No se pudo conectar con el cliente.");
		return -1;
	}
	log_info(logger, "Se conecto un cliente por el socket %d!", fd_conexion);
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

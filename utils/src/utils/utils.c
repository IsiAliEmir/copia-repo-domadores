#include "utils.h"

int crear_conexion(char *ip, char* puerto, t_log* logger)
{
    struct addrinfo hints, *server_info;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    if(getaddrinfo(ip, puerto, &hints, &server_info) != 0)
	{
		log_error(logger, "Error. Fallo la funcion getaddrinfo (%s).", strerror(errno));
        return -1;
    }
    int fd_conexion = socket(server_info->ai_family,
                        	server_info->ai_socktype,
                            server_info->ai_protocol);
    if(fd_conexion == -1)
    {
        log_error(logger, "Error. No se pudo crear el socket (%s).", strerror(errno));
		freeaddrinfo(server_info);
        return -1;
    }
	if(connect(fd_conexion, server_info->ai_addr, server_info->ai_addrlen) == -1)
	{
        log_error(logger, "Error. No se pudo conectar al servidor (%s).", strerror(errno));
        freeaddrinfo(server_info);
		close(fd_conexion);
        return -1;
    }
	log_info(logger, "Conectado a %s:%s.", ip, puerto);
 	freeaddrinfo(server_info);
 	return fd_conexion;
}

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

	setsockopt(fd_escucha, SOL_SOCKET, SO_REUSEPORT, &(int){1}, sizeof(int));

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
	log_info(logger, "Servidor escuchando en %s.", puerto);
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
	log_trace(logger, "Se conecto un cliente por el socket %d.", fd_conexion);
	return fd_conexion;
}

void enviar_saludo(int fd_socket, t_log* logger)
{
    int buffer = HANDSHAKE;
	int resultado;
	if(send(fd_socket, &buffer, sizeof(int), 0) == -1)
    {
        log_error(logger, "Error. No se pudo enviar el saludo (%s).", strerror(errno));
        return;
    }
    log_info(logger, "Esperando respuesta del servidor...");
	if(recv(fd_socket, &resultado, sizeof(int), MSG_WAITALL) == -1)
    {
        log_error(logger, "Error. No se pudo recibir la respuesta (%s).", strerror(errno));
        return;
    }
	if(resultado != 1)
    {   log_error(logger, "Error en el handshake (los protocolos no coinciden).");
        return;
    }
	log_info(logger, "Handshake exitoso.");
}

void esperar_saludo(int fd_conexion, t_log* logger)
{
	int buffer;
	int resultado; // OK es 1, error es 0.
	log_info(logger, "Esperando saludo del cliente...");
	if(recv(fd_conexion, &buffer, sizeof(int), MSG_WAITALL) == -1)
    {
        log_error(logger, "Error. No se pudo recibir el saludo (%s).", strerror(errno));
        return;
    }
	resultado = (buffer == HANDSHAKE) ? 1 : 0;
	if(send(fd_conexion, &resultado, sizeof(int), 0) == -1)
	{
        log_error(logger, "Error. No se pudo enviar la respuesta (%s).", strerror(errno));
        return;
    }
	log_info(logger, "Handshake exitoso.");
}
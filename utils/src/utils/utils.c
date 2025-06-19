#include "utils.h"

// ---------------------------------------------------------------------------------------------------------------------------
// ------------------------------------------ COMUNICACION CLIENTE -> SERVIDOR -----------------------------------------------
// ---------------------------------------------------------------------------------------------------------------------------

int crear_conexion(char *ip, char* puerto, t_log* logger)
{
    struct addrinfo hints, *server_info;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    if(getaddrinfo(ip, puerto, &hints, &server_info) != 0)
	{
		log_error(logger, "Error de getaddrinfo() (%s).", strerror(errno));
        return -1;
    }
    int fd_conexion = socket(server_info->ai_family,
                        	server_info->ai_socktype,
                            server_info->ai_protocol);
    if(fd_conexion == -1)
    {
        log_error(logger, "Error de socket() (%s).", strerror(errno));
		freeaddrinfo(server_info);
        return -1;
    }
	if(connect(fd_conexion, server_info->ai_addr, server_info->ai_addrlen) == -1)
	{
        log_error(logger, "Error de connect() (%s).", strerror(errno));
        freeaddrinfo(server_info);
		close(fd_conexion);
        return -1;
    }
	log_info(logger, "Conectado a %s:%s.", ip, puerto);
 	freeaddrinfo(server_info);
 	return fd_conexion;
}

int enviar_saludo(int fd_socket, t_log* logger)
{
    int buffer = HANDSHAKE;
	int resultado;
	if(send(fd_socket, &buffer, sizeof(int), 0) == -1)
    {
        log_error(logger, "Error de send() (%s).", strerror(errno));
        return -1;
    }
    // log_info(logger, "Esperando respuesta del servidor...");
	if(recv(fd_socket, &resultado, sizeof(int), MSG_WAITALL) == -1)
    {
        log_error(logger, "Error de recv() (%s).", strerror(errno));
        return -1;
    }
	if(resultado != 1)
    {   log_error(logger, "Error en el handshake (los protocolos no coinciden).");
        return -1;
    }
	// log_info(logger, "Handshake exitoso.");
	return 0;
}
// ---------------------------------------------------------------------------------------------------------------------------
// ------------------------------------------ COMUNICACION SERVIDOR -> CLIENTE -----------------------------------------------
// ---------------------------------------------------------------------------------------------------------------------------

int iniciar_servidor(char* puerto, t_log* logger)
{
	struct addrinfo hints, *server_info;
	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	if(getaddrinfo(NULL, puerto, &hints, &server_info) != 0)
	{
		log_error(logger, "Error de getaddrinfo() (%s).", strerror(errno));
        return -1;
	}
	int fd_escucha = socket(server_info->ai_family,
                    		server_info->ai_socktype,
                        	server_info->ai_protocol);
	if(fd_escucha == -1)
    {
        log_error(logger, "Error de socket() (%s).", strerror(errno));
		freeaddrinfo(server_info);
        return -1;
    }
	setsockopt(fd_escucha, SOL_SOCKET, SO_REUSEPORT, &(int){1}, sizeof(int));

	if(bind(fd_escucha, server_info->ai_addr, server_info->ai_addrlen) == -1)
	{
        log_error(logger, "Error de bind() (%s).", strerror(errno));
        freeaddrinfo(server_info);
		close(fd_escucha);
        return -1;
    }
	if(listen(fd_escucha, SOMAXCONN) == -1)
	{
        log_error(logger, "Error de listen() (%s).", strerror(errno));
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
		log_error(logger, "Error de accept() (%s).", strerror(errno));
		return -1;
	}
	log_trace(logger, "Se conecto un cliente por el socket %d.", fd_conexion);
	return fd_conexion;
}

int esperar_saludo(int fd_conexion, t_log* logger)
{
	int buffer;
	int resultado; // OK es 1, error es 0.
	// log_info(logger, "Esperando saludo del cliente...");
	if(recv(fd_conexion, &buffer, sizeof(int), MSG_WAITALL) == -1)
    {
        log_error(logger, "Error de recv() (%s).", strerror(errno));
        return -1;
    }
	resultado = (buffer == HANDSHAKE) ? 1 : 0;
	if(send(fd_conexion, &resultado, sizeof(int), 0) == -1)
	{
        log_error(logger, "Error de send() (%s).", strerror(errno));
        return -1;
    }
	// log_info(logger, "Handshake exitoso.");
	return 0;
}

// ---------------------------------------------------------------------------------------------------------------------------
// -------------------------------------------INICIALIZACION DE VARIABLES GLOBALES--------------------------------------------
// ---------------------------------------------------------------------------------------------------------------------------

int inicializar_listas(t_list** vector_listas[], int tam, t_log* logger)
{
	for(int i=0; i<tam; i++)
		if((*vector_listas[i] = list_create()) == NULL)
		{
			log_error(logger, "Error al intentar inicializar las listas.");
			return -1;
		}
	// log_debug(logger, "Las listas fueron inicializadas correctamente.");
	return 0;
}

int inicializar_mutexes(pthread_mutex_t* vector_mutexes[], int tam, t_log* logger)
{
	for(int i=0; i<tam; i++)
	{
		int res_pthread_mutex_init = pthread_mutex_init(vector_mutexes[i], NULL);
		if(res_pthread_mutex_init != 0)
		{
			log_error(logger, "Error de pthread_mutex_init() (%s).", strerror(res_pthread_mutex_init));
        	return -1;
		}
	}
	// log_debug(logger, "Los mutexes fueron inicializados correctamente.");
	return 0;
}

int inicializar_semaforos(sem_t* vector_semaforos[], int tam, t_log* logger)
{
	for(int i=0; i<tam; i++)
		if(sem_init(vector_semaforos[i], 0, 0) != 0)
		{
			log_error(logger, "Error de sem_init() (%s).", strerror(errno));
        	return -1;
		}
	// log_debug(logger, "Los semaforos fueron inicializados correctamente.");
	return 0;
}

// ---------------------------------------------------------------------------------------------------------------------------
// ------------------------------------------ DESTRUCCION DE VARIABLES GLOBALES ----------------------------------------------
// ---------------------------------------------------------------------------------------------------------------------------

int joinear_hilos(pthread_t* vector_hilos[], int tam, t_log* logger)
{
	for(int i=0; i<tam; i++)
	{
		int res_join = pthread_join(*vector_hilos[i], NULL);
		if(res_join != 0)
		{
			log_error(logger, "Error de pthread_join() (%s).", strerror(res_join));
			return -1;
		}
	}
	return 0;
}

int destruir_semaforos(sem_t* vector_semaforos[], int tam, t_log* logger)
{
	for(int i=0; i<tam; i++)
		if(sem_destroy(vector_semaforos[i]) != 0)
		{
			log_error(logger, "Error de sem_destroy() (%s).", strerror(errno));
			return -1;
		}
	return 0;	
}

int destruir_mutexes(pthread_mutex_t* vector_mutexes[], int tam, t_log* logger)
{
	for(int i=0; i<tam; i++)
	{
		int res_pthread_mutex_destroy = pthread_mutex_destroy(vector_mutexes[i]);
		if(res_pthread_mutex_destroy != 0)
		{
			log_error(logger, "Error de pthread_mutex_destroy() (%s).", strerror(res_pthread_mutex_destroy));
			return -1;
		}
	}
	return 0;
}

void cerrar_socket(int fd_socket, t_log* logger)
{
	if(fd_socket != -1)
		if(close(fd_socket) == -1)
			log_error(logger, "Error de close() (%s).", strerror(errno));
}
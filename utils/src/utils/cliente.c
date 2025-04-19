#include <utils/cliente.h>

int crear_conexion(char *ip, char* puerto, t_log* logger)
{
    struct addrinfo hints, *server_info;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    if(getaddrinfo(ip, puerto, &hints, &server_info) != 0)
	{
        log_error(logger, "Error. Fallo la funcion getaddrinfo().\n"); // podria usarse gai_strerror().
        abort();
    }
    int fd_conexion = socket(server_info->ai_family,
                            server_info->ai_socktype,
                            server_info->ai_protocol);
    if(fd_conexion == -1)
    {
        log_error(logger, "Error. No se pudo crear el socket.\n");
        abort();
    }
	if (connect(fd_conexion, server_info->ai_addr, server_info->ai_addrlen) == -1)
	{
        log_error(logger, "Error. No se pudo conectar al servidor.\n");
        close(fd_conexion);
        freeaddrinfo(server_info);
        return -1;
    }
 	freeaddrinfo(server_info);
 	return fd_conexion;
}

/*Funciones provisionales para enviar mensajes y comprobar la conexion*/

void* serializar_paquete(t_paquete* paquete, int bytes){
	void * magic = malloc(bytes);
	int desplazamiento = 0;

	memcpy(magic + desplazamiento, &(paquete->codigo_operacion), sizeof(int));
	desplazamiento+= sizeof(int);
	memcpy(magic + desplazamiento, &(paquete->buffer->size), sizeof(int));
	desplazamiento+= sizeof(int);
	memcpy(magic + desplazamiento, paquete->buffer->stream, paquete->buffer->size);
	desplazamiento+= paquete->buffer->size;

	return magic;
}


void eliminar_paquete(t_paquete* paquete){
	free(paquete->buffer->stream);
	free(paquete->buffer);
	free(paquete);
}


void enviar_mensaje(char* mensaje, int socket_cliente){
 	t_paquete* paquete = malloc(sizeof(t_paquete));
 
 	paquete->codigo_operacion = MENSAJE;
 	paquete->buffer = malloc(sizeof(t_buffer));
 	paquete->buffer->size = strlen(mensaje) + 1;
 	paquete->buffer->stream = malloc(paquete->buffer->size);
 	memcpy(paquete->buffer->stream, mensaje, paquete->buffer->size);
 
 	int bytes = paquete->buffer->size + 2*sizeof(int);
 
 	void* a_enviar = serializar_paquete(paquete, bytes);
 
 	send(socket_cliente, a_enviar, bytes, 0);
 
 	free(a_enviar);
 	eliminar_paquete(paquete);
 }


// t_config* iniciar_config(char* path){
//     t_config * nuevo_config = config_create(path);
//     if(nuevo_config == NULL){
//         perror("Error al intentar cargar el config.");
//         exit(EXIT_FAILURE);
//     }

//     return nuevo_config;

// }




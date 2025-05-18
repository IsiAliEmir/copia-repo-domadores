#include "utils.h"

t_log* logger_io = NULL;
t_config* config_io = NULL;
char* ip_kernel = NULL;
char* puerto_kernel = NULL;
char* log_level = NULL;
int fd_conexion = -1;

void crear_logger_io()
{
    if((logger_io = log_create("io.log", "IO", true, LOG_LEVEL_TRACE)) == NULL)
    {
        printf("Error. No se pudo crear el logger.");
        exit(EXIT_FAILURE);
    }
}

void crear_config_io()
{
    if((config_io = config_create("./io.config")) == NULL) // ejecutar desde /src.
    {
        log_error(logger_io, "Error. No se pudo crear el config.");
        log_destroy(logger_io);
        exit(EXIT_FAILURE);
    }
}

void extraer_parametros_io()
{
    ip_kernel = config_get_string_value(config_io, "IP_KERNEL");
    puerto_kernel = config_get_string_value(config_io, "PUERTO_KERNEL");
    log_level = config_get_string_value(config_io, "LOG_LEVEL");
}

void iniciar_programa(int argc)
{
    crear_logger_io();
    crear_config_io();
    extraer_parametros_io();
    if (argc != 2)
    {
        log_error(logger_io, "Error. Debe ingresarse un nombre de dispositivo de IO como parametro de entrada.");
        finalizar_programa(EXIT_FAILURE);
    }
}

void finalizar_programa(int status)
{
    log_info(logger_io, "Fin del programa.");
    cerrar_socket(fd_conexion);
    config_destroy(config_io);
    log_destroy(logger_io);
    exit(status);
}

void cerrar_socket(int fd_socket)
{
	if(fd_socket != -1)
		if(close(fd_socket) == -1)
			log_error(logger_io, "Error. No se pudo cerrar el socket (%s).", strerror(errno)); // OJO que usa un logger global.
}

void enviar_identificacion(char* id)
{
    int bytes_enviados = -1;
    
    bytes_enviados = send(fd_conexion, id, strlen(id)+1, 0);
    if(bytes_enviados == -1)
    {
        log_error(logger_io, "Error. No se pudo enviar el nombre del dispositivo (%s).", strerror(errno));
        finalizar_programa(EXIT_FAILURE);
    }
    log_debug(logger_io, "Se enviaron %d bytes.", bytes_enviados);
}

void esperar_peticiones()
{
    while(true) // loop de recibir, dormir y avisar.
    {
        log_info(logger_io, "Esperando peticiones...");
        int pid, tiempo;
        esperar_PID(&pid);
        esperar_tiempo(&tiempo);

        log_info(logger_io, "PID: %d - Inicio de IO - Tiempo: %d.", pid, tiempo);
        usleep(tiempo); // en microsegundos.
        log_info(logger_io, "PID: %d - Fin de IO.", pid);

        enviar_aviso_fin_de_IO();
    }
}

void esperar_PID(int* buffer_pid)
{
    int bytes_recibidos = -1;

    bytes_recibidos = recv(fd_conexion, buffer_pid, sizeof(int), 0);
    if(bytes_recibidos == -1)
    {
        log_error(logger_io, "Error. No se pudo recibir el PID (%s).", strerror(errno));
        finalizar_programa(EXIT_FAILURE);
    }
    if(bytes_recibidos == 0) 
    {
        log_error(logger_io, "Error. El remitente cerro la conexion.");
        finalizar_programa(EXIT_FAILURE);
    }
    log_debug(logger_io, "Se recibieron %d bytes.", bytes_recibidos);
}

void esperar_tiempo(int* buffer_tiempo)
{
    int bytes_recibidos = -1;

    bytes_recibidos = recv(fd_conexion, buffer_tiempo, sizeof(int), 0);
    if(bytes_recibidos == -1)
    {
        log_error(logger_io, "Error. No se pudo recibir el tiempo de IO (%s).", strerror(errno));
        finalizar_programa(EXIT_FAILURE);
    }
    if(bytes_recibidos == 0) 
    {
        log_error(logger_io, "Error. El remitente cerro la conexion.");
        finalizar_programa(EXIT_FAILURE);
    }
    log_debug(logger_io, "Se recibieron %d bytes.", bytes_recibidos);
}

void enviar_aviso_fin_de_IO()
{
    int bytes_enviados = -1;
    int buffer_mensaje = 1; // deberia ser un define o enum.

    bytes_enviados = send(fd_conexion, &buffer_mensaje, sizeof(int), 0);
    if(bytes_enviados == -1)
    {
        log_error(logger_io, "Error. No se pudo enviar el mensaje (%s).", strerror(errno));
        finalizar_programa(EXIT_FAILURE);
    }
    log_debug(logger_io, "Se enviaron %d bytes.", bytes_enviados);
}

void enviar_aviso_desconexion()
{
    int bytes_enviados = -1;
    int buffer_mensaje = 0; // deberia ser un define o enum.

    bytes_enviados = send(fd_conexion, &buffer_mensaje, sizeof(int), 0);
    if(bytes_enviados == -1)
    {
        log_error(logger_io, "Error. No se pudo enviar el mensaje (%s).", strerror(errno));
        finalizar_programa(EXIT_FAILURE);
    }
    log_debug(logger_io, "Se enviaron %d bytes.", bytes_enviados);
}

void enviar_mensaje_kernel(t_opcode opcode)
{
    switch(opcode)
    {
        case SALUDO:
            // enviar_paquete()
            break;
        case ID:
            // enviar_paquete()
            break;
        case FIN_DE_IO:
            // enviar_paquete()
            break;
        case DESCONEXION:
            // enviar_paquete()
            break;
        default:
            log_error(logger_io, "Error. Codigo de operacion invalido.");
    }
}

void enviar_saludo(int fd_socket, t_log* logger) // mandarla a un utils general.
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
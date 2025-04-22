#include <utils/cliente.h>

// -------------------------------------------------------
// Variables globales y prototipos de funciones (io_utils.h)
// -------------------------------------------------------

t_log* logger_io;
t_config* config_io;
char* ip_kernel;
char* puerto_kernel;
char* log_level;

void crear_logger_io(void);
void crear_config_io(void);
void extraer_parametros_io(void);
void enviar_saludo(int, t_log*);

// -------------------------------------------------------
// Programa principal (io_main.c)
// -------------------------------------------------------

int main(int argc, char* argv[])
{
    crear_logger_io();
    crear_config_io();
    extraer_parametros_io();
    log_info(logger_io, "Inicio de IO.");
    log_info(logger_io, "Inicio de conexion con Kernel.");
    int fd_conexion_kernel = crear_conexion(ip_kernel, puerto_kernel, logger_io); // llama a getaddrinfo(), socket() y connect().
    if(fd_conexion_kernel != -1)
    {
        log_info(logger_io, "Conexion exitosa.");
        log_info(logger_io, "Inicio de handshake.");
        enviar_saludo(fd_conexion_kernel, logger_io); // llama a send() y recv().
    }
    log_info(logger_io, "Fin de IO.");
    log_destroy(logger_io);
    config_destroy(config_io);
    close(fd_conexion_kernel);
    return 0;
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (io_utils.c)
// -------------------------------------------------------

void crear_logger_io() // se puede generalizar.
{
    if((logger_io = log_create("io.log", "IO", true, LOG_LEVEL_TRACE)) == NULL)
    {
        printf("Error. No se pudo crear el logger.\n"); // es el unico printf. Luego siempre usamos logs.
        abort();
    }
}

void crear_config_io() // se puede generalizar.
{
    if((config_io = config_create("../io.config")) == NULL) // ejecutar desde /bin y en Bash.
    {
        log_error(logger_io, "Error. No se pudo crear el config.\n");
        abort();
    }
}

void extraer_parametros_io()
{
    ip_kernel = config_get_string_value(config_io, "IP_KERNEL");
    puerto_kernel = config_get_string_value(config_io, "PUERTO_KERNEL");
    log_level = config_get_string_value(config_io, "LOG_LEVEL");
}

void enviar_saludo(int fd_conexion, t_log* logger) // se puede dejar en /utils/cliente.c y /utils/cliente.h
{
    int handshake = 777;
	int result;
	if(send(fd_conexion, &handshake, sizeof(int), 0) == -1)
    {
        log_error(logger, "Error. No se pudo enviar el saludo (%s).", strerror(errno));
        return;
    }
    log_info(logger, "Esperando respuesta del servidor...");
	if(recv(fd_conexion, &result, sizeof(int), MSG_WAITALL) == -1)
    {
        log_error(logger, "Error. No se pudo recibir la respuesta (%s).", strerror(errno));
        return;
    }
	if(result == 1)
		log_info(logger, "Handshake exitoso.");
	else
		log_error(logger, "Error en el handshake (lo recibido y lo enviado no coinciden).");
}
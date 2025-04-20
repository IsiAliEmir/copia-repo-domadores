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
void saludar_a_servidor(int, t_log*);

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
    int fd_conexion_kernel = crear_conexion(ip_kernel, puerto_kernel, logger_io); // esto hace socket() y connect().
    saludar_a_servidor(fd_conexion_kernel, logger_io); // esto hace el send() y recv() del handshake.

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
    if((logger_io = log_create("io.log", "IO", true, LOG_LEVEL_INFO)) == NULL)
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

void saludar_a_servidor(int fd_conexion, t_log* logger) // se puede dejar generica en /utils/cliente.c
{
    if (fd_conexion == -1)
    {
        log_error(logger, "Error. No se pudo realizar el handshake.");
        return;
    }
    int handshake = 777;
	int result;

    log_info(logger, "Inicio de handshake.");
	send(fd_conexion, &handshake, sizeof(int), 0);
    log_info(logger, "Esperando respuesta del servidor...");
	recv(fd_conexion, &result, sizeof(int), MSG_WAITALL);
    
	if(result == 1)
		log_info(logger, "El handshake fue exitoso.");
	else
		log_error(logger, "Error en el handshake.");
}
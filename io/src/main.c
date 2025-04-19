#include <utils/cliente.h>

// -------------------------------------------------------
// Variables globales y prototipos de funciones (io_utils.h)
// -------------------------------------------------------

t_log* logger_io;
t_config* config_io;
char* ip_kernel;
char* puerto_kernel;
char* log_level;

void iniciar_programa_io(void);
void crear_logger_io(void);
void crear_config_io(void);
void extraer_parametros_io(void);
void finalizar_programa_io(void);

// -------------------------------------------------------
// Programa principal (io_main.c)
// -------------------------------------------------------

int main(int argc, char* argv[])
{
    iniciar_programa_io();
    log_info(logger_io, "Inicio de IO.");


    // -------------------------------------------------------
    // Conexion y handshake con Kernel
    // -------------------------------------------------------

    log_info(logger_io, "Iniciando conexion con Kernel...");
    int fd_conexion_kernel = crear_conexion(ip_kernel, puerto_kernel, logger_io); //esto hace socket() y connect().

    // Nota: validar que entre al handshake solo si se pudo conectar...
	int handshake_io = 777;
	int result_io;

    log_info(logger_io, "Inicio de handshake.");
	send(fd_conexion_kernel, &handshake_io, sizeof(int), 0);
    log_info(logger_io, "Esperando respuesta del servidor...");
	recv(fd_conexion_kernel, &result_io, sizeof(int), MSG_WAITALL);

	if(result_io == 1)
		log_info(logger_io, "El handshake fue exitoso.");
	else
		log_error(logger_io, "Error en el handshake.");
    
    // -------------------------------------------------------
    log_info(logger_io, "Fin de IO.");
    finalizar_programa_io();
    return 0;
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (io_utils.c)
// -------------------------------------------------------

void iniciar_programa_io()
{
    crear_logger_io();
    crear_config_io();
    extraer_parametros_io();
}

void crear_logger_io()
{
    if((logger_io = log_create("io.log", "IO", true, LOG_LEVEL_INFO)) == NULL)
    {
        printf("Error. No se pudo crear el logger.\n"); // es el unico printf. Luego siempre usamos logs.
        abort();
    }
}

void crear_config_io()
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

void finalizar_programa_io()
{
    log_destroy(logger_io);
    config_destroy(config_io);
    // liberar la conexion
}
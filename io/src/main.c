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
    int conexion = crear_conexion(ip_kernel, puerto_kernel, logger_io);
    enviar_mensaje("Hola Kernel, soy un dipositivo IO", conexion);
    finalizar_programa_io();
    return 0;
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (io_utils.c)
// -------------------------------------------------------

void iniciar_programa_io()
{
    crear_logger_io();
    log_info(logger_io, "Inicio de IO.");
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
    log_info(logger_io, "Fin de IO.");
    log_destroy(logger_io);
    config_destroy(config_io);
}
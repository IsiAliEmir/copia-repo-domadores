#include "../include/tools.h"

t_log* logger_io;
t_config* config_io;

char* ip_kernel;
char* puerto_kernel;
char* log_level;

void iniciar_programa_io()
{
    logger_io = iniciar_logger("io.log", "IO");
    log_info(logger_io, "Inicio de IO.");
    config_io = iniciar_config("../io.config");
    extraer_parametros_io();
}
/* ESTA EN CLIENTE.C CON EL NOMBRE iniciar_logger() */
void crear_logger_io()
{
    if((logger_io = log_create("io.log", "IO", true, LOG_LEVEL_INFO)) == NULL)
    {
        printf("Error. No se pudo crear el logger.\n"); // es el unico printf. Luego siempre usamos logs.
        abort();
    }
}
/* ESTA EN CLIENTE.C CON EL NOMBRE iniciar_config() */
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
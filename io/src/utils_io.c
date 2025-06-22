#include "utils_io.h"

t_log* logger_IO = NULL;
t_config* config_IO = NULL;
char* IP_kernel = NULL;
char* puerto_kernel = NULL;
char* log_level = NULL;
int fd_conexion = -1;

void iniciar_programa(int argc)
{
    crear_logger_IO();
    crear_config_IO();
    extraer_parametros_IO();
    if (argc != 2)
    {
        log_error(logger_IO, "Debe ingresarse un nombre de dispositivo de IO como parametro de entrada.");
        finalizar_programa(EXIT_FAILURE);
    }
}

void crear_logger_IO()
{
    if((logger_IO = log_create("io.log", "IO", true, LOG_LEVEL_TRACE)) == NULL)
    {
        printf("Error. No se pudo crear el logger.");
        exit(EXIT_FAILURE);
    }
}

void crear_config_IO()
{
    if((config_IO = config_create("./io.config")) == NULL) // ejecutar desde /src.
    {
        log_error(logger_IO, "No se pudo crear el config.");
        log_destroy(logger_IO);
        exit(EXIT_FAILURE);
    }
}

void extraer_parametros_IO()
{
    IP_kernel = config_get_string_value(config_IO, "IP_KERNEL");
    puerto_kernel = config_get_string_value(config_IO, "PUERTO_KERNEL");
    log_level = config_get_string_value(config_IO, "LOG_LEVEL");
}

void finalizar_programa(int status)
{
    log_info(logger_IO, "Fin del programa.");
    cerrar_socket(fd_conexion, logger_IO);
    config_destroy(config_IO);
    log_destroy(logger_IO);
    exit(status);
}

void enviar_identificacion(char* ID)
{
    int bytes_enviados = -1;
    
    bytes_enviados = send(fd_conexion, ID, strlen(ID)+1, 0);
    if(bytes_enviados == -1)
    {
        log_error(logger_IO, "Error de send() (%s).", strerror(errno));
        finalizar_programa(EXIT_FAILURE);
    }
    // log_debug(logger_IO, "Se enviaron %d bytes.", bytes_enviados);
}

void esperar_peticiones()
{
    while(true) // loop de recibir, dormir y avisar.
    {
        log_info(logger_IO, "Esperando peticiones del Kernel...");
        int PID, tiempo;
        esperar_PID(&PID);
        esperar_tiempo(&tiempo);

        log_warning(logger_IO, "Se recibio una peticion de IO.");
        log_info(logger_IO, "PID: %d - Inicio de IO - Tiempo: %d ms.", PID, tiempo);
        usleep(tiempo*1000); // usleep() espera microsegundos.
        log_info(logger_IO, "PID: %d - Fin de IO.", PID);

        enviar_aviso_fin_de_IO();
        log_warning(logger_IO, "Se envio un aviso de FIN DE IO.");
    }
}

void esperar_PID(int* buffer_PID)
{
    int bytes_recibidos = -1;

    bytes_recibidos = recv(fd_conexion, buffer_PID, sizeof(int), 0);
    if(bytes_recibidos == -1)
    {
        log_error(logger_IO, "Error de recv() (%s).", strerror(errno));
        finalizar_programa(EXIT_FAILURE);
    }
    if(bytes_recibidos == 0) 
    {
        log_error(logger_IO, "Error de recv() (El remitente cerro la conexion).");
        finalizar_programa(EXIT_FAILURE);
    }
    // log_debug(logger_IO, "Se recibieron %d bytes.", bytes_recibidos);
}

void esperar_tiempo(int* buffer_tiempo) // en milisegundos.
{
    int bytes_recibidos = -1;

    bytes_recibidos = recv(fd_conexion, buffer_tiempo, sizeof(int), 0);
    if(bytes_recibidos == -1)
    {
        log_error(logger_IO, "Error de recv() (%s).", strerror(errno));
        finalizar_programa(EXIT_FAILURE);
    }
    if(bytes_recibidos == 0) 
    {
        log_error(logger_IO, "Error de recv() (El remitente cerro la conexion).");
        finalizar_programa(EXIT_FAILURE);
    }
    // log_debug(logger_IO, "Se recibieron %d bytes.", bytes_recibidos);
}

void enviar_aviso_fin_de_IO()
{
    int bytes_enviados = -1;
    int buffer_mensaje = FIN_DE_IO;

    bytes_enviados = send(fd_conexion, &buffer_mensaje, sizeof(int), 0);
    if(bytes_enviados == -1)
    {
        log_error(logger_IO, "Error de send() (%s).", strerror(errno));
        finalizar_programa(EXIT_FAILURE);
    }
    // log_debug(logger_IO, "Se enviaron %d bytes.", bytes_enviados);
}

void enviar_aviso_desconexion()
{
    int bytes_enviados = -1;
    int buffer_mensaje = DESCONEXION;

    bytes_enviados = send(fd_conexion, &buffer_mensaje, sizeof(int), 0);
    if(bytes_enviados == -1)
    {
        log_error(logger_IO, "Error de send() (%s).", strerror(errno));
        finalizar_programa(EXIT_FAILURE);
    }
    // log_debug(logger_IO, "Se enviaron %d bytes.", bytes_enviados);
}
#include "utils_io.h"

int main(int argc, char* argv[])
{
    if(argc != 2)
    {
        printf("Error. Se debe ingresar el nombre del dispositivo como parametro de entrada.\n");
        exit(EXIT_FAILURE);
    }
    crear_config_IO();
    extraer_parametros_IO();

    char* ID_dispositivo = argv[1];
    char* nombre_archivo_log = string_new();
    string_append(&nombre_archivo_log, ID_dispositivo);
    string_append(&nombre_archivo_log, ".log");
    crear_logger_IO(nombre_archivo_log);
    free(nombre_archivo_log);
    log_debug(logger_IO, "Inicio de IO.");

    log_debug(logger_IO, "Conectando con Kernel.");
    if((fd_conexion = crear_conexion(IP_kernel, puerto_kernel, logger_IO)) == -1)
        finalizar_programa(EXIT_FAILURE);
   
    log_debug(logger_IO, "Enviando saludo inicial.");
    enviar_saludo(fd_conexion, logger_IO);

    log_debug(logger_IO, "Enviando identificacion.");
    enviar_identificacion(ID_dispositivo);
    
    esperar_peticiones();

    finalizar_programa(EXIT_SUCCESS);
}
#include "utils_io.h"

int main(int argc, char* argv[])
{
    iniciar_programa(argc);
    char* id_dispositivo = argv[1];

    log_trace(logger_io, "Enviando solicitud de conexion al Kernel.");
    if((fd_conexion = crear_conexion(ip_kernel, puerto_kernel, logger_io)) == -1)
        finalizar_programa(EXIT_FAILURE);
   
    log_trace(logger_io, "Enviando saludo inicial.");
    enviar_saludo(fd_conexion, logger_io);

    log_trace(logger_io, "Enviando identificacion.");
    enviar_identificacion(id_dispositivo);
    
    esperar_peticiones();

    finalizar_programa(EXIT_SUCCESS);
}
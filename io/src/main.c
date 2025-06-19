#include "utils_io.h"

int main(int argc, char* argv[])
{
    iniciar_programa(argc);
    char* ID_dispositivo = argv[1];

    log_trace(logger_IO, "Inicio de comunicacion con el Kernel.");
    if((fd_conexion = crear_conexion(IP_kernel, puerto_kernel, logger_IO)) == -1)
        finalizar_programa(EXIT_FAILURE);
   
    // log_trace(logger_IO, "Enviando saludo inicial.");
    enviar_saludo(fd_conexion, logger_IO);

    // log_trace(logger_IO, "Enviando identificacion.");
    enviar_identificacion(ID_dispositivo);
    
    esperar_peticiones();

    finalizar_programa(EXIT_SUCCESS);
}
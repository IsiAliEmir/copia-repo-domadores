#include <utils/hello.h>
#include <utils/client/cliente.h>
#include "../include/tools.h"

int main(int argc, char* argv[]) {
    saludar("io");

    iniciar_programa_io();
    int conexion = crear_conexion(ip_kernel, puerto_kernel, logger_io);
    log_info(logger_io, "Fin de IO.");
    terminar_programa(conexion, logger_io, config_io);

    return 0;
}
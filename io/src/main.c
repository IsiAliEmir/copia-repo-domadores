#include <utils/cliente.h>
#include <utils/config.h>
#include "io_config.h"

io_config_t* io_config = NULL;

int main(int argc, char* argv[]){
    // char* parametro = argv[1]; //Debe liberarse? Seria mejor hacer un: char *parametro = malloc(strlen(argv[1]) + 1);  y strcpy(parametro, argv[1]);

    t_log* logger;

    /* if (argc != 2){
        printf("Error. Debe ingresar el nombre del dispositivo de IO como parametro de entrada.\n");
        return EXIT_FAILURE;
    } */

    // printf("Se ha levantado el dispositivo de IO: %s",parametro);
    //printf("TAMANIO: %d", sizeof(parametro));

    logger = log_create ("io.log", "LOGGER_IO", 1 , LOG_LEVEL_INFO);
    //TODO: Chequear el level de los loggers pedido en el tp. Buscar en Arquitectura
    cargar_configuracion_io("../io.config");

    log_info(logger, io_config->puerto_kernel);

    conexion = crear_conexion(io_config->ip_kernel, io_config->puerto_kernel, logger);

    enviar_mensaje("HOLA KERNEL, SOY I/O", conexion);

    close(conexion);
    log_destroy(logger);
	config_destroy(io_config);

    printf("Fin del programa (cliente: IO)\n");

    return 0;
}

//TODO: Resto del handshake, unsleep?

#include <utils/cliente.h>
#include <utils/config.h>

int main(int argc, char* argv[]){
    char* ip;
    char* puerto;
    // char* parametro = argv[1]; //Debe liberarse? Seria mejor hacer un: char *parametro = malloc(strlen(argv[1]) + 1);  y strcpy(parametro, argv[1]);
    int conexion;

    t_log* logger;
    t_config* config;

    /* if (argc != 2){
        printf("Error. Debe ingresar el nombre del dispositivo de IO como parametro de entrada.\n");
        return EXIT_FAILURE;
    } */

    // printf("Se ha levantado el dispositivo de IO: %s",parametro);
    //printf("TAMANIO: %d", sizeof(parametro));

    logger = log_create ("io.log", "LOGGER_IO", 1 , LOG_LEVEL_INFO);
    //TODO: Chequear el level de los loggers pedido en el tp. Buscar en Arquitectura

    config = iniciar_config("../io.config"); //Funcion ubicada en cliente.c
    ip = config_get_string_value(config, "IP_KERNEL");
    puerto = config_get_string_value(config, "PUERTO_KERNEL");

    log_info(logger, puerto);

    conexion = crear_conexion(ip, puerto, logger);

    enviar_mensaje("HOLA KERNEL, SOY I/O", conexion);

    close(conexion);
    log_destroy(logger);
	config_destroy(config);

    printf("Fin del programa (cliente: IO)\n");

    return 0;
}

//TODO: Resto del handshake, unsleep?

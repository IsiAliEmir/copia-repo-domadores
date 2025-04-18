#include <utils/cliente.h>

int main(int argc, char* argv[]) {

    char* ip;
    char* puerto;
    int conexion;

    t_log* logger;
    t_config* config;


    logger = log_create ("cpu.log", "LOGGER_CPU", true , LOG_LEVEL_INFO);
    
    config = iniciar_config("../cpu.config");
    ip = config_get_string_value(config, "IP_MEMORIA");
    puerto = config_get_string_value(config, "PUERTO_MEMORIA");

    log_info(logger, puerto);

    conexion = crear_conexion(ip, puerto);

    enviar_mensaje("HOLA SERVIDOR", conexion);

    close(conexion);
    log_destroy(logger);
	config_destroy(config);

    printf("Fin del programa (cliente: CPU)\n");

    return 0;
}

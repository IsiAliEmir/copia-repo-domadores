#include "io_config.h"
void cargar_configuracion_io(char* path){
    t_config* config = iniciar_config(path);

    io_config = malloc(sizeof(io_config_t));

    io_config->ip_kernel = config_get_string_value(config, "IP_KERNEL");
    io_config->puerto_kernel = config_get_string_value(config, "PUERTO_KERNEL");
    io_config->log_level = config_get_string_value(config, "LOG_LEVEL");

    log_info(logger,"Configuracion cargada");
}
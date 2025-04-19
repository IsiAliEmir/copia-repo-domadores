#include "kernel_config.h"
void cargar_configuracion_kernel(char* path){
    t_config* config = iniciar_config(path);

    kernel_config = malloc(sizeof(kernel_config_t));

    kernel_config->ip_memoria = config_get_string_value(config, "IP_MEMORIA");
    kernel_config->puerto_memoria = config_get_string_value(config, "PUERTO_MEMORIA");
    kernel_config->puerto_escucha_dispatch = config_get_string_value(config, "PUERTO_ESCUCHA_DISPATCH");
    kernel_config->puerto_escucha_interrupt = config_get_string_value(config, "PUERTO_ESCUCHA_INTERRUPT");
    kernel_config->puerto_escucha_io = config_get_string_value(config, "PUERTO_ESCUCHA_IO");
    kernel_config->algoritmo_corto_plazo = config_get_string_value(config, "ALGORITMO_CORTO_PLAZO");
    kernel_config->algoritmo_ingreso_a_ready = config_get_string_value(config, "ALGORITMO_INGRESO_A_READY");
    kernel_config->alfa = config_get_string_value(config, "ALFA");
    kernel_config->tiempo_suspension = config_get_string_value(config, "TIEMPO_SUSPENSION");
    kernel_config->log_level = config_get_string_value(config, "LOG_LEVEL");

    log_info(logger, "Configuracion cargada");
}

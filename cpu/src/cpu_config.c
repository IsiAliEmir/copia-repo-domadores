#include "cpu_config.h"

void cargar_configuracion_cpu(char* path){
    t_config* config = iniciar_config(path);

    cpu_config = malloc(sizeof(cpu_config_t));
    
    cpu_config->ip_memoria = config_get_string_value(config, "IP_MEMORIA");
    cpu_config->puerto_memoria = config_get_string_value(config, "PUERTO_MEMORIA");
    cpu_config->ip_kernel = config_get_string_value(config, "IP_KERNEL");
    cpu_config->puerto_kernel_dispatch = config_get_string_value(config, "PUERTO_KERNEL_DISPATCH");
    cpu_config->puerto_kernel_interrupt = config_get_string_value(config, "PUERTO_KERNEL_INTERRUPT");
    cpu_config->entradas_tlb = config_get_string_value(config, "ENTRADAS_TLB");
    cpu_config->reemplazo_tlb = config_get_string_value(config, "REEMPLAZO_TLB");
    cpu_config->entradas_cache = config_get_string_value(config, "ENTRADAS_CACHE");
    cpu_config->reemplazo_cache = config_get_string_value(config, "REEMPLAZO_CACHE");
    cpu_config->retardo_cache = config_get_string_value(config, "RETARDO_CACHE");
    cpu_config->log_level = config_get_string_value(config, "LOG_LEVEL");

    // TODO: AGREGAR log_info(logger,"Configuracion de CPU cargada"); 
}

void destroy_config(){
    if (cpu_config == NULL)
    {
        return;
    }
    free(cpu_config->ip_memoria);
    free(cpu_config->puerto_memoria);
    free(cpu_config->ip_kernel);
    free(cpu_config->puerto_kernel_dispatch);
    free(cpu_config->puerto_kernel_interrupt);
    free(cpu_config->entradas_tlb);
    free(cpu_config->reemplazo_tlb);
    free(cpu_config->entradas_cache);
    free(cpu_config->reemplazo_cache);
    free(cpu_config->retardo_cache);
    free(cpu_config->log_level);
    free(cpu_config);
}
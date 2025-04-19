#include <utils/cliente.h>
// #include <utils/config.h>
#include "cpu_config.h"

cpu_config_t* cpu_config = NULL;

int main(int argc, char* argv[]) {
    int conexion_memoria, conexion_kernel;
    t_log* logger;

    logger = log_create ("cpu.log", "LOGGER_CPU", true , LOG_LEVEL_INFO);
    cargar_configuracion_cpu("../cpu.config");
    
    // memoria
    log_info(logger, cpu_config->puerto_memoria); // MENSAJE EN LOG - log_info(logger, mensaje);
    conexion_memoria = crear_conexion(cpu_config->ip_memoria, cpu_config->puerto_memoria, logger);
    printf("SOCKET MEMORIA: %d\n", conexion_memoria);
    if(conexion_memoria != -1){
        enviar_mensaje("HOLA MEMORIA", conexion_memoria);
        close(conexion_memoria);
    }

    // kernel
    log_info(logger, cpu_config->puerto_kernel_dispatch);
    conexion_kernel = crear_conexion(cpu_config->ip_kernel, cpu_config->puerto_kernel_dispatch, logger);
    printf("SOCKET KERNEL: %d\n", conexion_kernel);
    if(conexion_kernel != -1){
        enviar_mensaje("HOLA KERNEL", conexion_kernel);
        close(conexion_kernel);
    }

    log_destroy(logger);
	destroy_config();

    printf("Fin del programa (cliente: CPU)\n");

    return 0;
}

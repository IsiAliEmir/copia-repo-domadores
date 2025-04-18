#include <utils/cliente.h>
#include <utils/config.h>
int main(int argc, char* argv[]) {

    char* ip;
    char* puerto_memoria;
    char* puerto_kernel;
    int conexion_memoria, conexion_kernel;

    t_log* logger;
    t_config* config;


    logger = log_create ("cpu.log", "LOGGER_CPU", true , LOG_LEVEL_INFO);
    
    config = iniciar_config("../cpu.config");

    ip = config_get_string_value(config, "IP_MEMORIA"); //TODO: Siempre la IP sera la misma para memoria y kernel? POR EJ PARA 2 PCS EN EL LABO. Deberia ser 

    puerto_memoria = config_get_string_value(config, "PUERTO_MEMORIA");
    puerto_kernel = config_get_string_value(config, "PUERTO_KERNEL_DISPATCH");

    log_info(logger, puerto_memoria); // MENSAJE EN LOG - log_info(logger, mensaje);
    conexion_memoria = crear_conexion(ip, puerto_memoria, logger);
    printf("SOCKET MEMORIA: %d\n", conexion_memoria);
    if(conexion_memoria != -1){
        enviar_mensaje("HOLA MEMORIA", conexion_memoria);
        close(conexion_memoria);
    }

    log_info(logger, puerto_kernel);
    conexion_kernel = crear_conexion(ip, puerto_kernel, logger);
    printf("SOCKET KERNEL: %d\n", conexion_kernel);
    if(conexion_kernel != -1){
        enviar_mensaje("HOLA KERNEL", conexion_kernel);
        close(conexion_kernel);
    }
    

    log_destroy(logger);
	config_destroy(config);

    printf("Fin del programa (cliente: CPU)\n");

    return 0;
}

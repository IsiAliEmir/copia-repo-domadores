#include "utils_kernel.h"
#include "comunicacion_con_io.h"
#include <utils/structsHS.h>

t_log* logger_kernel = NULL;
t_config* config_kernel = NULL;

char* ip_memoria = NULL;
char* puerto_memoria = NULL;
char* puerto_escucha_dispatch = NULL;
char* puerto_escucha_interrupt = NULL;
char* puerto_escucha_io = NULL;
char* algoritmo_corto_plazo = NULL;
char* algoritmo_ingreso_a_ready = NULL;
char* alfa = NULL;
char* tiempo_suspension = NULL;
char* log_level = NULL;

void iniciar_programa()
{
    crear_logger_kernel();
    crear_config_kernel();
    extraer_parametros_kernel();
	dispositivos_io = list_create();
}

void crear_logger_kernel()
{
    if((logger_kernel = log_create("kernel.log", "KERNEL", true, LOG_LEVEL_TRACE)) == NULL)
    {
        printf("Error. No se pudo crear el logger.");
        exit(EXIT_FAILURE);
    }
}

void crear_config_kernel()
{
    if((config_kernel = config_create("./kernel.config")) == NULL) // ejecutar desde /src.
    {
        log_error(logger_kernel, "Error. No se pudo crear el config.");
        log_destroy(logger_kernel);
        exit(EXIT_FAILURE);
    }
}

void extraer_parametros_kernel()
{
	ip_memoria = config_get_string_value(config_kernel, "IP_MEMORIA");
    puerto_memoria = config_get_string_value(config_kernel, "PUERTO_MEMORIA");
    puerto_escucha_dispatch = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_DISPATCH");
    puerto_escucha_interrupt = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_INTERRUPT");
    puerto_escucha_io = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_IO");
    algoritmo_corto_plazo = config_get_string_value(config_kernel, "ALGORITMO_CORTO_PLAZO");
    algoritmo_ingreso_a_ready = config_get_string_value(config_kernel, "ALGORITMO_INGRESO_A_READY");
    alfa = config_get_string_value(config_kernel, "ALFA");
    tiempo_suspension = config_get_string_value(config_kernel, "TIEMPO_SUSPENSION");
    log_level = config_get_string_value(config_kernel, "LOG_LEVEL");
}

void cerrar_socket(int fd_socket)
{
	if(fd_socket != -1)
		if(close(fd_socket) == -1)
			log_error(logger_kernel, "Error. No se pudo cerrar el socket (%s).", strerror(errno)); // OJO que usa un logger global.
}

void finalizar_programa()
{
    log_info(logger_kernel, "Fin del programa.");
	int res_join_io = pthread_join(hilo_conexiones_io, NULL); // cierra hilos globales (mejor cuando sean un array).
	if(res_join_io != 0)
    {
        log_error(logger_kernel, "Error. No se pudo joinear el hilo (%s).", strerror(res_join_io));
        exit(EXIT_FAILURE);
    }
	list_destroy_and_destroy_elements(dispositivos_io, eliminar_dispositivo);
	config_destroy(config_kernel);
	log_destroy(logger_kernel);
	exit(EXIT_SUCCESS);
}

bool hs_client_to_module_valid(int socket_server, hs_code hs_module_origin, hs_code hs_module_expected, t_log *logger){
    int HS_Recv_A = -1;
    int HS_Send_A = -1;
    int HS_Origin = hs_module_origin;
    int HS_Expected = hs_module_expected;

    // Mando quien soy
    send(socket_server, &HS_Origin, sizeof(int), 0);

    // Recibo quien es el otro
    recv(socket_server, &HS_Recv_A, sizeof(int), MSG_WAITALL);

    // Chequeo si es el modulo que espero
    if (HS_Recv_A == HS_Expected){
        log_info(logger, "Handshake valido - Conexion aceptada");
        HS_Send_A = HSOK;
    }
    else{
        log_warning(logger, "Handshake invalido - Conexion rechazada");
        HS_Send_A = HSFAIL;
    }
    
    // Mando estado del handshake. Confirmacion o no de la conexion.
    send(socket_server, &HS_Send_A, sizeof(int), 0);

    return (HS_Send_A == HSOK);
}
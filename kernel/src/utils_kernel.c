#include "utils_kernel.h"
#include "comunicacion_con_io.h"

t_log* logger_kernel = NULL;
t_config* config_kernel = NULL;

char* ip_memoria = NULL;
char* puerto_memoria = NULL;
char* puerto_escucha_dispatch = NULL;
char* puerto_escucha_interrupt = NULL;
char* puerto_escucha_io = NULL;
char* algoritmo_corto_plazo = NULL;
char* algoritmo_ingreso_a_ready = NULL;
float alfa;
double estimacion_inicial;
int tiempo_suspension = -1;
char* log_level = NULL;

void extraer_parametros_kernel()
{
	ip_memoria = config_get_string_value(config_kernel, "IP_MEMORIA");
    puerto_memoria = config_get_string_value(config_kernel, "PUERTO_MEMORIA");
    puerto_escucha_dispatch = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_DISPATCH");
    puerto_escucha_interrupt = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_INTERRUPT");
    puerto_escucha_io = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_IO");
    algoritmo_corto_plazo = config_get_string_value(config_kernel, "ALGORITMO_CORTO_PLAZO");
    algoritmo_ingreso_a_ready = config_get_string_value(config_kernel, "ALGORITMO_INGRESO_A_READY");
    alfa = config_get_double_value(config_kernel, "ALFA");
    estimacion_inicial = config_get_double_value(config_kernel, "ESTIMACION_INICIAL");
    tiempo_suspension = config_get_int_value(config_kernel, "TIEMPO_SUSPENSION");
    log_level = config_get_string_value(config_kernel, "LOG_LEVEL");
}

void finalizar_programa(int status)
{
    log_warning(logger_kernel, "Finalizando Kernel.");
	log_destroy(logger_kernel);
    config_destroy(config_kernel);
	exit(status);
}

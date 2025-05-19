#ifndef UTILS_KERNEL_H
#define UTILS_KERNEL_H

#include <utils/utils.h>
#include <utils/structsHS.h>

extern t_log* logger_kernel;
extern t_config* config_kernel;

extern char* ip_memoria;
extern char* puerto_memoria;
extern char* puerto_escucha_dispatch;
extern char* puerto_escucha_interrupt;
extern char* puerto_escucha_io;
extern char* algoritmo_corto_plazo;
extern char* algoritmo_ingreso_a_ready;
extern char* alfa;
extern char* tiempo_suspension;
extern char* log_level;

void iniciar_programa(void);
void crear_logger_kernel(void);
void crear_config_kernel(void);
void extraer_parametros_kernel(void);
void cerrar_socket(int);
void finalizar_programa(void);
bool hs_client_to_module_valid(int, hs_code, hs_code, t_log*); //mejor void no?

#endif
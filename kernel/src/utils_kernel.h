#ifndef UTILS_KERNEL_H
#define UTILS_KERNEL_H

#include <utils/utils.h>

extern t_log* logger_kernel;
extern t_config* config_kernel;

extern char* ip_memoria;
extern char* puerto_memoria;
extern char* puerto_escucha_dispatch;
extern char* puerto_escucha_interrupt;
extern char* puerto_escucha_io;
extern char* algoritmo_corto_plazo;
extern char* algoritmo_ingreso_a_ready;
extern float alfa;
extern double estimacion_inicial;
extern int tiempo_suspension;
extern char* log_level;

extern pthread_t thr_largo_plazo;
//extern pthread_t thr_mediano_plazo;
extern pthread_t thr_corto_plazo;

void iniciar_programa(void);
void crear_logger_kernel(void);
void crear_config_kernel(void);
void extraer_parametros_kernel(void);
void finalizar_programa(void);

#endif
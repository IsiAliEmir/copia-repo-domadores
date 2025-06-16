#ifndef UTILS_CPU_H
#define UTILS_CPU_H

#include <utils/utils.h>

extern t_log* logger_cpu;
extern t_config* config_cpu;

extern char* ip_memoria;
extern char* puerto_memoria;
extern char* ip_kernel;
extern char* puerto_kernel_dispatch;
extern char* puerto_kernel_interrupt;
extern char* entradas_tlb;
extern char* reemplazo_tlb;
extern char* entradas_cache;
extern char* reemplazo_cache;
extern char* retardo_cache;
extern char* log_level;

//extern int tam_memoria;
extern int tam_pagina;
extern int entradas_por_tabla;
extern int cantidad_niveles;

extern sem_t ciclo_terminado;

#endif /* UTILS_CPU_H_ */
#include "utils_cpu.h"

t_log* logger_cpu = NULL;
t_config* config_cpu = NULL;

char* ip_memoria = NULL;
char* puerto_memoria = NULL;
char* ip_kernel = NULL;
char* puerto_kernel_dispatch = NULL;
char* puerto_kernel_interrupt = NULL;
char* entradas_tlb = NULL;
char* reemplazo_tlb = NULL;
char* entradas_cache = NULL;
char* reemplazo_cache = NULL;
char* retardo_cache = NULL;
char* log_level = NULL;

//int tam_memoria;
int tam_pagina;
int entradas_por_tabla;
int cantidad_niveles;

sem_t ciclo_terminado;
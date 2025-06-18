#include "utils_cpu.h"

t_log* logger_cpu = NULL;
t_config* config_cpu = NULL;

char* ip_memoria = NULL;
char* puerto_memoria = NULL;
char* ip_kernel = NULL;
char* puerto_kernel_dispatch = NULL;
char* puerto_kernel_interrupt = NULL;
int entradas_tlb;
char* reemplazo_tlb = NULL;
int entradas_cache;
char* reemplazo_cache = NULL;
char* retardo_cache = NULL;
char* log_level = NULL;

//int tam_memoria;
int tam_pagina;
int entradas_por_tabla;
int cantidad_niveles;

t_list* lista_entradas_tlb = NULL;
char* bitmap_tlb_mem; //= NULL;
t_bitarray* bitmap_tlb; //= NULL;

t_list* lista_entradas_cache = NULL;
char* bitmap_cache_mem; //= NULL;
t_bitarray* bitmap_cache; //= NULL;
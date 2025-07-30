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
int retardo_cache;
char* log_level = NULL;

int fd_conexion_kernel_dispatch;
int fd_conexion_kernel_interrupt;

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

pthread_t thr_recibir_interrupciones;
t_list* paquetes_interrupt = NULL;
int flag_global_interrupt;

pthread_mutex_t mutex_hay_interrupt_srt_pendiente;
bool hay_interrupt_srt_pendiente = false;
#ifndef UTILS_CPU_H
#define UTILS_CPU_H

#include <utils/utils.h>
#include <commons/bitarray.h>
#include "ciclo_de_instrucciones.h"

extern t_log* logger_cpu;
extern t_config* config_cpu;

extern char* ip_memoria;
extern char* puerto_memoria;
extern char* ip_kernel;
extern char* puerto_kernel_dispatch;
extern char* puerto_kernel_interrupt;
extern int entradas_tlb;
extern char* reemplazo_tlb;
extern int entradas_cache;
extern char* reemplazo_cache;
extern int retardo_cache;
extern char* log_level;

extern int fd_conexion_kernel_dispatch;
extern int fd_conexion_kernel_interrupt;

//extern int tam_memoria;
extern int tam_pagina;
extern int entradas_por_tabla;
extern int cantidad_niveles;

extern t_list* lista_entradas_tlb;
extern char* bitmap_tlb_mem;
extern t_bitarray* bitmap_tlb;

extern t_list* lista_entradas_cache;
extern char* bitmap_cache_mem; //= NULL;
extern t_bitarray* bitmap_cache; //= NULL;

extern pthread_t thr_recibir_interrupciones;
extern t_list* paquetes_interrupt;
extern int flag_global_interrupt;

extern pthread_mutex_t mutex_hay_interrupt_srt_pendiente;
extern bool hay_interrupt_srt_pendiente;

void extraer_parametros_cpu(void);
void crear_logger_cpu(char*);

#endif /* UTILS_CPU_H_ */
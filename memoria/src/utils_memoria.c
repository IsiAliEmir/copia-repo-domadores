#include "utils_memoria.h"

t_log* logger_memoria = NULL;
t_config* config_memoria = NULL;

char* puerto_escucha = NULL;
int tam_memoria;
int tam_pagina;
int entradas_por_tabla;
int cantidad_niveles;
char* retardo_memoria = NULL;
char* path_swapfile = NULL;
char* retard_swap = NULL;
char* log_level = NULL;
char* dump_path = NULL;
char* path_instrucciones = NULL;

void* memoria_fisica = NULL;
int cantidad_frames;
int cantidad_bytes_bitarray;
char* buffer_bitmap = NULL;
t_bitarray* bitmap = NULL;
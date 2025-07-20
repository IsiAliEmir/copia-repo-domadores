#include "utils_memoria.h"

t_log* logger_memoria = NULL;
t_config* config_memoria = NULL;

char* puerto_escucha = NULL;
int tam_memoria;
int tam_pagina;
int entradas_por_tabla;
int cantidad_niveles;
int retardo_memoria;
char* path_swapfile = NULL;
char* retard_swap = NULL;
char* log_level = NULL;
char* dump_path = NULL;
char* path_instrucciones = NULL;

t_list* lista_de_pids = NULL;

void* memoria_fisica = NULL;
int cantidad_frames;
int cantidad_frames_libres;
int cantidad_bytes_bitarray;
char* buffer_bitmap = NULL;
t_bitarray* bitmap = NULL;
t_list* lista_entradas_tabla_paginas_invertida = NULL;
//int contador_frame_global;

t_list* lista_tabla_swap = NULL;
FILE* archivo_swap;
int file_descriptor_archivo_swap;
int puntero_espacio_swap;
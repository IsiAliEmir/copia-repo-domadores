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
int retardo_swap;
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

void extraer_parametros_memoria()
{
    puerto_escucha = config_get_string_value(config_memoria, "PUERTO_ESCUCHA");
    tam_memoria = config_get_int_value(config_memoria, "TAM_MEMORIA");
    tam_pagina = config_get_int_value(config_memoria, "TAM_PAGINA");
    entradas_por_tabla = config_get_int_value(config_memoria, "ENTRADAS_POR_TABLA");
    cantidad_niveles = config_get_int_value(config_memoria, "CANTIDAD_NIVELES");
    retardo_memoria = config_get_int_value(config_memoria, "RETARDO_MEMORIA");
    path_swapfile = config_get_string_value(config_memoria, "PATH_SWAPFILE");
    retardo_swap = config_get_int_value(config_memoria, "RETARDO_SWAP");
    log_level = config_get_string_value(config_memoria, "LOG_LEVEL");
    dump_path = config_get_string_value(config_memoria, "DUMP_PATH");
    path_instrucciones = config_get_string_value(config_memoria, "PATH_INSTRUCCIONES");
}
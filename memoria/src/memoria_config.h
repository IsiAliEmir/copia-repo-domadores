#include <utils/config.h>
#include <utils/utils.h>

typedef struct {
    char* puerto_escucha;
    char* tam_memoria;
    char* tam_pagina;
    char* entradas_por_tabla;
    char* cantidad_niveles;
    char* retardo_memoria;
    char* path_swapfile;
    char* retard_swap;
    char* log_level;
    char* dump_path;
} memoria_config_t;

void cargar_configuracion_memoria(char* path);

extern memoria_config_t* memoria_config;
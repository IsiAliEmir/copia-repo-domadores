#ifndef UTILS_MEMORIA_H
#define UTILS_MEMORIA_H

#include <utils/utils.h>
#include <commons/bitarray.h>

extern t_log* logger_memoria;
extern t_config* config_memoria;

extern char* puerto_escucha;
extern int tam_memoria;
extern int tam_pagina;
extern int entradas_por_tabla;
extern int cantidad_niveles;
extern int retardo_memoria;
extern char* path_swapfile;
extern int retardo_swap;
extern char* log_level;
extern char* dump_path;
extern char* path_instrucciones;

extern t_list* lista_de_pids;

extern void* memoria_fisica;
extern int cantidad_frames;
extern int cantidad_frames_libres;
extern int cantidad_bytes_bitarray;
extern char* buffer_bitmap;
extern t_bitarray* bitmap;
extern t_list* lista_entradas_tabla_paginas_invertida;
//extern int contador_frame_global;

extern t_list* lista_tabla_swap;
extern FILE* archivo_swap;
extern int file_descriptor_archivo_swap;
extern int puntero_espacio_swap;

void extraer_parametros_memoria(void);

#endif /* UTILS_MEMORIA_H_ */
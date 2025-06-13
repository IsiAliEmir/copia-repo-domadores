#ifndef ESQUEMA_PAGINACION_MULTINIVEL_H
#define ESQUEMA_PAGINACION_MULTINIVEL_H

#include <stdlib.h> //malloc
#include <commons/string.h> //Para funcion del string_duplicate()
#include <commons/collections/list.h>
#include <commons/bitarray.h>
#include "utils_memoria.h"
#include <utils/serializar_mensajes.h> //uint32_t

extern pthread_mutex_t mutex_lista_pids_memoria;

typedef struct{
    int indice_nivel;
    t_list* entradas_de_tabla;
} t_tabla_de_paginas;


typedef struct{
    int numero_entrada;
    union{
        t_tabla_de_paginas* siguiente_nivel;
        int numero_frame;
    };
} t_entrada_de_tabla;

typedef struct{
    uint32_t pid;
    uint32_t pc;
    uint32_t tamanio;
    char* archivo;
    t_list* instrucciones;

    int cantidad_tablas_pagina;
    int cantidad_niveles_utilidad_tabla;
    t_tabla_de_paginas* tabla_de_paginas_raiz;
} t_proceso;

/*
typedef struct {
    int numero_entrada;
    int es_pagina_final;   // 0 = apunta a otra tabla; 1 = apunta a un marco
    union {
        t_list* siguiente_nivel; // si no es final
        int nro_marco;           // si es final
    };
} entrada_tabla_pagina_t;
*/

//Niveles:

//Tabla raiz
//int nivel
//t_list* entradas_de_tabla

//Entrada de una tabla intermedia
//int numero_entrada;
//t_tabla_de_paginas* siguiente_nivel;

//Entrada de una tabla final
//int numero_entrada;
//int numero_frame;


t_proceso* crear_proceso_en_memoria(int, int, char*, t_log*);
void mostrar_instruccion(void*);
t_proceso* buscar_pid_en_memoria(int, t_list*);

t_tabla_de_paginas* crear_tabla_paginas(t_proceso*, t_log*);
t_tabla_de_paginas* crear_tabla_paginas_recursividad(t_proceso*, int, t_log*);
int asignar_frame_memoria_fisica();
void liberar_frame_memoria_fisica(int);


#endif /* ESQUEMA_PAGINACION_MULTINIVEL_H_ */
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
    int tamanio_cant_frames;
    int contador_cant_frames;

    int metrica_acceso_a_tabla_de_pagina;
    int metrica_instrucciones_solicitadas;
    int metrica_bajadas_a_swap;
    int metrica_subidas_memoria_fisica; //cantidad de desuspensiones que tuvo el proceso
    int metrica_lecturas;
    int metrica_escrituras;
} t_proceso;

//Ahora esta en cpu
/*
typedef struct{
    int numero_frame;
    int desplazamiento;
} t_direccion_fisica;
*/

typedef struct{
    int index_frame;
    int nro_pagina;
    int bit_presencia;
    int pid_proceso;
    //int bit_ocupado; //seria algo asi como el bit de presencia, si esta en 1 (bit de bitmap 1), el nro de pagina sirve
} t_entrada_tabla_paginas_invertida;

typedef struct{
    int pid;
    int inicio;
    int tamanio;
    int numero_frame_inicial_memoria_fisica;
} t_entrada_swap;

//Paginacion Jerarquica Multi-nivel. Niveles:

//Tabla raiz
//int nivel
//t_list* entradas_de_tabla

//Entrada de una tabla intermedia
//int numero_entrada;
//t_tabla_de_paginas* siguiente_nivel;

//Entrada de una tabla final
//int numero_entrada;
//int numero_frame;

//ANIADIR A CADA ENTRADA A QUE PROCESO CORRESPONDE. INT PID. Servira para swapear

t_proceso* crear_proceso_en_memoria(int, int, char*, t_log*);
void mostrar_instruccion(void*);
t_proceso* buscar_pid_en_memoria(int, t_list*);

int obtener_index_frame_libre_memoria_fisica();
void iniciar_tabla_paginas_invertida();
t_tabla_de_paginas* crear_tabla_paginas(t_proceso*, t_log*);
t_tabla_de_paginas* crear_tabla_paginas_recursividad(t_proceso*, int, t_log*);
void liberar_tabla_paginas(t_tabla_de_paginas*, int);
int obtener_frame_inicial(t_tabla_de_paginas*, int);
int asignar_frame_memoria_fisica();
void liberar_frame_memoria_fisica(int);
//t_direccion_fisica* obtener_direccion_fisica(char*, t_proceso*);
void obtener_numero_frame(t_log*, t_package*, int);

#endif /* ESQUEMA_PAGINACION_MULTINIVEL_H_ */
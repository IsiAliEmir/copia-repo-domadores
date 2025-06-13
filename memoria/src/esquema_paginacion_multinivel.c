#include "esquema_paginacion_multinivel.h"

/*------------Procesos------------*/

pthread_mutex_t mutex_lista_pids_memoria;

//Funcion para crear proceso en memoria. Campos importantes PID, PC y Instrucciones.
t_proceso* crear_proceso_en_memoria(int pid, int tamanio, char* archivo, t_log* logger){
    t_proceso* proceso = malloc(sizeof(t_proceso));
    proceso->pid = pid;
    proceso->pc = 0; //Eliminar campo pc de t_pcb de procesos.c
    proceso->tamanio = tamanio; //En memoria, por ahora campo para info nomas
    proceso->archivo = string_duplicate(archivo); //EN memoria, por ahora campo para info nomas
    proceso->instrucciones = NULL;

    proceso->cantidad_tablas_pagina = 0;
    proceso->cantidad_niveles_utilidad_tabla = cantidad_niveles;
    proceso->tabla_de_paginas_raiz = crear_tabla_paginas(proceso, logger);

    log_info(logger, "WASAAAAAA PROCESO CREADO PID: %d", proceso->pid);
    return proceso;
}

//Funcion a usar en list_iterate para printear y ver que se almacenaron bien los strings de las instrucciones 
void mostrar_instruccion(void* instruccion_void){
    char* instruccion = (char*)instruccion_void;
    printf("Instrucción: %s\n", instruccion);
}

t_proceso* buscar_pid_en_memoria(int pid_buscado, t_list* lista_de_pids){
    for (int i = 0; i < list_size(lista_de_pids); i++){
        t_proceso* proceso= list_get(lista_de_pids, i);
        if (proceso->pid == pid_buscado){
            return proceso;
        }
    }
    return NULL;
}

/*------------Esquema Paginacion Jerarquica Multi-nivel------------*/

t_tabla_de_paginas* crear_tabla_paginas(t_proceso* proceso, t_log* logger){
    t_tabla_de_paginas* tabla_paginas_raiz = malloc(sizeof(t_tabla_de_paginas));
    tabla_paginas_raiz->entradas_de_tabla = list_create();
    proceso->cantidad_tablas_pagina++;
    tabla_paginas_raiz->indice_nivel = proceso->cantidad_tablas_pagina;

    for(int i = 0; i < entradas_por_tabla; i++){
        t_entrada_de_tabla* entrada = malloc(sizeof(t_entrada_de_tabla));
        entrada->numero_entrada = i;

        if(proceso->cantidad_niveles_utilidad_tabla == 1){
            entrada->numero_frame = asignar_frame_memoria_fisica();
            log_info(logger, "WASAAAAAA Nro de frame asignado: %d", entrada->numero_frame);
        }
        else {
            entrada->siguiente_nivel = crear_tabla_paginas_recursividad(proceso, cantidad_niveles - 1, logger);
        }

        list_add(tabla_paginas_raiz->entradas_de_tabla, entrada);
    }

    return tabla_paginas_raiz;
}

t_tabla_de_paginas* crear_tabla_paginas_recursividad(t_proceso* proceso, int niveles_restantes, t_log* logger){
    t_tabla_de_paginas* tabla_paginas = malloc(sizeof(t_tabla_de_paginas));
    tabla_paginas->entradas_de_tabla = list_create();
    proceso->cantidad_tablas_pagina++;
    tabla_paginas->indice_nivel = proceso->cantidad_tablas_pagina;

    for(int i = 0; i < entradas_por_tabla; i++){
        t_entrada_de_tabla* entrada = malloc(sizeof(t_entrada_de_tabla));
        entrada->numero_entrada = i;

        if(niveles_restantes == 1){
            entrada->numero_frame = asignar_frame_memoria_fisica();
            log_info(logger, "WASAAAAAA Nro de frame asignado: %d", entrada->numero_frame);
        }
        else{
            entrada->siguiente_nivel = crear_tabla_paginas_recursividad(proceso, niveles_restantes - 1, logger);
        }

        list_add(tabla_paginas->entradas_de_tabla, entrada);
    }

    return tabla_paginas;
}

int asignar_frame_memoria_fisica(){
    for(int i = 0; i < cantidad_frames; i++){
        if(!bitarray_test_bit(bitmap, i)){ //si esta libre (bit en 0)
            bitarray_set_bit(bitmap, i);   //lo marco como ocupado
            return i;                      //retorno el numero de marco asignado
        }
    }

    //Si no hay ningun marco libre, retorno -1 y hacer algo con este valor
    //log_error(logger, "No hay marcos libres disponibles en memoria.");
    return -1;
}

void liberar_frame_memoria_fisica(int numero_frame){
    if (numero_frame >= 0 && numero_frame < cantidad_frames){
        bitarray_clean_bit(bitmap, numero_frame); //se marca como libre
    }
    else{
        //log_error(logger_memoria, "Se intento liberar un marco inválido: %d", numero_frame);
    }
}
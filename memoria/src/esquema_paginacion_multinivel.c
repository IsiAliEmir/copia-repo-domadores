#include "esquema_paginacion_multinivel.h"

/*------------Procesos------------*/

pthread_mutex_t mutex_lista_pids_memoria;

//Funcion para crear proceso en memoria. Campos importantes PID, PC y Instrucciones.
t_proceso* crear_proceso_en_memoria(int pid, int tamanio, char* archivo, t_log* logger){
    t_proceso* proceso = malloc(sizeof(t_proceso));
    proceso->pid = pid;
    proceso->pc = 0; //Eliminar campo pc de t_pcb de procesos.c
    proceso->tamanio = tamanio; //En memoria, por ahora campo para info nomas
    proceso->tamanio_cant_frames = (tamanio + tam_pagina - 1) / tam_pagina;
    proceso->contador_cant_frames = 0;
    proceso->archivo = string_duplicate(archivo); //EN memoria, por ahora campo para info nomas
    proceso->instrucciones = NULL;

    proceso->cantidad_tablas_pagina = 0;
    proceso->cantidad_niveles_utilidad_tabla = cantidad_niveles;
    proceso->tabla_de_paginas_raiz = crear_tabla_paginas(proceso, logger);

    proceso->metrica_acceso_a_tabla_de_pagina = 0;
    proceso->metrica_instrucciones_solicitadas = 0;
    proceso->metrica_bajadas_a_swap = 0;
    proceso->metrica_subidas_memoria_fisica = 0;
    proceso->metrica_lecturas = 0;
    proceso->metrica_escrituras = 0;

    log_info(logger, "## PID: %d - Proceso Creado - Tamaño: %d", proceso->pid, proceso->tamanio);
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
int obtener_index_frame_libre_memoria_fisica(){
    for (int i = 0; i < cantidad_frames; i++){
        if (!bitarray_test_bit(bitmap, i)){
            return i;} //Entrada libre encontrada
    }

    return -1; //No hay entradas libres
}

void iniciar_tabla_paginas_invertida(){ //Tabla de memoria fisica
    lista_entradas_tabla_paginas_invertida = list_create();
    
    for(int i = 0; i < cantidad_frames; i++){
        t_entrada_tabla_paginas_invertida* entrada = malloc(sizeof(t_entrada_tabla_paginas_invertida));
        entrada->index_frame = i;
        entrada->nro_pagina = -1;
        entrada->bit_presencia = 0;
        entrada->pid_proceso = -1;
        list_add(lista_entradas_tabla_paginas_invertida, entrada);
    }
}


t_tabla_de_paginas* crear_tabla_paginas(t_proceso* proceso, t_log* logger){
    t_tabla_de_paginas* tabla_paginas_raiz = malloc(sizeof(t_tabla_de_paginas));
    tabla_paginas_raiz->entradas_de_tabla = list_create();
    proceso->cantidad_tablas_pagina++;
    tabla_paginas_raiz->indice_nivel = proceso->cantidad_tablas_pagina;

    for(int i = 0; i < entradas_por_tabla; i++){
        t_entrada_de_tabla* entrada = malloc(sizeof(t_entrada_de_tabla));
        entrada->numero_entrada = i; //numero de pagina

        if(proceso->cantidad_niveles_utilidad_tabla == 1){
            if(proceso->contador_cant_frames < proceso->tamanio_cant_frames){
                proceso->contador_cant_frames++;
                //contador_frame_global++;
                //entrada->numero_frame = contador_frame_global;

                entrada->numero_frame = obtener_index_frame_libre_memoria_fisica();
                //log_info(logger, "WASAAAAAA Nro de frame asignado: %d", entrada->numero_frame);
                bitarray_set_bit(bitmap, entrada->numero_frame);
                t_entrada_tabla_paginas_invertida* entrada_tabla_invertida = list_get(lista_entradas_tabla_paginas_invertida, entrada->numero_frame);
                //entrada_tabla_invertida->index_frame = entrada->numero_frame;
                entrada_tabla_invertida->nro_pagina = entrada->numero_entrada;
                entrada_tabla_invertida->bit_presencia = 1;
                entrada_tabla_invertida->pid_proceso = proceso->pid;

            } else{
                entrada->numero_frame = -1; //A las entradas restantes de la tabla de paginas que sobran porque tamanio del proceso no ocupa  todos las paginas, les asigno -1
            }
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
            if(proceso->contador_cant_frames < proceso->tamanio_cant_frames){
                proceso->contador_cant_frames++;
                //contador_frame_global++;
                //entrada->numero_frame = contador_frame_global;

                entrada->numero_frame = obtener_index_frame_libre_memoria_fisica();
                //log_info(logger, "WASAAAAAA Nro de frame asignado: %d", entrada->numero_frame);
                bitarray_set_bit(bitmap, entrada->numero_frame);
                t_entrada_tabla_paginas_invertida* entrada_tabla_invertida = list_get(lista_entradas_tabla_paginas_invertida, entrada->numero_frame);
                //entrada_tabla_invertida->index_frame = entrada->numero_frame;
                entrada_tabla_invertida->nro_pagina = entrada->numero_entrada;
                entrada_tabla_invertida->bit_presencia = 1;
                entrada_tabla_invertida->pid_proceso = proceso->pid;
            } else{
                entrada->numero_frame = -1; //A las entradas restantes de la tabla de paginas que sobran porque tamanio del proceso no ocupa  todos las paginas, les asigno -1
            }
        }
        else{
            entrada->siguiente_nivel = crear_tabla_paginas_recursividad(proceso, niveles_restantes - 1, logger);
        }

        list_add(tabla_paginas->entradas_de_tabla, entrada);
    }

    return tabla_paginas;
}

void liberar_tabla_paginas(t_tabla_de_paginas* tabla, int nivel_actual){
    //if (tabla == NULL) return;

    for (int i = 0; i < list_size(tabla->entradas_de_tabla); i++){
        t_entrada_de_tabla* entrada = list_get(tabla->entradas_de_tabla, i);

        //si no es el ultimo nivel, tiene un siguiente nivel que hay que liberar recursivamente
        if(nivel_actual < cantidad_niveles - 1 && entrada->siguiente_nivel != NULL){
            liberar_tabla_paginas(entrada->siguiente_nivel, nivel_actual + 1);
        }

        free(entrada); //liberar la entrada actual
    }

    list_destroy(tabla->entradas_de_tabla); //liberar la lista (ya se libero cada entrada)
    free(tabla); //liberar la estructura de la tabla misma
}


//Ya no se usa. Era util si el proceso tenia todas las paginas contiguas en memoria fisica
int obtener_frame_inicial(t_tabla_de_paginas* tabla, int niveles_restantes){
    t_entrada_de_tabla* entrada = list_get(tabla->entradas_de_tabla, 0);

    //Pagina de frames
    if (niveles_restantes == 1){
        return entrada->numero_frame;
    //Es pagina de paginas, ciclo hasta encontrar la pagina de frames
    } else{
        return obtener_frame_inicial(entrada->siguiente_nivel, niveles_restantes - 1);
    }
}
//Ya no se usa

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

t_proceso* retornar_proceso_por_pid(int pid){
    t_proceso* proceso_buscado = NULL;
    for (int i = 0; i < list_size(lista_de_pids); i++){
        proceso_buscado = (t_proceso*)list_get(lista_de_pids, i);
        if (proceso_buscado != NULL && proceso_buscado->pid == pid){
            return proceso_buscado;
        }
    }
    return NULL;
}

//t_direccion_fisica* obtener_direccion_fisica(char* paquete_recorrido_hacia_el_frame, t_proceso* proceso){ //Recorrida hacia el frame = direccion logica
void obtener_numero_frame(t_log* logger, t_package* paquete_recorrido_hacia_el_frame, int socket_cliente){ //Recorrida hacia el frame = direccion logica

    t_list* datos_paquete = deserealizar_paquete(paquete_recorrido_hacia_el_frame);
    char* recorrido_hacia_el_frame = (char*)list_get(datos_paquete, 0);
    int pid = *((int *)list_get(datos_paquete, 1));

    t_proceso* proceso = retornar_proceso_por_pid(pid);

    char **array_direccion_separada = string_split(recorrido_hacia_el_frame," ");
    char **entradas_y_desplazamiento = string_array_new();
    int cantidad_partes_direccion = string_array_size(array_direccion_separada) - 1; //Longitud partes direccion logica (sin NULL)

    for(int i = 0; i <= cantidad_partes_direccion; i++){
		string_array_push(&entradas_y_desplazamiento, string_duplicate(array_direccion_separada[i]));}
    string_array_destroy(array_direccion_separada);
    
    //Loggear todo el array completo
    //log_info(logger, "Cantidad partes dirección: %d", cantidad_partes_direccion);
    //for (int j = 0; j <= cantidad_partes_direccion; j++) {
    //    log_info(logger, "Parte [%d]: %s", j, entradas_y_desplazamiento[j]);}
    
    int entradas[cantidad_niveles];
    for(int i = 0; i < cantidad_niveles; i++){
        entradas[i] = atoi(entradas_y_desplazamiento[i]);
        //log_info(logger,"Entrada es %d", entradas[i]);
    }

    t_tabla_de_paginas* tabla_actual = proceso->tabla_de_paginas_raiz;

    for(int i = 0; i < cantidad_niveles - 1; i++){
        t_entrada_de_tabla* entrada = list_get(tabla_actual->entradas_de_tabla, entradas[i]);
        if(!entrada){
            log_error(logger, "Entrada %d inexistente en tabla de paginas", entradas[i]);
            return;
        }
        usleep(retardo_memoria * 1000);
        log_info(logger, "Accedido a tabla de paginas nro: %d Entrada %d", i, entradas[i]);
        tabla_actual = entrada->siguiente_nivel;
        proceso->metrica_acceso_a_tabla_de_pagina++;
    }
    
    usleep(retardo_memoria * 1000);
    int indice_tabla_final = cantidad_niveles - 1;
    log_info(logger, "Accedido a tabla de paginas nro: %d Entrada %d", indice_tabla_final, entradas[indice_tabla_final]);

    t_entrada_de_tabla* entrada_final = list_get(tabla_actual->entradas_de_tabla, entradas[cantidad_niveles - 1]);
    int numero_frame = entrada_final->numero_frame;

    t_package* paquete_numero_marco = crear_paquete(RECIBIR_DIRECCION_FISICA, buffer_vacio());
    agregar_a_paquete(paquete_numero_marco, &numero_frame, sizeof(int));
    enviar_paquete(paquete_numero_marco, socket_cliente);
    eliminar_paquete(paquete_numero_marco);

    list_destroy_and_destroy_elements(datos_paquete, free);
    string_array_destroy(entradas_y_desplazamiento);
}


//Notas: 
//string_iterate_lines(array_direccion_separada, (void*)free);
//free(array_direccion_separada);

//string_iterate_lines(partes, (void*)free);
//free(partes);

//mutex

//Al momento de hacer swap, hare las paginas que esten ocupadas (lo indica el bitmap) y a la vez formen parte de ese proceso por pid
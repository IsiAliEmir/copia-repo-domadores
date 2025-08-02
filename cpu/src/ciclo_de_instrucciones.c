#include "ciclo_de_instrucciones.h"

//El send del paquete que recibe esta funcion lo hara el algoritmo de corto plazo de Kernel
void recibir_proceso_a_ejecutar(t_log* logger, int socket_kernel_dispatch, t_contexto_cpu* cpu){
    log_info(logger, "Recibiendo proceso a ejecutar del kernel.");
    t_package* paquete = recibir_paquete(socket_kernel_dispatch);
    t_list* datos = deserealizar_paquete(paquete);

    if (paquete->codigo_operacion != DISPATCH_PROCESO){
        log_error(logger, "El codigo de operacion es invalido.");
        eliminar_paquete(paquete);
        return;
    }

    //Permite volver de syscalls ejecutadas en Kernel
    cpu->flag_desalojo = 0;
    //Permite que cuando la cpu reciba otro proceso, comience el ciclo de ejecucion de instrucciones de ese proceso
    cpu->flag_fin_programa = 0;

    uint32_t pid = *((uint32_t *)list_get(datos, 0));
    uint32_t pc = *((uint32_t *)list_get(datos, 1));

    cpu->pid = pid;
    cpu->pc = pc;

    eliminar_paquete(paquete);
    list_destroy_and_destroy_elements(datos, free);
}

//Podria desarmarla y renombar obtener_instruccion como fetch()
void fetch(t_log* logger, t_contexto_cpu* cpu, int socket_memoria){
    log_info(logger, "## PID: %d - FETCH - Program Counter: %d", cpu->pid, cpu->pc);
    obtener_intruccion(logger, cpu, socket_memoria);
}

//Pido a memoria una instruccion. Send
//Recibo de memoria una instruccion. Receive
void obtener_intruccion(t_log* logger, t_contexto_cpu* cpu, int socket_memoria){
    log_info(logger, "Solicitando instruccion al programa %d", cpu->pid);

    //Pido a memoria una instruccion
    t_package* request = crear_paquete(OBTENER_INSTRUCCION, buffer_vacio());
    agregar_a_paquete(request, &cpu->pid, sizeof(uint32_t));
    agregar_a_paquete(request, &cpu->pc, sizeof(uint32_t));
    enviar_paquete(request, socket_memoria);
    eliminar_paquete(request);

    //Recibo de memoria una instruccion
    t_package* response = recibir_paquete(socket_memoria);

     //Validacion si el codigo de operacion dice que NO se recibio una instruccion como tal
    if (response->codigo_operacion != INSTRUCCION){
        switch (response->codigo_operacion){
            case PID_NOT_FOUND:
                log_error(logger, "El PID %d no fue encontrado al obtener la instruccion", cpu->pid);
                cpu->flag_desalojo = 1;
                cpu->motivo_desalojo = SEGFAULT;
                break;
            case INSTRUCCION_NOT_FOUND:
                log_error(logger, "La instruccion %d no fue encontrada al obtener la instruccion", cpu->pc);
                cpu->flag_desalojo = 1;
                cpu->motivo_desalojo = SEGFAULT;
                //cpu->fin_de_pseucodigo = 1; //TERMINA LA CPU AL SOBREPASAR EL ULTIMO PC POSIBLE DEL PROCESO
                cpu->flag_fin_programa = 1; //TERMINA LA CPU AL SOBREPASAR EL ULTIMO PC POSIBLE DEL PROCESO
                break;
            default:
                log_error(logger, "El codigo de operacion es invalido al obtener la instruccion");
                //flag_fin_programa = true;
                //flag_desalojo = true;
                //flag_interrupt = true;
                //motivo_desalojo = SEGFAULT;
                break;
        }
        //TODO

        eliminar_paquete(response);
        return;
    }

    t_list* datos = deserealizar_paquete(response);

    char* instruccion = (char*)list_get(datos, 0);
    cpu->instruccion = string_duplicate(instruccion);
    eliminar_paquete(response);
    log_debug(logger, "Se obtuvo la instruccion %s del programa %d", instruccion, cpu->pid);
    //free(instruccion); //creo que el free lo hace el list_destroy_and_destroy_elements(datos, free);
    //free(cpu->instruccion); hecho al terminar el ciclo de esta instruccion
    list_destroy_and_destroy_elements(datos, free);
}


void decode(t_log* logger, t_contexto_cpu* cpu, int socket_memoria){
    char **array_instruccion_separada = string_n_split(cpu->instruccion, 4, " "); //Separa un string por su separador y retorna un array con los strings
	cpu->instruccion_parametros = string_array_new(); //Crea un array de strings vacio

	free(cpu->instruccion); //Libero para almacenar unicamente el primer token de la instruccion
	cpu->instruccion = string_duplicate(array_instruccion_separada[0]);

	int cant_params = string_array_size(array_instruccion_separada) - 1; //Cantidad de parametros de la instruccion, sin contar el primer token ya guardado.
	for(int i = 1; i <= cant_params; i++){
		string_array_push(&cpu->instruccion_parametros, string_duplicate(array_instruccion_separada[i]));
    }
	string_array_destroy(array_instruccion_separada);
    
    //Transformo el String en Enum para usarlo en el execute()
    if (strcmp(cpu->instruccion, "NOOP") == 0){
        cpu->instruccion_tipo = NOOP;}
    
    else if (strcmp(cpu->instruccion, "WRITE") == 0){
        cpu->instruccion_tipo = WRITE;
    
        if(cpu->estado_cache == CACHE_ACTIVADA){
            t_salida_mmu* salida = mmu(logger, cpu, socket_memoria);
            cpu->salida_mmu = salida;
            //free(salida)
            //no hago free de entrada cache porque sino libero una de las entradas de cache
        } else{ //CACHE DESACTIVADA
            t_salida_mmu* salida = mmu(logger, cpu, socket_memoria);
            cpu->salida_mmu = salida;
            //free(salida->direccion_fisica);
            //free(salida);
        }
    }
    
    else if (strcmp(cpu->instruccion, "READ") == 0){
        cpu->instruccion_tipo = READ;
    
        if(cpu->estado_cache == CACHE_ACTIVADA){
            t_salida_mmu* salida = mmu(logger, cpu, socket_memoria);
            cpu->salida_mmu = salida;
            //free(salida)
            //no hago free de entrada cache porque sino libero una de las entradas de cache
        } else{ //CACHE DESACTIVADA
            t_salida_mmu* salida = mmu(logger, cpu, socket_memoria);
            cpu->salida_mmu = salida;
            //free(salida->direccion_fisica);
            //free(salida);
        }
    }

    else if (strcmp(cpu->instruccion, "GOTO") == 0){
        cpu->instruccion_tipo = GOTO;}

    else if (strcmp(cpu->instruccion, "IO") == 0){
        cpu->instruccion_tipo = IO;}

    else if (strcmp(cpu->instruccion, "INIT_PROC") == 0){
        cpu->instruccion_tipo = INIT_PROC;}

    else if (strcmp(cpu->instruccion, "DUMP_MEMORY") == 0){
        cpu->instruccion_tipo = DUMP_MEMORY;}

    else if (strcmp(cpu->instruccion, "EXIT") == 0){
        cpu->instruccion_tipo = EXIT_PROC;}

    else{
        cpu->instruccion_tipo = UNKNOWN_INSTRUCTION;;
        //flag_desalojo = true;
        //motivo_desalojo = SEGFAULT;
    }
}

t_salida_mmu* mmu(t_log* logger, t_contexto_cpu* cpu, int socket_memoria){

    int direccion_logica = atoi(cpu->instruccion_parametros[0]);
    int nro_pagina = floor(direccion_logica / tam_pagina); 
    int desplazamiento = direccion_logica % tam_pagina;

    t_salida_mmu* salida = malloc(sizeof(t_salida_mmu));

    if(cpu->estado_cache == CACHE_ACTIVADA){
        usleep(retardo_cache * 1000);
        salida->entrada_cache = buscar_pagina_en_cache(logger, nro_pagina, socket_memoria, cpu);
        salida->entrada_cache->desplazamiento = desplazamiento; //util para moverme dentro del frame para hacer WRITE en cache
    } else{
        if(cpu->estado_tlb == TLB_ACTIVADA){
            t_entrada_tlb* entrada_tlb = buscar_pagina_en_tlb(logger, nro_pagina, socket_memoria, cpu);

            t_direccion_fisica* direccion_fisica = malloc(sizeof(t_direccion_fisica));
            direccion_fisica->numero_frame = entrada_tlb->frame;
            direccion_fisica->desplazamiento = desplazamiento;

            salida->direccion_fisica = direccion_fisica;
        } else{
            //TLB DESACTIVADA
            //Acceso directo a memoria
            int numero_frame = obtener_numero_de_frame_en_memoria(logger, nro_pagina, socket_memoria, cpu->pid);
            log_info(logger, "LLEGUE NUMERO DE FRAME %d", numero_frame);
            t_direccion_fisica* direccion_fisica = malloc(sizeof(t_direccion_fisica));
            direccion_fisica->numero_frame = numero_frame;
            direccion_fisica->desplazamiento = desplazamiento;

            salida->direccion_fisica = direccion_fisica;
        }
    }

    return salida;
}
//Las entradas de cache se crean al iniciar cache. Por eso no se liberan

//Funcion para acceder directamente a memoria y obtener el frame de acuerdo a las entradas de cada nivel de la tp
int obtener_numero_de_frame_en_memoria(t_log* logger, int numero_pagina, int socket_memoria, int pid_proceso){
    char* entradas_niveles_string = string_new();

    for(int i = 1; i <= cantidad_niveles; i++){
        int entrada_de_cada_nivel = ((int)floor(numero_pagina / pow(entradas_por_tabla, cantidad_niveles - i))) % entradas_por_tabla;
        char* entrada_de_un_nivel_string = string_itoa(entrada_de_cada_nivel);
        string_append(&entradas_niveles_string, entrada_de_un_nivel_string);
        if(i < cantidad_niveles){
            string_append(&entradas_niveles_string, " "); }
        free(entrada_de_un_nivel_string);
    }
    //Oportunidad de mejora hacer un vector de ints y enviar cada campo con un for del tamanio

    log_info(logger, "Entradas a cada nivel: %s", entradas_niveles_string);
    t_package* paquete_recorrido_hacia_el_frame = crear_paquete(OBTENER_DIRECCION_FISICA, buffer_vacio());
    agregar_a_paquete(paquete_recorrido_hacia_el_frame, entradas_niveles_string, string_length(entradas_niveles_string) + 1);
    agregar_a_paquete(paquete_recorrido_hacia_el_frame, &pid_proceso, sizeof(int));
    enviar_paquete(paquete_recorrido_hacia_el_frame, socket_memoria);
    eliminar_paquete(paquete_recorrido_hacia_el_frame);
    free(entradas_niveles_string);

    t_package* paquete_direccion_fisica = recibir_paquete(socket_memoria);
    t_list* datos = deserealizar_paquete(paquete_direccion_fisica);
    int numero_frame = *((int *)list_get(datos, 0));
    //log_info(logger, "Numero de frame recibido: %d", numero_frame);
    log_info(logger, "PID: %d - OBTENER MARCO - Página: %d - Marco: %d", pid_proceso, numero_pagina, numero_frame);
    eliminar_paquete(paquete_direccion_fisica);
    list_destroy_and_destroy_elements(datos, free);

    return numero_frame;
}

/*
char* recibir_contenido_frame(int socket_memoria){
    t_package* paquete_request = crear_paquete(SOLICITAR_CONTENIDO_FRAME, buffer_vacio());
    enviar_paquete(paquete_request, socket_memoria);
    eliminar_paquete(paquete_request);

    t_package* paquete_respuesta = recibir_paquete(socket_memoria);
    t_list* datos_contenido_frame = deserealizar_paquete(paquete_respuesta);
    char* contenido_frame_deserealizado = (char*)list_get(datos_contenido_frame, 0);

    char* contenido_frame = malloc(tam_pagina);
    contenido_frame = contenido_frame_deserealizado;

    //list destroy
    //eliminar_paquete(paquete_respuesta)
    return  contenido_frame; //el que lo use que lo libere
}
*/

void recibir_contenido_frame(int socket_memoria, t_entrada_cache* entrada){
    t_package* paquete_request = crear_paquete(SOLICITAR_CONTENIDO_FRAME, buffer_vacio());
    agregar_a_paquete(paquete_request, &entrada->frame_en_memoria, sizeof(int));
    agregar_a_paquete(paquete_request, &entrada->pid, sizeof(int));
    enviar_paquete(paquete_request, socket_memoria);
    eliminar_paquete(paquete_request);

    t_package* paquete_respuesta = recibir_paquete(socket_memoria);
    t_list* datos_contenido_frame = deserealizar_paquete(paquete_respuesta);
    char* contenido_frame_deserealizado = (char*)list_get(datos_contenido_frame, 0);

    void* direccion_en_cache = entrada->contenido;
    memcpy(direccion_en_cache, contenido_frame_deserealizado , tam_pagina + 1); //tam_pagina + 1? es un char*

    list_destroy_and_destroy_elements(datos_contenido_frame, free);
    eliminar_paquete(paquete_respuesta);
}

void actualizar_frame_en_memoria(t_log* logger, int socket_memoria, t_entrada_cache* entrada_a_reemplazar){
    t_package* request = crear_paquete(ACTUALIZAR_FRAME_COMPLETO, buffer_vacio());
    agregar_a_paquete(request, &entrada_a_reemplazar->frame_en_memoria, sizeof(int));
    agregar_a_paquete(request, &entrada_a_reemplazar->pid,  sizeof(int));
    agregar_a_paquete(request, entrada_a_reemplazar->contenido, tam_pagina + 1);
    enviar_paquete(request, socket_memoria);
    eliminar_paquete(request);

    t_package* response = recibir_paquete(socket_memoria);
    op_code respuesta = response->codigo_operacion;
    eliminar_paquete(response);

    if(respuesta == OK_MEMORIA){
        log_info(logger, "PID: %d - Memory Update - Página: %d - Frame: %d", entrada_a_reemplazar->pid, entrada_a_reemplazar->pagina, entrada_a_reemplazar->frame_en_memoria);
    } else{
        log_info(logger, "Error al intentar actualizar frame en memoria. PID: %d - Página: %d - Frame: %d", entrada_a_reemplazar->pid, entrada_a_reemplazar->pagina, entrada_a_reemplazar->frame_en_memoria);
    }
}


void iniciar_cache(){
    lista_entradas_cache = list_create();
    bitmap_cache_mem = calloc(entradas_cache, sizeof(char)); //cant entradas tlb, 1 bit para cada entrada
    bitmap_cache = bitarray_create_with_mode(bitmap_cache_mem, entradas_cache, LSB_FIRST);

    for(int i = 0; i < entradas_cache; i++){
        t_entrada_cache* entrada_cache = malloc(sizeof(t_entrada_cache));
        entrada_cache->indice_nro_entrada = i;
        entrada_cache->pid = -1;
        entrada_cache->pagina = -1;
        entrada_cache->frame_en_memoria = -1;
        //entrada_cache->contenido = malloc(tam_pagina + 1);
        //memset(entrada_cache->contenido, 0, tam_pagina + 1);
        entrada_cache->contenido = calloc(1, tam_pagina + 1);
        memset(entrada_cache->contenido, 0, tam_pagina + 1);
        entrada_cache->bit_uso = 1; //Segun la teoria el bit de uso empieza en 1
        entrada_cache->bit_modificado = 0; //0 indica que no fue modificado
        list_add(lista_entradas_cache, entrada_cache);
    }

    return;
}

op_code setear_estado_cache(){
    if(entradas_cache == 0){
        return CACHE_DESACTIVADA;
    } else if(entradas_cache > 0){
        return CACHE_ACTIVADA;
    }

    return CACHE_DESACTIVADA; //Por warnings
}

int obtener_indice_entrada_libre_cache(){
    for (int i = 0; i < entradas_cache; i++){
        if (!bitarray_test_bit(bitmap_cache, i)){
            return i;} //Entrada libre encontrada
    }

    return -1; //No hay entradas libres
}

t_entrada_cache* encontrar_entrada_con_numero_pagina_en_cache(int numero_pagina_buscada){
    t_entrada_cache* entrada_buscada = NULL;
    for (int i = 0; i < list_size(lista_entradas_cache); i++){
        entrada_buscada = list_get(lista_entradas_cache, i);
        if (entrada_buscada != NULL && entrada_buscada->pagina == numero_pagina_buscada){
            return entrada_buscada;
        }
    }
    return NULL;
}

t_entrada_cache* seleccionar_entrada_a_reemplazar_segun_algoritmo_cache(t_contexto_cpu* cpu){
    if(strcmp(reemplazo_cache, "CLOCK") == 0) {
        return reemplazar_en_cache_con_clock(cpu);
    } else if(strcmp(reemplazo_cache, "CLOCK-M") == 0) {
        return reemplazar_en_cache_con_clock_modificado(cpu);
    } else return NULL;
}

t_entrada_cache* reemplazar_en_cache_con_clock(t_contexto_cpu* cpu){
    while(1){
        t_entrada_cache* entrada = list_get(lista_entradas_cache, cpu->puntero_clock);

        if (entrada->bit_uso == 0){
            //entrada con bit de uso en 0. Es la que se reemplazara
            return entrada;
        } else{
            //segunda oportunidad: se pone en 0 y se sigue
            entrada->bit_uso = 0;
        }

        // Avanzamos el puntero del reloj
        cpu->puntero_clock = (cpu->puntero_clock + 1) % entradas_cache; //permite ciclar unicamente desde la entrada 0 hasta el n entradas de cache
    }
}

t_entrada_cache* reemplazar_en_cache_con_clock_modificado(t_contexto_cpu* cpu){
    
    //while(1){
        //Primera vuelta. Busco entradas con bit_uso 0 y bit_modificado 0. No se modifican bits en esta vuelta
        for(int i = 0; i < entradas_cache; i++){
            t_entrada_cache* entrada = list_get(lista_entradas_cache, cpu->puntero_clock);

            if (entrada->bit_uso == 0 && entrada->bit_modificado == 0){
                return entrada;
            }
            cpu->puntero_clock = (cpu->puntero_clock + 1) % entradas_cache;
        }

        //Segunda vuelta. Busco entradas con bit_uso 0 y bit_modificado 1. Modificar bit uso a 0 de paginas que no cumplan al recorrer la vuelta
        for(int i = 0; i < entradas_cache; i++){
            t_entrada_cache* entrada = list_get(lista_entradas_cache, cpu->puntero_clock);

            if (entrada->bit_uso == 0 && entrada->bit_modificado == 1){
                return entrada;
            } else{
                entrada->bit_uso = 0;
            }
            cpu->puntero_clock = (cpu->puntero_clock + 1) % entradas_cache;
        }

        //3er paso: Repetir paso 1 y paso 2. En la 4ta vuelta si o si se retorna una entrada a reemplazar
        return reemplazar_en_cache_con_clock_modificado(cpu);
    //}
}

t_entrada_cache* buscar_pagina_en_cache(t_log* logger, int numero_pagina_buscada, int socket_memoria, t_contexto_cpu* cpu){
    t_entrada_cache* entrada_de_la_pagina = encontrar_entrada_con_numero_pagina_en_cache(numero_pagina_buscada);

    if(entrada_de_la_pagina == NULL){//no la encontre en cache
        log_info(logger, "PID: %d - Cache Miss - Pagina: %d", cpu->pid, numero_pagina_buscada);

        if(cpu->estado_tlb == TLB_ACTIVADA){//si tlb esta activada
            //busco frame en tlb
            t_entrada_tlb* entrada_tlb = buscar_pagina_en_tlb(logger, numero_pagina_buscada, socket_memoria, cpu);
            //int pagina_desde_tlb = entrada_tlb->pagina;
            //int frame_memoria_desde_tlb ->frame_en_memoria = entrada_tlb->frame;
            int indice_entrada_libre = obtener_indice_entrada_libre_cache();
            //cargo entrada en cache
            if(indice_entrada_libre == -1){//-no hay espacio libre en bitmap
                t_entrada_cache* entrada_a_reemplazar = seleccionar_entrada_a_reemplazar_segun_algoritmo_cache(cpu);
                
                //Actualizar a memoria el frame a reemplazar si la entrada fue modificada
                if(entrada_a_reemplazar->bit_modificado == 1){
                    actualizar_frame_en_memoria(logger, socket_memoria, entrada_a_reemplazar);
                }

                entrada_a_reemplazar->pid = cpu->pid;
                entrada_a_reemplazar->pagina = entrada_tlb->pagina;
                entrada_a_reemplazar->frame_en_memoria = entrada_tlb->frame;
                recibir_contenido_frame(socket_memoria, entrada_a_reemplazar);
                entrada_a_reemplazar->bit_modificado = 0; //como se trata de una nueva entrada, reestablezco el bit de modificado
                //log_info(logger, "Valor: %.*s", tam_pagina + 1, entrada_a_reemplazar->contenido);
                log_info(logger, "PID: %d - Cache Add - Pagina: %d", cpu->pid, entrada_a_reemplazar->pagina);
                return entrada_a_reemplazar;
            } else{//-hay espacio libre en bitmap
                t_entrada_cache* entrada = list_get(lista_entradas_cache, indice_entrada_libre);
                entrada->pid = cpu->pid;
                entrada->pagina = entrada_tlb->pagina;
                entrada->frame_en_memoria = entrada_tlb->frame;
                recibir_contenido_frame(socket_memoria, entrada);
                //log_info(logger, "Valor: %.*s", tam_pagina + 1, entrada->contenido);
                log_info(logger, "PID: %d - Cache Add - Pagina: %d", cpu->pid, entrada->pagina);
                bitarray_set_bit(bitmap_cache, indice_entrada_libre);
                return entrada;
            }
        }
        else if(cpu->estado_tlb == TLB_DESACTIVADA){//si tlb esta desactivada
            //cargo entrada en cache
            int indice_entrada_libre = obtener_indice_entrada_libre_cache();
            if(indice_entrada_libre == -1){//-no hay espacio libre en bitmap
                t_entrada_cache* entrada_a_reemplazar = seleccionar_entrada_a_reemplazar_segun_algoritmo_cache(cpu);

                //Actualizar a memoria el frame a reemplazar si la entrada fue modificada
                if(entrada_a_reemplazar->bit_modificado == 1){
                    actualizar_frame_en_memoria(logger, socket_memoria, entrada_a_reemplazar);
                }

                entrada_a_reemplazar->pid = cpu->pid;
                entrada_a_reemplazar->pagina = numero_pagina_buscada;
                entrada_a_reemplazar->frame_en_memoria = obtener_numero_de_frame_en_memoria(logger, numero_pagina_buscada, socket_memoria, cpu->pid); 
                recibir_contenido_frame(socket_memoria, entrada_a_reemplazar);
                entrada_a_reemplazar->bit_modificado = 0; //como se trata de una nueva entrada, reestablezco el bit de modificado
                //log_info(logger, "Valor: %.*s", tam_pagina + 1, entrada_a_reemplazar->contenido);
                log_info(logger, "PID: %d - Cache Add - Pagina: %d", cpu->pid, entrada_a_reemplazar->pagina);
                return entrada_a_reemplazar;
            } else{//-hay espacio libre en bitmap
                t_entrada_cache* entrada = list_get(lista_entradas_cache, indice_entrada_libre);
                entrada->pid = cpu->pid;
                entrada->pagina = numero_pagina_buscada;
                entrada->frame_en_memoria = obtener_numero_de_frame_en_memoria(logger, numero_pagina_buscada, socket_memoria, cpu->pid);
                recibir_contenido_frame(socket_memoria, entrada);
                //log_info(logger, "Valor: %.*s", tam_pagina + 1, entrada->contenido);
                log_info(logger, "PID: %d - Cache Add - Pagina: %d", cpu->pid, entrada->pagina);
                bitarray_set_bit(bitmap_cache, indice_entrada_libre);
                return entrada;
            }
        }
        return NULL; //Solo para quitar el warning del compilador

    } else{// la encontre en cache
        log_info(logger, "PID: %d - Cache Hit - Pagina: %d", cpu->pid, entrada_de_la_pagina->pagina);
        return entrada_de_la_pagina;
    }
}

void iniciar_tlb(){
    lista_entradas_tlb = list_create();
    bitmap_tlb_mem = calloc(entradas_tlb, sizeof(char)); //cant entradas tlb, 1 bit para cada entrada
    bitmap_tlb = bitarray_create_with_mode(bitmap_tlb_mem, entradas_tlb, LSB_FIRST);

    for(int i = 0; i < entradas_tlb; i++){
        t_entrada_tlb* entrada_tlb = malloc(sizeof(t_entrada_tlb));
        //entrada_tlb->indice = i;
        entrada_tlb->pid = -1;
        entrada_tlb->pagina = -1;
        entrada_tlb->frame = -1; //necesario bitmap?
        entrada_tlb->timestamp = NULL;
        list_add(lista_entradas_tlb, entrada_tlb);
    }

    return;
}

op_code setear_estado_tlb(){
    if(entradas_tlb == 0){
        return TLB_DESACTIVADA;
    } else if(entradas_tlb > 0){
        return TLB_ACTIVADA;
    }

    return TLB_DESACTIVADA; //Por warnings
}

int obtener_indice_entrada_libre_tlb(){
    for (int i = 0; i < entradas_tlb; i++){
        if (!bitarray_test_bit(bitmap_tlb, i)){
            return i;} //Entrada libre encontrada
    }

    return -1; //No hay entradas libres
}

t_entrada_tlb* encontrar_entrada_con_numero_pagina_en_tlb(int numero_pagina_buscada){
    t_entrada_tlb* entrada_buscada = NULL;
    for (int i = 0; i < list_size(lista_entradas_tlb); i++){
        entrada_buscada = list_get(lista_entradas_tlb, i);
        if (entrada_buscada != NULL && entrada_buscada->pagina == numero_pagina_buscada){
            return entrada_buscada;
        }
    }
    return NULL;
}

t_entrada_tlb* seleccionar_entrada_a_reemplazar_segun_algoritmo_tlb(){
    if(strcmp(reemplazo_tlb, "FIFO") == 0) {
        return reemplazar_en_tlb_con_fifo();
    } else if(strcmp(reemplazo_tlb, "LRU") == 0) {
        return reemplazar_en_tlb_con_lru();
    } else return NULL;
}

//Hacer funcion para detner todos los timers con un for

t_entrada_tlb* mayor_timestamp(void* a, void* b) {
    t_entrada_tlb* entrada1 = (t_entrada_tlb*) a;
    t_entrada_tlb* entrada2 = (t_entrada_tlb*) b;
    //Haria falta detener los cronometros de toda la lista para hacer la comparacion ese momento exacto?
    return temporal_gettime(entrada1->timestamp) >= temporal_gettime(entrada2->timestamp) ? entrada1 : entrada2;
}

t_entrada_tlb* reemplazar_en_tlb_con_fifo(){
    t_entrada_tlb* entrada_a_reemplazar = list_get_maximum(lista_entradas_tlb, (void*)mayor_timestamp);
    temporal_destroy(entrada_a_reemplazar->timestamp); //hacer fuera del algoritmo?
    entrada_a_reemplazar->timestamp = temporal_create(); //hacer fuera del algoritmo?
    return entrada_a_reemplazar;
}

//lru tambien utiliza la entrada con mayor timestamp, lo que se diferencia es que el cronometro tambien se reinicia con cada acceso, no solo con la carga
t_entrada_tlb* reemplazar_en_tlb_con_lru(){
    t_entrada_tlb* entrada_a_reemplazar = list_get_maximum(lista_entradas_tlb, (void*)mayor_timestamp);
    temporal_destroy(entrada_a_reemplazar->timestamp); //hacer fuera del algoritmo? depende si solo se usa para fifo o no
    entrada_a_reemplazar->timestamp = temporal_create(); //hacer fuera del algoritmo?
    return entrada_a_reemplazar;
}
//oportunidad de mejora, fifo y lru son iguales. varia cuando se reinicia el cronometro


t_entrada_tlb* buscar_pagina_en_tlb(t_log* logger, int numero_pagina_buscada, int socket_memoria, t_contexto_cpu* cpu){
    t_entrada_tlb* entrada_de_la_pagina = encontrar_entrada_con_numero_pagina_en_tlb(numero_pagina_buscada);

    if(entrada_de_la_pagina == NULL){//no la encontre en tlb
        log_info(logger, "PID: %d - TLB MISS - Pagina: %d", cpu->pid, numero_pagina_buscada);
        int indice_entrada_libre = obtener_indice_entrada_libre_tlb();
        if(indice_entrada_libre == -1){ //Todas las entradas ocupadas
            t_entrada_tlb* entrada_a_reemplazar = seleccionar_entrada_a_reemplazar_segun_algoritmo_tlb();
            entrada_a_reemplazar->pid = cpu->pid;
            entrada_a_reemplazar->pagina = numero_pagina_buscada; 
            entrada_a_reemplazar->frame = obtener_numero_de_frame_en_memoria(logger, numero_pagina_buscada, socket_memoria, cpu->pid);
            //no hace falta marcar el bit porque al haber estado todas las entradas ocupadas, figuraban ocupadas en el bitmap
            return entrada_a_reemplazar;
        } else{//Hay al menos una entrada desocupada
            t_entrada_tlb* entrada = list_get(lista_entradas_tlb, indice_entrada_libre);
            entrada->pid = cpu->pid;
            entrada->pagina = numero_pagina_buscada;
            entrada->frame = obtener_numero_de_frame_en_memoria(logger, numero_pagina_buscada, socket_memoria, cpu->pid);
            entrada->timestamp = temporal_create();
            //marco como ocupado
            bitarray_set_bit(bitmap_tlb, indice_entrada_libre);
            return entrada;
        }
    } else{
        log_info(logger, "PID: %d - TLB HIT - Pagina: %d", cpu->pid, entrada_de_la_pagina->pagina);
        //lru reinicia timestamp con cada acceso (ademas de reiniciar en la carga)
        if(strcmp(reemplazo_tlb, "LRU") == 0){
            temporal_destroy(entrada_de_la_pagina->timestamp);
            entrada_de_la_pagina->timestamp = temporal_create();
        }

        return entrada_de_la_pagina;
    }
}

//Notas
//Calculo la pagina

//Pregunto si Cache esta funcionando

//Esta funcionando
//Hago operaciones en CACHE:
//Si la pagina no esta en CACHE, utilizo TLB para acceder al frame directamente y traerme el contenido. Sino seran 2 accesos a memoria: preguntar frame y traerme contenido
//Si esta en cache, actualizo la de cache.

//ANTES DE REEMPLAZAR UNA PAGINA DE CACHE PREGUNTO SU FUE MODIFICADA RESPECTO A MEMORIA. SI SI, Envio cambios a memoria ppal

//Pregunto si TLB esta funcionando

//Esta funcionando
//Pregunto si alguna entrada de tlb tiene a esa pagina

//TLB_HIT: Devuelvo numero de frame
//TLB_MISS: Consulto a memoria. Agrego pagina con nro de frame a una entrada. Si todas estan ocupadas, utilizo algoritmo para elegir cual reemplazar


void execute(t_log* logger, t_contexto_cpu* cpu, int socket_memoria){
    switch(cpu->instruccion_tipo){
        case NOOP:
            log_info(logger, "## PID: %d - Ejecutando: %s", cpu->pid, cpu->instruccion);
            noop();
            break;
        case WRITE:
            log_info(logger, "## PID: %d - Ejecutando: %s - %s %s", cpu->pid, cpu->instruccion, cpu->instruccion_parametros[0], cpu->instruccion_parametros[1]);
            write_mem(logger, cpu, socket_memoria);
            break;
        case READ:
            log_info(logger, "## PID: %d - Ejecutando: %s - %s %s", cpu->pid, cpu->instruccion, cpu->instruccion_parametros[0], cpu->instruccion_parametros[1]);
            read_mem(logger, cpu, socket_memoria);
            break;
        case GOTO:
            log_info(logger, "## PID: %d - Ejecutando: %s - %s", cpu->pid, cpu->instruccion, cpu->instruccion_parametros[0]);
            go_to(cpu);
            break;
        case IO:
            log_info(logger, "## PID: %d - Ejecutando: %s - %s %s", cpu->pid, cpu->instruccion, cpu->instruccion_parametros[0], cpu->instruccion_parametros[1]);
            desalojar_cpu(cpu, M_IO);
            break;
        case INIT_PROC:
            log_info(logger, "## PID: %d - Ejecutando: %s - %s %s", cpu->pid, cpu->instruccion, cpu->instruccion_parametros[0], cpu->instruccion_parametros[1]);
            desalojar_cpu(cpu, M_INIT_PROC);
            break;
        case DUMP_MEMORY:
            log_info(logger, "## PID: %d - Ejecutando: %s", cpu->pid, cpu->instruccion);
            desalojar_cpu(cpu, M_DUMP_MEMORY);
            break;
        case EXIT_PROC:
            log_info(logger, "## PID: %d - Ejecutando: %s", cpu->pid, cpu->instruccion);
            desalojar_cpu(cpu, M_EXIT);
            break;
        default:
            desalojar_cpu(cpu, SEGFAULT);
            break;
    }

    //GOTO No debe incrementar el PC en 1. Hasta implementar la instruccion, quitarlo momentaneamente del archivo de pseudocodigo
    if(cpu->instruccion_tipo != GOTO){
        cpu->pc++;
    }
}

//Los check_desalojo son Syscalls, devuelven el control a Kernel. Ponen la bandera en true para poder salir del do_while de CPU.

/*Instrucciones propiamente dichas*/
void noop(){}

void write_mem(t_log* logger, t_contexto_cpu* cpu, int socket_memoria){
    //log_info(logger, "## PID: %d - Accion: ESCRIBIR - Direccion Fisica: %d%d - Valor: %s", cpu->pid, cpu->salida_mmu->direccion_fisica->numero_frame, cpu->salida_mmu->direccion_fisica->desplazamiento, cpu->instruccion_parametros[1]);
    //Mover log dentro de cada if
    //TODO: Log pide solamente de memoria, osea seria unificar al principio en write y read el log como esta arriba

    if(cpu->estado_cache == CACHE_ACTIVADA){
        void* direccion_en_cache = cpu->salida_mmu->entrada_cache->contenido + cpu->salida_mmu->entrada_cache->desplazamiento;
        //void* direccion_en_cache = entrada->contenido + desplazamiento
        memcpy(direccion_en_cache, cpu->instruccion_parametros[1], string_length(cpu->instruccion_parametros[1]) + 1);
        log_info(logger, "## PID: %d - Accion: ESCRIBIR - Entrada de CACHE Nro. %d desplazamiento %d - Valor: %s", cpu->pid, cpu->salida_mmu->entrada_cache->indice_nro_entrada, cpu->salida_mmu->entrada_cache->desplazamiento, cpu->instruccion_parametros[1]);
        //log_info(logger, "Se escribió '%s' en la entrada de cache, desplazamiento %d", cpu->instruccion_parametros[1], cpu->salida_mmu->entrada_cache->desplazamiento);
        cpu->salida_mmu->entrada_cache->bit_modificado = 1; //me sirve para saber si actualizo o no memoria al querer reemplazar esta entrada por otra en cache

    } else{ //CACHE DESACTIVADA
        t_package* request = crear_paquete(WRITE_MEM, buffer_vacio());
        agregar_a_paquete(request, &cpu->pid, sizeof(uint32_t));
        agregar_a_paquete(request, &cpu->salida_mmu->direccion_fisica->numero_frame, sizeof(uint32_t));
        agregar_a_paquete(request, &cpu->salida_mmu->direccion_fisica->desplazamiento, sizeof(uint32_t));
        agregar_a_paquete(request, cpu->instruccion_parametros[1], string_length(cpu->instruccion_parametros[1]) + 1);
        enviar_paquete(request, socket_memoria);
        eliminar_paquete(request);

        t_package* response = recibir_paquete(socket_memoria);
        log_info(logger, "## PID: %d - Accion: ESCRIBIR - Direccion Fisica: %d%d - Valor: %s", cpu->pid, cpu->salida_mmu->direccion_fisica->numero_frame, cpu->salida_mmu->direccion_fisica->desplazamiento, cpu->instruccion_parametros[1]);
        eliminar_paquete(response);
        free(cpu->salida_mmu->direccion_fisica);
    }

    free(cpu->salida_mmu);
}

void read_mem(t_log* logger, t_contexto_cpu* cpu, int socket_memoria){
    if(cpu->estado_cache == CACHE_ACTIVADA){
        void* direccion_en_cache = cpu->salida_mmu->entrada_cache->contenido + cpu->salida_mmu->entrada_cache->desplazamiento;
        
        int tamanio_valor_leido = atoi(cpu->instruccion_parametros[1]) + 1; //el '\0' del char*
        char* valor_leido = malloc(tamanio_valor_leido);
        memcpy(valor_leido, direccion_en_cache, tamanio_valor_leido);
        log_info(logger, "## PID: %d - Accion: LEER - Entrada de CACHE Nro. %d desplazamiento %d - Valor: %s", cpu->pid, cpu->salida_mmu->entrada_cache->indice_nro_entrada, cpu->salida_mmu->entrada_cache->desplazamiento, valor_leido);
        free(valor_leido);

    } else{ //CACHE DESACTIVADA
        t_package* request = crear_paquete(READ_MEM, buffer_vacio());
        agregar_a_paquete(request, &cpu->pid, sizeof(uint32_t));
        agregar_a_paquete(request, &cpu->salida_mmu->direccion_fisica->numero_frame, sizeof(uint32_t));
        agregar_a_paquete(request, &cpu->salida_mmu->direccion_fisica->desplazamiento, sizeof(uint32_t));
        int tamanio_valor_leido = atoi(cpu->instruccion_parametros[1]) + 1; //el '\0' del char*
        agregar_a_paquete(request, &tamanio_valor_leido, sizeof(int));
        enviar_paquete(request, socket_memoria);
        eliminar_paquete(request);

        t_package* response = recibir_paquete(socket_memoria);
        t_list* datos_valor_leido = deserealizar_paquete(response);
        char* valor_leido = (char*)list_get(datos_valor_leido, 0);
        log_info(logger, "## PID: %d - Accion: LEER - Direccion Fisica: %d%d - Valor: %s", cpu->pid, cpu->salida_mmu->direccion_fisica->numero_frame, cpu->salida_mmu->direccion_fisica->desplazamiento, valor_leido);
        //tmb dice que ademas de loguear, lo imprime por pantalla, que onda eso?
        eliminar_paquete(response);
        list_destroy_and_destroy_elements(datos_valor_leido, free);
        free(cpu->salida_mmu->direccion_fisica);
    }

    free(cpu->salida_mmu);
}

void go_to(t_contexto_cpu* cpu){
    int nuevo_pc = atoi(cpu->instruccion_parametros[0]);
    cpu->pc = nuevo_pc;
}

void desalojar_cpu(t_contexto_cpu* cpu, t_motivo_desalojo motivo_desalojo){
    cpu->flag_desalojo = 1; //en realidad INIT_PROC no desaloja pero si retorna a kernel
    cpu->motivo_desalojo = motivo_desalojo;

    if(motivo_desalojo == M_EXIT){
        cpu->flag_fin_programa = 1;
    }
}

//Envio de desalojo a Kernel
void comunicar_desalojo_a_kernel(t_contexto_cpu* cpu, int socket_kernel){

    char *primer_parametro = NULL;
    char *segundo_parametro = NULL;

    t_package* paquete = crear_paquete(MOTIVO_DESALOJO, buffer_vacio());
    agregar_a_paquete(paquete, &cpu->pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, &cpu->pc, sizeof(uint32_t));
    agregar_a_paquete(paquete, &cpu->motivo_desalojo, sizeof(t_motivo_desalojo));
    agregar_a_paquete(paquete, &cpu->flag_interrupt_srt, sizeof(int));

    switch(cpu->motivo_desalojo){
        case M_IO:
            log_warning(logger_cpu, "Motivo de desalojo de (%d): IO.", cpu->pid);
            primer_parametro = string_duplicate(cpu->instruccion_parametros[0]);
            segundo_parametro = string_duplicate(cpu->instruccion_parametros[1]);
            agregar_a_paquete(paquete, primer_parametro, string_length(primer_parametro) + 1);
            agregar_a_paquete(paquete, segundo_parametro, string_length(segundo_parametro) + 1);
            break;
        case M_INIT_PROC:
            log_warning(logger_cpu, "Motivo de desalojo de (%d): INIT_PROC.", cpu->pid);
            primer_parametro = string_duplicate(cpu->instruccion_parametros[0]);
            segundo_parametro = string_duplicate(cpu->instruccion_parametros[1]);
            agregar_a_paquete(paquete, primer_parametro, string_length(primer_parametro) + 1);
            agregar_a_paquete(paquete, segundo_parametro, string_length(segundo_parametro) + 1);
            break;
        default:
            log_warning(logger_cpu, "Motivo de desalojo de (%d): otro.", cpu->pid);
            break;
    }
    
    enviar_paquete(paquete, socket_kernel);

    eliminar_paquete(paquete);
    if (primer_parametro != NULL)
        free(primer_parametro);
    if (segundo_parametro != NULL)
        free(segundo_parametro);

}

void limpiar_contexto_cpu(t_contexto_cpu* cpu){
    cpu->instruccion_tipo = UNKNOWN_INSTRUCTION;
    if(cpu->instruccion != NULL){
        free(cpu->instruccion);
        cpu->instruccion = NULL;
    }
    
    if(cpu->instruccion_parametros != NULL){
        string_array_destroy(cpu->instruccion_parametros);
        cpu->instruccion_parametros = NULL;
    }
}


void check_interrupt(t_log* logger, t_contexto_cpu* cpu)
{
    if(flag_global_interrupt == 1)
    {
        if(cpu->flag_desalojo == 1) //syscall
        {
            if(cpu->motivo_desalojo == M_INIT_PROC)
            {
                cpu->flag_interrupt_srt = 1;
                cpu->motivo_desalojo = M_INTERRUPT;
                log_warning(logger, "Registrada interrupción SRT.");
            } 
            else
            {
                cpu->flag_interrupt_srt = 0;
                log_warning(logger, "Registrada interrupción SRT, pero ignorada por syscall previa (ya desalojante).");
            }
        }
        else //no syscall
        {
            cpu->flag_interrupt_srt = 1;
            cpu->motivo_desalojo = M_INTERRUPT;
            log_warning(logger, "Registrada interrupción SRT.");
        }
    }
}

//flag_global_interrupt

//syscall pero no desaloja el proceso
//demas syscalls que ya desalojan el proceso, no hace falta el M_INTERRUPT de kernel
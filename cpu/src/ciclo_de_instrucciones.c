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

        eliminar_paquete(response);
        return;
    }

    t_list* datos = deserealizar_paquete(response);

    char* instruccion = (char*)list_get(datos, 0);
    cpu->instruccion = string_duplicate(instruccion);
    list_destroy(datos);
    //Seria mejor list_destroy_and all elements?
    eliminar_paquete(response);
    log_debug(logger, "Se obtuvo la instruccion %s del programa %d", instruccion, cpu->pid);
    free(instruccion);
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
        //log_info(logger,"WRITEEEEEEEEEEEEEE parametro %s", cpu->instruccion_parametros[0]);
        //log_info(logger,"SEGUNDO PARAMETROOOOOO %s", cpu->instruccion_parametros[1]);
        cpu->direccion_fisica = mmu(logger, cpu->instruccion_parametros[0], socket_memoria, cpu->pid);
        //log_info(logger,"ACA WRITE frame: %d desplazamiento: %d",cpu->direccion_fisica->numero_frame, cpu->direccion_fisica->desplazamiento);
        }
    
    else if (strcmp(cpu->instruccion, "READ") == 0){
        cpu->instruccion_tipo = READ;
        //log_info(logger,"REAAAAAAAAAAAAD parametro %s", cpu->instruccion_parametros[0]);
        cpu->direccion_fisica = mmu(logger, cpu->instruccion_parametros[0], socket_memoria, cpu->pid);
        //log_info(logger,"ACA READ frame: %d desplazamiento: %d",cpu->direccion_fisica->numero_frame, cpu->direccion_fisica->desplazamiento);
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

t_direccion_fisica* mmu(t_log* logger, char* direccion_logica_string, int socket_memoria, int pid_proceso){
    int direccion_logica = atoi(direccion_logica_string);

    /*
    if(entradas_cache == 0){
        cpu->flag_cache = DESHABILITADA;
    } else{
        cpu->flag_cache = HABILITADA;
        return "cache_habilitada";// Considero que si mmu devuelve -1 realizo las operaciones en cache
    }
    */

    int nro_pagina = floor(direccion_logica / tam_pagina); //util para los calculos
    
    /*
    if(entradas_tlb == 0){ //TLB DESHABILITADA
        cpu->flag_tlb = DESHABILITADA;
    } else{
        //op_code respuesta = busco_informacion_tlb(nro_pagina);
        //if(respuesta == TLB_HIT){
        //  return direccion_fisica;
        //} else if(respuesta == TLB_MISS){
            //hago la logica de abajo para acceder a ese frame
            //me guardo la direccion fisica del frame en tlb
        //         
        //}
    }
    */

    //Calculo del índice en cada nivel de la tabla de páginas
    char* entradas_niveles_string = string_new();

    for(int i = 1; i <= cantidad_niveles; i++){
        int entrada_de_cada_nivel = ((int)floor(nro_pagina / pow(entradas_por_tabla, cantidad_niveles - i))) % entradas_por_tabla;
        char* entrada_de_un_nivel_string = string_itoa(entrada_de_cada_nivel);
        string_append(&entradas_niveles_string, entrada_de_un_nivel_string);
        if(i < cantidad_niveles){
            string_append(&entradas_niveles_string, " ");
        }
        free(entrada_de_un_nivel_string);
    }

    int desplazamiento = direccion_logica % tam_pagina;


    //Para usarlo en memoria utilizo la funcion string_split() con " " de separador
    //el que lo use mmu debe liberar la variable
    
    //primero cache
    //tlb
    //accedo a memoria

    //old
    //return recorrido_hacia_el_frame;

    //envio paquete a memoria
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
    log_info(logger, "Numero de frame recibido: %d", numero_frame);

    //list_destroy(datos);
    //Seria mejor list_destroy_and all elements?

    t_direccion_fisica* direccion_fisica = malloc(sizeof(t_direccion_fisica));
    direccion_fisica->numero_frame = numero_frame;
    direccion_fisica->desplazamiento = desplazamiento;
    eliminar_paquete(paquete_direccion_fisica);
    return direccion_fisica; //el que lo use lo libere
}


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
    log_info(logger, "## PID: %d - Accion: ESCRIBIR - Direccion Fisica: %d%d - Valor: %s", cpu->pid, cpu->direccion_fisica->numero_frame, cpu->direccion_fisica->desplazamiento, cpu->instruccion_parametros[1]);
    t_package* request = crear_paquete(WRITE_MEM, buffer_vacio());
    agregar_a_paquete(request, &cpu->pid, sizeof(uint32_t));
    agregar_a_paquete(request, &cpu->direccion_fisica->numero_frame, sizeof(uint32_t));
    agregar_a_paquete(request, &cpu->direccion_fisica->desplazamiento, sizeof(uint32_t));
    agregar_a_paquete(request, cpu->instruccion_parametros[1], string_length(cpu->instruccion_parametros[1]) + 1);
    enviar_paquete(request, socket_memoria);
    eliminar_paquete(request);

    t_package* response = recibir_paquete(socket_memoria);
    if (response->codigo_operacion != OK_MEMORIA)
    {
        if (response->codigo_operacion == SEGFAULT)
        {
            log_error(logger, "Segmentation Fault al escribir en la memoria");
            //flag_desalojo = true;
            //flag_interrupt = true;
            //motivo_desalojo = SEGFAULT;
            eliminar_paquete(response);
            return;
        }
        log_error(logger, "El codigo de operacion es invalido al escribir en la memoria");
        log_error(logger, "Codigo de operacion del paquete: %d", response->codigo_operacion);
        //flag_fin_programa = true;
        //flag_desalojo = true;
        //flag_interrupt = true;
        //motivo_desalojo = SEGFAULT;
        eliminar_paquete(response);
    }
    eliminar_paquete(response);
}

void read_mem(t_log* logger, t_contexto_cpu* cpu, int socket_memoria){
    t_package* request = crear_paquete(READ_MEM, buffer_vacio());
    agregar_a_paquete(request, &cpu->pid, sizeof(uint32_t));
    agregar_a_paquete(request, &cpu->direccion_fisica->numero_frame, sizeof(uint32_t));
    agregar_a_paquete(request, &cpu->direccion_fisica->desplazamiento, sizeof(uint32_t));
    int tamanio_valor_leido = atoi(cpu->instruccion_parametros[1]);
    agregar_a_paquete(request, &tamanio_valor_leido, sizeof(int));
    enviar_paquete(request, socket_memoria);
    eliminar_paquete(request);

    t_package* response = recibir_paquete(socket_memoria);
    t_list* datos_valor_leido = deserealizar_paquete(response);
    char* valor_leido = (char*)list_get(datos_valor_leido, 0);
    log_info(logger, "## PID: %d - Accion: LEER - Direccion Fisica: %d%d - Valor: %s", cpu->pid, cpu->direccion_fisica->numero_frame, cpu->direccion_fisica->desplazamiento, valor_leido);
    //tmb dice que ademas de loguear, lo imprime por pantalla, que onda eso?
    eliminar_paquete(response);
    //destruir lista dator_valor_leido
}
void go_to(t_contexto_cpu* cpu){
    int nuevo_pc = atoi(cpu->instruccion_parametros[0]);
    cpu->pc = nuevo_pc;
}

void desalojar_cpu(t_contexto_cpu* cpu, t_motivo_desalojo motivo_desalojo){
    cpu->flag_desalojo = 1;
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

    switch(cpu->motivo_desalojo){
        case M_IO:
            primer_parametro = string_duplicate(cpu->instruccion_parametros[0]);
            segundo_parametro = string_duplicate(cpu->instruccion_parametros[1]);
            agregar_a_paquete(paquete, primer_parametro, string_length(primer_parametro) + 1);
            agregar_a_paquete(paquete, segundo_parametro, string_length(segundo_parametro) + 1);
            break;
        case M_INIT_PROC:
            primer_parametro = string_duplicate(cpu->instruccion_parametros[0]);
            segundo_parametro = string_duplicate(cpu->instruccion_parametros[1]);
            agregar_a_paquete(paquete, primer_parametro, string_length(primer_parametro) + 1);
            agregar_a_paquete(paquete, segundo_parametro, string_length(segundo_parametro) + 1);
            break;
        default:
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
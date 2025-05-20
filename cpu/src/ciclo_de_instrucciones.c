#include "ciclo_de_instrucciones.h"

//El send del paquete que recibe esta funcion lo hara el algoritmo de corto plazo de Kernel
void recibir_proceso_a_ejecutar(t_log* logger, int socket_kernel_dispatch, t_contexto_cpu* cpu){
    log_info(logger, "Recibiendo hilo a ejecutar del kernel.");
    t_package* paquete = recibir_paquete(socket_kernel_dispatch);
    t_list* datos = NULL;
    datos = list_create();
    datos = deserealizar_paquete(paquete);

    if (paquete->codigo_operacion != DISPATCH_PROCESO){
        log_error(logger, "El codigo de operacion es invalido.");
        eliminar_paquete(paquete);
        return;
    }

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
    //cpu->pc++;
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
        switch (response->codigo_operacion)
        {
        case PID_NOT_FOUND:
            log_error(logger, "El PID %d no fue encontrado al obtener la instruccion", cpu->pid);
            //flag_desalojo = true;
            //motivo_desalojo = SEGFAULT;
            break;
        //case INSTRUCCION_NOT_FOUND:
        //    log_error(logger, "La instruccion %d no fue encontrada al obtener la instruccion", contexto->pc);
            //flag_desalojo = true;
            //motivo_desalojo = SEGFAULT;
        //    break;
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

    t_list* datos = NULL;
    datos = list_create();
    datos = deserealizar_paquete(response);

    char* instruccion = (char*)list_get(datos, 0);
    cpu->instruccion = string_duplicate(instruccion);
    list_destroy(datos);
    //Seria mejor list_destroy_and all elements?
    eliminar_paquete(response);
    log_debug(logger, "Se obtuvo la instruccion %s del programa %d", instruccion, cpu->pid);
    free(instruccion);
}

void decode(){}
void execute(){}

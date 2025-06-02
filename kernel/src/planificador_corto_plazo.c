#include "planificador_corto_plazo.h"

pthread_t thr_corto_plazo;
t_list* lista_cpus = NULL;

void iniciar_planificador_corto_plazo(t_log* logger){
    //presionar_enter(logger);
    log_info(logger, "Inicio de planificador de corto plazo");
    pthread_create(&thr_corto_plazo, 0, ejecutar_planificador_corto_plazo, NULL);
    pthread_join(thr_corto_plazo, NULL);
    //pthread_detach(thr_largo_plazo);
}


void* ejecutar_planificador_corto_plazo(void* parametros_a_castear){
struct_parametros_planificador_corto_plazo* parametros = (struct_parametros_planificador_corto_plazo*)parametros_a_castear;
   while(1){

    sem_wait(&sem_nuevo_proceso_en_ready);

    if(hay_cpus_disponibles(lista_cpus)){
        t_cpu_conexion* cpu = tomar_primera_cpu_disponible(lista_cpus);
        t_pcb* proceso = planificar_corto_plazo_segun_algoritmo(parametros->algoritmo);
        cpu->estado = NO_DISPONIBLE;
        proceso->estado = EXEC;
        log_info(parametros->logger,"## (%d) Pasa del estado READY al estado %s", proceso->pid, obtener_estado_proceso(proceso->estado)); //READY
        //Ejecutar proceso envio el mismo a la cpu
        ejecutar_proceso(cpu, proceso, parametros->logger);
        }
    }

    return NULL;
}

t_pcb* planificar_corto_plazo_segun_algoritmo(char* algoritmo){
    if(strcmp(algoritmo, "FIFO") == 0) {
        return planificar_corto_plazo_con_fifo(cola_ready);
    } else if(strcmp(algoritmo, "SJF") == 0) {
        return planificar_corto_plazo_con_sjf();
    } else if(strcmp(algoritmo, "SRT") == 0) {
        return planificar_corto_plazo_con_srt();
    } else return NULL;
}

t_pcb* planificar_corto_plazo_con_fifo(t_list* cola_ready){
    pthread_mutex_lock(&mutex_ready);
    t_pcb* proceso = (t_pcb*)list_remove(cola_ready, 0);
    pthread_mutex_unlock(&mutex_ready);

    return proceso;
}

t_pcb* planificar_corto_plazo_con_sjf(){
    return NULL;
}

t_pcb* planificar_corto_plazo_con_srt(){
    return NULL;
}

void ejecutar_proceso(t_cpu_conexion* cpu, t_pcb* proceso, t_log* logger){

    log_debug(logger, "Ejecutando proceso <PID>: %d", proceso->pid);
    enviar_proceso_a_cpu(cpu, proceso);

    t_package* paquete = recibir_paquete(cpu->socket);
    if (paquete->codigo_operacion != MOTIVO_DESALOJO){
        log_error(logger, "Error en la respuesta de la CPU - PID: %d", proceso->pid);
        //process_exit();
        return;
    }

    t_list* datos = deserealizar_paquete(paquete);
    uint32_t pid = *((uint32_t*)list_get(datos, 0));
    uint32_t pc = *((uint32_t*)list_get(datos, 1));
    t_motivo_desalojo motivo_desalojo = *((t_motivo_desalojo*)list_get(datos, 2));

    if(pid != proceso->pid){
        log_error(logger, "Recibido un proceso (PID: %d) que no es el que se estaba ejecutando (PID: %d).", pid, proceso->pid);
        return;
    }
    
    proceso->pc = pc;

    char* nombre_io = NULL;
    char* nombre_archivo = NULL;
    uint32_t tamanio_archivo = 0;
    int tiempo_uso;

    if (motivo_desalojo != SEGFAULT && motivo_desalojo != CONTINUE){
        log_info(logger, "## (%d) - Solicitó syscall: %s", proceso->pid, syscall_enum_to_string(motivo_desalojo));
    }

    switch (motivo_desalojo){
        case M_IO:
            nombre_io = (char*)list_get(datos, 3);
            tiempo_uso = atoi((char*)list_get(datos, 4));
            peticion_IO(nombre_io, tiempo_uso);
            //Para devolver el control a la CPU y seguir las instrucciones restantes
            ejecutar_proceso(cpu, proceso, logger);
            break;
        case M_INIT_PROC:
            nombre_archivo = (char*)list_get(datos, 3);
            tamanio_archivo = atoi((char*)list_get(datos, 4));
            crear_pcb(nombre_archivo, tamanio_archivo, logger);
            //Para devolver el control a la CPU y seguir las instrucciones restantes
            ejecutar_proceso(cpu, proceso, logger);
            break;
        case M_DUMP_MEMORY:
            dump_memory();
            //Para devolver el control a la CPU y seguir las instrucciones restantes
            ejecutar_proceso(cpu, proceso, logger);
            break;
        case M_EXIT:
            //finalizar_proceso(proceso->pid, cpu->socket);
            //Para devolver el control a la CPU y seguir las instrucciones restantes
            //ejecutar_proceso(cpu, proceso, logger);
            break;
        default:
            log_error(logger, "El motivo de desalojo no es valido: %d", motivo_desalojo);
            finalizar_proceso(proceso->pid, cpu->socket);
            break;
    }

    list_destroy_and_destroy_elements(datos, free);
    eliminar_paquete(paquete);
}

void peticion_IO(char* nombre_io, int tiempo_uso){}
void dump_memory(){}

/*---WIP---*/
void finalizar_proceso(int pid, int socket_cpu){
    //si//t_pcb *proceso = buscar_proceso(pid);

    //Desencolar proceso de todas las colas
    //Pedir liberar proceso en memoria
    //De acuerdo a rta, libero pcb o no
}


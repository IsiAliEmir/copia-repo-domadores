#include "procesos.h"

int pid_counter = 0; //Funcion crear_pcb modifica la variable global con cada nuevo pcb?

t_list* cola_new = NULL;
t_list* cola_susp_ready = NULL;
t_list* cola_ready = NULL;
t_list* procesos_existentes_en_sistema = NULL; //check

//Semaforos para mutua exclusion al compartir las listas (recurso comapartido)
pthread_mutex_t mutex_new;
pthread_mutex_t mutex_susp_ready;
pthread_mutex_t mutex_ready;
pthread_mutex_t mutex_cpu_disponible;

//Semaforos para indicar coordinar tareas. Si hay o no en las listas. Nota: inicializar en 0 al usarlos en main
sem_t sem_nuevo_proceso_o_finalizado;
sem_t sem_nuevo_proceso_en_ready;
sem_t sem_cpu_disponible;

//Cada proceso (pcb) debe ser un nodo ya que es lo que se aniade con list_add en cada lista
t_pcb* crear_pcb(char* archivo, int tamanio, t_log* logger){
    t_pcb *pcb = malloc(sizeof(t_pcb));
    pcb->pid = pid_counter;
    pcb->pc = 0; //?
    pcb->archivo = string_duplicate(archivo);
    pcb->tamanio = tamanio;
    pcb->estado = NEW;
    //pcb->temporal = NULL;
    pcb->motivo_devolucion = NONE;

    pid_counter++;
    encolar_en_new(pcb, logger);
    list_add(procesos_existentes_en_sistema, pcb); //Lista auxiliar de todos los procesos en sistema
    return pcb;
}

void liberar_pcb(t_pcb* proceso){
    if (proceso == NULL) return;

    if (proceso->archivo != NULL) {
        free(proceso->archivo);
    }

    /* check
    if (proceso->temporal != NULL) {
        free(pcb->temporal);
    }*/

    free(proceso);
}

//Buscar pcb en lista procesos_existentes_en_sistema
t_pcb* buscar_proceso_por_pid(uint32_t pid){
    t_pcb* proceso_buscado = NULL;
    for (int i = 0; i < list_size(procesos_existentes_en_sistema); i++){
        proceso_buscado = (t_pcb*)list_get(procesos_existentes_en_sistema, i); //casteo a pcb porque devuelve un void*. Uno a uno obtengo con list_get. Aquel que su pid coincida con el pid buscado, lo retorno
        if (proceso_buscado != NULL && proceso_buscado->pid == pid){
            return proceso_buscado;
        }
    }
    return NULL;
}


//Envio un proceso serializado con pid, ruta de archivo y tamanio a memoria. Memoria me responde en el return si puede crear el proceso o no
op_code pedir_crear_proceso_en_memoria(t_pcb* proceso_a_crear){
    
    log_trace(logger_kernel, "Inicio de comunicacion con Memoria.");
	int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_kernel);
    hs_client_to_module_valid(fd_conexion_memoria, HSKERNEL, HSMEMORIA, logger_kernel);

    //t_pcb* proceso = buscar_proceso_por_pid(proceso_a_crear->pid);
    //comente esta linea de arriba por la funcion buscar_proceso_por_id() estaba rompiendo momentaneamente
    //reemplaze proceso por proceso_a_crear

    //t_package* paquete_envio = crear_paquete(CREAR_PROCESO, buffer_vacio());
    t_package* paquete_envio = crear_paquete(CREAR_PROCESO, buffer_vacio()); //Memoria sabra que hacer con el codigo de operacion HSKERNEL. Esto le permite distinguir una solicitud de kernel y de cpu

    agregar_a_paquete(paquete_envio, &(proceso_a_crear->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete_envio, &(proceso_a_crear->tamanio), sizeof(uint32_t));
    agregar_a_paquete(paquete_envio, proceso_a_crear->archivo, string_length(proceso_a_crear->archivo) + 1);
    enviar_paquete(paquete_envio, fd_conexion_memoria);

    eliminar_paquete(paquete_envio);

    t_package* paquete_respuesta = recibir_paquete(fd_conexion_memoria);
    op_code codigo_operacion = paquete_respuesta->codigo_operacion;

    eliminar_paquete(paquete_respuesta);
    close(fd_conexion_memoria);
    return codigo_operacion;
}
//Kernel envia en un send()
//-TAMANIO PID
//-PID
//-TAMANIO RUTA
//-RUTA DEL ARCHIVO
//-TAMANIO DE TAMANIO
//-TAMANIO


char* obtener_estado_proceso(t_estado estado){
    char *estado_str; //Chequear liberacion memoria. Supuestamente al ser una funcion, el espacio asignado se destruye solo al final
    switch (estado){
        case NEW:
            estado_str = "NEW";
            break;
        case READY:
            estado_str = "READY";
            break;
        case EXEC:
            estado_str = "EXEC";
            break;
        case BLOCKED:
            estado_str = "BLOCKED";
            break;
        case SUSP_BLOCKED:
            estado_str = "SUSP_BLOCKED";
            break;
        case SUSP_READY:
            estado_str = "SUSP_READY";
            break;
        case EXIT:
            estado_str = "EXIT";
            break;
    }

    return estado_str;
}

//Funcion para logs. Devuelve un string a partir del codigo de operacion
char* obtener_codigo_operacion_en_string(op_code codigo_operacion){
    char *cod_op;
    switch (codigo_operacion){
        case CREAR_PROCESO:
            cod_op = "CREAR_PROCESO";
            break;
        //case FIN_PROCESO:
        //    cod_op = "FIN_PROCESO";
        //    break;
        default:
            break;
    }
    return cod_op;
}

/* Funciones para aniadir procesos en las distintas listas */
//NOTA: Cuidado, expresion encolar suena mas a FIFO y no a los demas algoritmos a futuro


void encolar_en_new(t_pcb* proceso, t_log* logger){
    proceso->estado = NEW;
    //proceso->temporal = temporal_create(); //Validar si es NULL
    pthread_mutex_lock(&mutex_new);
    list_add(cola_new, proceso);
    pthread_mutex_unlock(&mutex_new);
    //A modo de chequear el estado, logueo
    //log_info(logger, "Proceso de PID: %d - Estado: %s", proceso->pid, obtener_estado_proceso(proceso->estado));
    log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", proceso->pid);
    sem_post(&sem_nuevo_proceso_o_finalizado);
    //sem_post(&hay_pcbs_en_new); //signal()
}

void encolar_en_susp_ready(t_pcb* proceso, t_log* logger){
    pthread_mutex_lock(&mutex_susp_ready);
    list_add(cola_susp_ready, proceso);
    proceso->estado = SUSP_READY;
    //proceso->temporal = temporal_create(); //Validar si es NULL
    pthread_mutex_unlock(&mutex_susp_ready);
    //A modo de chequear el estado, logueo
    //log_info(logger, "Proceso de PID: %d - Estado: %s", proceso->pid, obtener_estado_proceso(proceso->estado));
    log_info(logger, "## (%d) Se crea el proceso - Estado: SUSP_READY", proceso->pid);
    sem_post(&sem_nuevo_proceso_o_finalizado);
    //sem_post(&hay_pcbs_en_new); //signal()
}

/*
void encolar_en_ready(t_pcb* proceso, t_log* logger){
    pthread_mutex_lock(&mutex_ready);
    list_add(cola_ready, proceso);
    proceso->estado = READY;
    proceso->temporal = temporal_create();
    pthread_mutex_unlock(&mutex_ready);
    //A modo de chequear el estado, logueo
    log_info(logger, "Proceso de PID: %d - Estado: %s", proceso->pid, obtener_estado_proceso(proceso->estado));
    sem_post(&hay_pcbs_en_ready); //signal()
}
*/

/*
void encolar_en_blocked(t_pcb* proceso, t_log* logger){ //, t_motivo_bloqueo motivo_bloqueo)
    pthread_mutex_lock(&mutex_blocked);
    list_add(cola_blocked, proceso);
    proceso->estado = BLOCKED;
    //proceso->motivo_bloqueo = motivo_bloqueo;
    proceso->temporal = temporal_create();
    pthread_mutex_unlock(&mutex_blocked);
    //A modo de chequear el estado, logueo
    log_info(logger, "Proceso de PID: %d - Estado: %s", proceso->pid, obtener_estado_proceso(proceso->estado));
    sem_post(&hay_pcbs_en_blocked); //signal()
}
*/
//encolar_en_susp_blocked
//encolar_en_susp_ready


//La funcion finalizar_proceso() no se utiliza solamente en M_EXIT. Por ej tmb se usa en M_IO en un caso,
//por lo que se desencolara al proceso en diferentes estados
void desencolar_proceso_de_donde_este(t_pcb* proceso){
    switch (proceso->estado){
    case NEW:
        pthread_mutex_lock(&mutex_new);
        list_remove_element(cola_new, proceso);
        pthread_mutex_unlock(&mutex_new);
    case SUSP_READY:
        pthread_mutex_lock(&mutex_susp_ready);
        list_remove_element(cola_susp_ready, proceso);
        pthread_mutex_unlock(&mutex_susp_ready);
        break;
    case READY:
        pthread_mutex_lock(&mutex_ready);
        list_remove_element(cola_ready, proceso);
        pthread_mutex_unlock(&mutex_ready);
        break;
    case EXEC:
        proceso->estado = EXIT; //EXEC y EXIT deberian ser colas para utilizar las metricas de tiempo?
        break;
    case EXIT:
        break;
    default:
        break;
    }
}

//Solo para testear
t_pcb* crear_pcb_desde_susp_ready(char* archivo, int tamanio, t_log* logger){
    t_pcb *pcb = malloc(sizeof(t_pcb));
    pcb->pid = pid_counter;
    pcb->pc = 0; //?
    pcb->archivo = string_duplicate(archivo);
    pcb->tamanio = tamanio;
    pcb->estado = SUSP_READY;
    //pcb->temporal = NULL;
    pcb->motivo_devolucion = NONE;

    pid_counter++;
    encolar_en_susp_ready(pcb, logger);
    list_add(procesos_existentes_en_sistema, pcb); //Lista auxiliar de todos los procesos en sistema
    return pcb;
}
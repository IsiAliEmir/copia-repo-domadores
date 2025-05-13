#include "procesos.h"

int pid_counter = 0; //Funcion crear_pcb modifica la variable global con cada nuevo pcb?

t_list* cola_new = NULL;
t_list* cola_ready = NULL;
t_list* cola_susp_ready = NULL;
t_list* cola_susp_blocked = NULL;
t_list* cola_blocked = NULL;
t_list* procesos_existentes_en_sistema = NULL; //check

//Semaforos para mutua exclusion al compartir las listas (recurso comapartido)
pthread_mutex_t mutex_new;
pthread_mutex_t mutex_ready;
pthread_mutex_t mutex_blocked;
pthread_mutex_t mutex_susp_blocked;
pthread_mutex_t mutex_susp_ready;
//exec?

//Semaforos para indicar coordinar tareas. Si hay o no en las listas. Nota: inicializar en 0 al usarlos en main
sem_t hay_pcbs_en_new;
sem_t hay_pcbs_en_ready;
sem_t hay_pcbs_en_blocked;

//Cada proceso (pcb) debe ser un nodo ya que es lo que se aniade con list_add en cada lista
t_pcb* crear_pcb(char* archivo, int tamanio, t_log* logger){
    t_pcb *pcb = malloc(sizeof(t_pcb));
    pcb->pid = pid_counter;
    //pcb->pc = NULL;
    pcb->pc = string_duplicate(archivo); //check
    pcb->tamanio = tamanio;
    pcb->estado = NEW;
    pcb->temporal = NULL;
    pcb->motivo_devolucion = NONE;

    pid_counter++;
    list_add(procesos_existentes_en_sistema, pcb); //Lista auxiliar de todos los procesos en sistema
    encolar_en_new(pcb, logger);
    return pcb;
} //parametro int prioridad

void liberar_pcb(t_pcb* proceso){
    if (proceso == NULL) return;

    if (proceso->pc != NULL) {
        free(proceso->pc);
    }

    /* check
    if (proceso->temporal != NULL) {
        free(pcb->temporal);
    }*/

    free(proceso);
}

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

//Puede ser util una funcion
//buscar pcb en lista procesos_existentes_en_sistema

/* Funciones para aniadir procesos en las distintas listas */
//NOTA: Cuidado, expresion encolar suena mas a FIFO y no a los demas algoritmos a futuro

void encolar_en_new(t_pcb* proceso, t_log* logger){
    pthread_mutex_lock(&mutex_new);
    list_add(cola_new, proceso);
    proceso->estado = NEW;
    proceso->temporal = temporal_create(); //Validar si es NULL
    pthread_mutex_unlock(&mutex_new);
    //A modo de chequear el estado, logueo
    log_info(logger, "Proceso de PID: %d - Estado: %s", proceso->pid, obtener_estado_proceso(proceso->estado));
    sem_post(&hay_pcbs_en_new); //signal()
}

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
//encolar_en_susp_blocked
//encolar_en_susp_ready


/* Funciones para quitar procesos de las distintas lista */

//NOTA: Cree de vuelta el logger.c y logger.h para usarlo en procesos.c

bool iniciar_peticion_memoria(t_pcb*, int){
    return 1;
}
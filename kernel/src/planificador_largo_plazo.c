#include "planificador_largo_plazo.h"

pthread_t thr_largo_plazo;

void iniciar_planificador_largo_plazo(t_log* logger, struct_parametros_planificador_largo_plazo* parametros){
    presionar_enter();
    log_info(logger, "Inicio de planificador de largo plazo");
    pthread_create(&thr_largo_plazo, 0, ejecutar_planificador_largo_plazo, (void*)parametros);
    pthread_join(thr_largo_plazo, NULL);
    //pthread_detach(thr_largo_plazo); //Da seg fault


    /*
    
    En main creo
    2 hilos de atender cpu dispatch, cpu interrupt
    2 hilos de planificador

    Si se pone los join antes se bloquea
    2 join
    2 join
    
    */
}
//El parametro del hilo es un struct con el socket de conexion a memoria y el string del algoritmo a utilizar para el planificador de largo plazo


void presionar_enter(){
    char buffer[10];
    printf("Planificador en STOP. Presione ENTER para iniciar.\n");
    fgets(buffer, sizeof(buffer), stdin);
    while(strcmp(buffer, "\n") != 0){
        fgets(buffer, sizeof(buffer), stdin);
    }
}
//Old way con getchar(). No restringe caracteres que no sean \n del enter. Elegir dspues


void* ejecutar_planificador_largo_plazo(void* parametros_a_castear){
    struct_parametros_planificador_largo_plazo* parametros = (struct_parametros_planificador_largo_plazo*)parametros_a_castear;
    
    if(strcmp(parametros->algoritmo, "FIFO") == 0) {
        planificar_largo_plazo_con_fifo(parametros);
    } else if(strcmp(parametros->algoritmo, "PMCP") == 0) {
        planificar_largo_plazo_con_pmcp(parametros->conexion);
    }

    return NULL; //?
}

//PLANIFICADOR DE LARGO PLAZO: FIFO

//Falta establecer conexion a memoria previamente asi utilizo el socket.

void intentar_inicializar_procesos_bloqueados(struct_parametros_planificador_largo_plazo* parametros){
    int i = 0;
    while (i < list_size(cola_new_bloqueados_por_memoria)){
        t_pcb* proceso_a_inicializar = list_get(cola_new_bloqueados_por_memoria, i);

        if (pedir_crear_proceso_en_memoria(proceso_a_inicializar, parametros->conexion) == SUCCESS) {

            pthread_mutex_lock(&mutex_ready);
            proceso_a_inicializar->estado = READY;
            log_info(parametros->logger, "## (%d) Pasa del estado NEW al estado READY",proceso_a_inicializar->pid);
            //proceso_a_inicializar->temporal = temporal_create();
            list_add(cola_ready, proceso_a_inicializar);
            pthread_mutex_unlock(&mutex_ready);

            sem_post(&sem_nuevo_proceso_en_ready);

            list_remove(cola_new_bloqueados_por_memoria, i);
            //No se incrementa i porque el proceso fue eliminado de la lista
        } else {
            //Si el primero que se encuentra no puede avanzar, se respeta FIFO y sale del ciclo
            break;
        }
    }
}

void planificar_largo_plazo_con_fifo(struct_parametros_planificador_largo_plazo* parametros){
    while (1){
        sem_wait(&sem_nuevo_proceso_o_finalizado);

        pthread_mutex_lock(&mutex_new);
        pthread_mutex_lock(&mutex_new_bloqueados_memoria);

        //Si ambas listas estan vacias, no hay nada que hacer. Ciclo en el while deteniendome en el primer wait.
        if (list_is_empty(cola_new) && list_is_empty(cola_new_bloqueados_por_memoria)){
            pthread_mutex_unlock(&mutex_new_bloqueados_memoria);
            pthread_mutex_unlock(&mutex_new);
            continue;
        }

        //Intento de inicializar aquellos procesos rechazados por memoria debudo a su tamanio previamente
        intentar_inicializar_procesos_bloqueados(parametros);

        //Si no hay más procesos bloqueados por memoria, proceso la cola NEW
        if (list_is_empty(cola_new_bloqueados_por_memoria)){
            while (!list_is_empty(cola_new)) {
                t_pcb* pcb = list_get(cola_new,0);

                if (pedir_crear_proceso_en_memoria(pcb, parametros->conexion) == SUCCESS){

                    pthread_mutex_lock(&mutex_ready);
                    pcb->estado = READY;
                    log_info(parametros->logger, "## (%d) Pasa del estado NEW al estado READY",pcb->pid);
                    //printf("## (%d) Pasa del estado NEW al estado READY",pcb->pid);
                    //pcb->temporal = temporal_create();
                    list_add(cola_ready, pcb);
                    pthread_mutex_unlock(&mutex_ready);

                    sem_post(&sem_nuevo_proceso_en_ready);

                    list_remove(cola_new, 0); //Eliminar de NEW porque ya fue procesado
                } else {
                    //No pudo ser inicializado, se bloquea por memoria
                    list_remove(cola_new, 0);// Eliminar de NEW para no intentar de nuevo
                    list_add(cola_new_bloqueados_por_memoria, pcb); //Se va a bloqueados por memoria
                    log_info(parametros->logger, "Proceso (%d) es aniadido a la lista de procesos en espera por espacio en Memoria",pcb->pid);
                    break; // Importante: dejar de procesar NEW si uno no pudo iniciar
                }
            }
        }

        pthread_mutex_unlock(&mutex_new_bloqueados_memoria);
        pthread_mutex_unlock(&mutex_new);
    }
}

void planificar_largo_plazo_con_pmcp(){}




//CONTEMPLAR JOIN/DETACH DEL HILO. Cuando terminaria?


/*
//Old notes
----16 05 25----

//sem_wait(&sem_nuevo_proceso_o_finalizado);
//PROBLEMA: Puede que el ultimo proceso haya finalizado pero ya no hayan mas procesos nuevos e igual pasaria el semaforo.

//CORRECION:
//sem_wait(&sem_nuevo_proceso_en_new);
//sem_wait(&sem_finalizo_un_proceso);

//pthread_mutex_lock(&mutex_new);
if(!list_is_empty(cola_new)){
    proceso = seleccionar_proceso_segun_algoritmo(cola_new, algoritmo);

    int respuesta_memoria = pedir_crear_proceso_en_memoria(proceso, socket_memoria);
    if(respuesta_memoria == 1){
        //cambiar_estado_proceso(proceso, READY);
        proceso->estado = READY;
        list_add(cola_ready, proceso);
        sem_post(&sem_nuevo_proceso_en_ready)
    } else{
        printf("PID %d no pudo inicializarse. Queda esperando.", proceso->pid);
        list_add(cola_new_bloqueados_por_memoria)
    }
}
//pthread_mutex_unlock(&mutex_new);
*/
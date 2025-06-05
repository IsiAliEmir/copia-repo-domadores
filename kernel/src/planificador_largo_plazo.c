#include "planificador_largo_plazo.h"

pthread_t thr_largo_plazo;

void presionar_enter(t_log* logger){
    char buffer[10];
    log_debug(logger, "Planificador en STOP. Presione ENTER para iniciar.\n");
    fgets(buffer, sizeof(buffer), stdin);
    while(strcmp(buffer, "\n") != 0){
        fgets(buffer, sizeof(buffer), stdin);
    }
}
//getchar().


bool es_de_menor_tamanio(void* pcb1, void* pcb2){
    t_pcb* proceso1 = (t_pcb*) pcb1;
    t_pcb* proceso2 = (t_pcb*) pcb2;
    return proceso1->tamanio <= proceso2->tamanio;
}


/*--Refactor Mejor del Algoritmo de Largo PLazo--*/

void* ejecutar_planificador_largo_plazo(void* parametros_a_castear){
    struct_parametros_planificador_largo_plazo* parametros = (struct_parametros_planificador_largo_plazo*)parametros_a_castear;
   
    while (1){
        sem_wait(&sem_nuevo_proceso_o_finalizado);

        //La cola estaba vacia. Se aniadio el primer proceso.
        if(list_size(cola_new) == 1){
            t_pcb* pcb = list_get(cola_new, 0);

            if (pedir_crear_proceso_en_memoria(pcb) == SUCCESS){

                pthread_mutex_lock(&mutex_new);
                t_pcb* pcb_a_mandar_a_ready = list_remove(cola_new, 0);
                pthread_mutex_unlock(&mutex_new);

                log_info(parametros->logger, "## (%d) Pasa del estado NEW al estado READY", pcb_a_mandar_a_ready->pid);
                pcb_a_mandar_a_ready->estado = READY;

                pthread_mutex_lock(&mutex_ready);
                list_add(cola_ready, pcb_a_mandar_a_ready);
                pthread_mutex_unlock(&mutex_ready);

                sem_post(&sem_nuevo_proceso_en_ready);

                //La respuesta de memoria fue que no habia espacio. Ciclo hasta que el semaforo marque que un proceso finalizo.
            } else if(pedir_crear_proceso_en_memoria(pcb) == SIZE_ERROR){
                continue;
            }

        } else if(list_size(cola_new) > 1){
            //La cola no estaba vacia. Hay mas de 1 elemento y debo planificar segun el algoritmo
            op_code accion_a_realizar = planificar_largo_plazo_segun_algoritmo(parametros->algoritmo, parametros->logger);

            if (accion_a_realizar == SIZE_ERROR){
                continue;
            }
        }
    }
}


op_code planificar_largo_plazo_segun_algoritmo(char* algoritmo, t_log* logger){
    if(strcmp(algoritmo, "FIFO") == 0) {
        return planificar_largo_plazo_con_fifo(logger);
    } else if(strcmp(algoritmo, "PMCP") == 0) {
        return planificar_largo_plazo_con_pmcp(logger);
    } else return SIZE_ERROR;
}

op_code planificar_largo_plazo_con_fifo(t_log* logger){

    t_pcb* pcb = list_get(cola_new, 0);

    if(pedir_crear_proceso_en_memoria(pcb) == SUCCESS){
        
        pthread_mutex_lock(&mutex_new);
        t_pcb* pcb_a_mandar_a_ready = list_remove(cola_new, 0);
        pthread_mutex_unlock(&mutex_new);

        log_info(logger, "## (%d) Pasa del estado NEW al estado READY", pcb_a_mandar_a_ready->pid);
        pcb_a_mandar_a_ready->estado = READY;

        pthread_mutex_lock(&mutex_ready);
        list_add(cola_ready, pcb_a_mandar_a_ready);
        pthread_mutex_unlock(&mutex_ready);

        sem_post(&sem_nuevo_proceso_en_ready);

    } else if(pedir_crear_proceso_en_memoria(pcb) == SIZE_ERROR){
        return SIZE_ERROR;
    }

    return SUCCESS;
}

op_code planificar_largo_plazo_con_pmcp(t_log* logger){

    //Siempre el listsize-1 sera la posicion del ultimo pcb aniadido
    int posicion_ultimo_pcb_aniadido = list_size(cola_new) - 1;
    pthread_mutex_lock(&mutex_new);
    t_pcb* ultimo_pcb_agregado = list_remove(cola_new, posicion_ultimo_pcb_aniadido);
    pthread_mutex_unlock(&mutex_new);

    //Ordeno el ultimo pcb aniadido en la lista por tamanio
    pthread_mutex_lock(&mutex_new);
    list_add_sorted(cola_new, ultimo_pcb_agregado, es_de_menor_tamanio);
    pthread_mutex_unlock(&mutex_new);

    //Lista ordenada, por lo que el primer pcb es el de menor tamanio. Tomo el primer pcb e intento inicializar
    t_pcb* pcb = list_get(cola_new, 0); 

    if(pedir_crear_proceso_en_memoria(pcb) == SUCCESS){

        pthread_mutex_lock(&mutex_new);
        t_pcb* pcb_a_mandar_a_ready = list_remove(cola_new, 0);
        pthread_mutex_unlock(&mutex_new);

        log_info(logger, "## (%d) Pasa del estado NEW al estado READY", pcb_a_mandar_a_ready->pid);
        pcb_a_mandar_a_ready->estado = READY;

        pthread_mutex_lock(&mutex_ready);
        list_add(cola_ready, pcb_a_mandar_a_ready);
        pthread_mutex_unlock(&mutex_ready);

        sem_post(&sem_nuevo_proceso_en_ready);
    
    } else if(pedir_crear_proceso_en_memoria(pcb) == SIZE_ERROR){
        return SIZE_ERROR;
    }

    return SUCCESS;
}


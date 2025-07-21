#include "planificador_largo_plazo.h"


void presionar_enter(t_log* logger){
    char buffer[10];
    log_warning(logger, "Planificador en STOP. Presione ENTER para iniciar.\n");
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

        //Nota: La cola susp ready tiene mayor prioridad que la cola new
        //Se planifican con el mismo algoritmo

        //Si la cola susp ready esta vacia, me fijo en la cola de new
        if(list_size(cola_susp_ready) == 0){

            //La cola new estaba vacia y se aniadio el primer proceso.
            if(list_size(cola_new) == 1){
                t_pcb* pcb = list_get(cola_new, 0);

                if (pedir_crear_proceso_en_memoria(pcb) == SUCCESS){
                    //La respuesta de memoria fue que hay espacio. Inicializo proceso
                    temporal_stop(pcb->temporizador_new);
                    pcb->metrica_tiempo_en_new = temporal_gettime(pcb->temporizador_new);
                    temporal_destroy(pcb->temporizador_new);

                    pthread_mutex_lock(&mutex_new);
                    t_pcb* pcb_a_mandar_a_ready = list_remove(cola_new, 0);
                    pthread_mutex_unlock(&mutex_new);

                    log_info(parametros->logger, "## (%d) Pasa del estado %s al estado READY", pcb_a_mandar_a_ready->pid, obtener_estado_proceso(pcb_a_mandar_a_ready->estado));
                    pcb_a_mandar_a_ready->estado = READY;
                    pcb_a_mandar_a_ready->temporizador_ready = temporal_create();
                    pcb_a_mandar_a_ready->metrica_veces_en_ready++;

                    pthread_mutex_lock(&mutex_ready);
                    list_add(cola_ready, pcb_a_mandar_a_ready);
                    pthread_mutex_unlock(&mutex_ready);

                    sem_post(&sem_nuevo_proceso_en_ready);
                    if(strcmp(algoritmo_corto_plazo, "SRT") == 0){ sem_post(&sem_check_srt); }

                    //La respuesta de memoria fue que no habia espacio. Ciclo hasta que el semaforo marque que un proceso finalizo.
                } else if(pedir_crear_proceso_en_memoria(pcb) == SIZE_ERROR){
                    continue;
                }

            } else if(list_size(cola_new) > 1){
                //La cola new tenia 1 elemento y se aniado otro. Debo planificar segun el algoritmo
                op_code accion_a_realizar = planificar_largo_plazo_segun_algoritmo(parametros->algoritmo, parametros->logger, cola_new, mutex_new);

                if (accion_a_realizar == SIZE_ERROR){
                    continue;
                }
            }

        //Si la cola de susp ready no estaba vacia y tiene 1 elemento, lo inicializo primero
        } else if(list_size(cola_susp_ready) == 1){
                    t_pcb* pcb = list_get(cola_susp_ready, 0);

                    //La respuesta de memoria fue que hay espacio. Deswapeo e encolo proceso de susp.ready a ready
                    if (pedir_des_swapear_proceso_en_memoria(pcb) == SUCCESS){
                        
                        temporal_stop(pcb->temporizador_susp_ready);
                        pcb->metrica_tiempo_en_susp_ready += temporal_gettime(pcb->temporizador_susp_ready);
                        temporal_destroy(pcb->temporizador_susp_ready);

                        pthread_mutex_lock(&mutex_susp_ready);
                        t_pcb* pcb_a_mandar_a_ready = list_remove(cola_susp_ready, 0);
                        pthread_mutex_unlock(&mutex_susp_ready);

                        log_info(parametros->logger, "## (%d) Pasa del estado %s al estado READY", pcb_a_mandar_a_ready->pid, obtener_estado_proceso(pcb_a_mandar_a_ready->estado));
                        pcb_a_mandar_a_ready->estado = READY;
                        pcb_a_mandar_a_ready->temporizador_ready = temporal_create();
                        pcb_a_mandar_a_ready->metrica_veces_en_ready++;

                        pthread_mutex_lock(&mutex_ready);
                        list_add(cola_ready, pcb_a_mandar_a_ready);
                        pthread_mutex_unlock(&mutex_ready);

                        sem_post(&sem_nuevo_proceso_en_ready);
                        if(strcmp(algoritmo_corto_plazo, "SRT") == 0){ sem_post(&sem_check_srt); }

                        //La respuesta de memoria fue que no habia espacio. Ciclo hasta que el semaforo marque que un proceso finalizo.
                    //} else if(pedir_des_swapear_proceso_en_memoria(pcb) == SIZE_ERROR){
                    } else {
                        log_info(parametros->logger, "Por algun motivo entre a SIZE ERROR");
                        continue;
                    }

        //Si la cola susp ready tiene mas de 1 elemento. Planifico segun algoritmo
        } else if(list_size(cola_susp_ready) > 1){
                op_code accion_a_realizar = planificar_largo_plazo_segun_algoritmo(parametros->algoritmo, parametros->logger, cola_susp_ready, mutex_susp_ready);

                if (accion_a_realizar == SIZE_ERROR){
                    continue;
                }
            }
    
    }
}


op_code planificar_largo_plazo_segun_algoritmo(char* algoritmo, t_log* logger, t_list* cola, pthread_mutex_t mutex){
    if(strcmp(algoritmo, "FIFO") == 0) {
        return planificar_largo_plazo_con_fifo(logger, cola, mutex);
    } else if(strcmp(algoritmo, "PMCP") == 0) {
        return planificar_largo_plazo_con_pmcp(logger, cola, mutex);
    } else return SIZE_ERROR;
}

op_code planificar_largo_plazo_con_fifo(t_log* logger, t_list* cola, pthread_mutex_t mutex){

    t_pcb* pcb = list_get(cola, 0);
    
    if(pcb->estado == NEW){

        if(pedir_crear_proceso_en_memoria(pcb) == SUCCESS){
            
            temporal_stop(pcb->temporizador_new);
            pcb->metrica_tiempo_en_new = temporal_gettime(pcb->temporizador_new);
            temporal_destroy(pcb->temporizador_new);

            pthread_mutex_lock(&mutex);
            t_pcb* pcb_a_mandar_a_ready = list_remove(cola, 0);
            pthread_mutex_unlock(&mutex);

            log_info(logger, "## (%d) Pasa del estado %s al estado READY", pcb_a_mandar_a_ready->pid, obtener_estado_proceso(pcb_a_mandar_a_ready->estado));
            pcb_a_mandar_a_ready->estado = READY;
            pcb_a_mandar_a_ready->temporizador_ready = temporal_create();
            pcb_a_mandar_a_ready->metrica_veces_en_ready++;

            pthread_mutex_lock(&mutex_ready);
            list_add(cola_ready, pcb_a_mandar_a_ready);
            pthread_mutex_unlock(&mutex_ready);

            sem_post(&sem_nuevo_proceso_en_ready);
            if(strcmp(algoritmo_corto_plazo, "SRT") == 0){ sem_post(&sem_check_srt); }

        } else { return SIZE_ERROR; }

        return SUCCESS;
    
    } else if(pcb->estado == SUSP_READY){

        if(pedir_des_swapear_proceso_en_memoria(pcb) == SUCCESS){

            temporal_stop(pcb->temporizador_susp_ready);
            pcb->metrica_tiempo_en_susp_ready += temporal_gettime(pcb->temporizador_susp_ready);
            temporal_destroy(pcb->temporizador_susp_ready);

            pthread_mutex_lock(&mutex);
            t_pcb* pcb_a_mandar_a_ready = list_remove(cola, 0);
            pthread_mutex_unlock(&mutex);

            log_info(logger, "## (%d) Pasa del estado %s al estado READY", pcb_a_mandar_a_ready->pid, obtener_estado_proceso(pcb_a_mandar_a_ready->estado));
            pcb_a_mandar_a_ready->estado = READY;
            pcb_a_mandar_a_ready->temporizador_ready = temporal_create();
            pcb_a_mandar_a_ready->metrica_veces_en_ready++;

            pthread_mutex_lock(&mutex_ready);
            list_add(cola_ready, pcb_a_mandar_a_ready);
            pthread_mutex_unlock(&mutex_ready);

            sem_post(&sem_nuevo_proceso_en_ready);
            if(strcmp(algoritmo_corto_plazo, "SRT") == 0){ sem_post(&sem_check_srt); }

        } else { return SIZE_ERROR; }

        return SUCCESS;
    }
    else
    {
        log_error(logger, "El proceso no estaba ni en NEW ni en SUSP_READY.");
        return SIZE_ERROR; // a falta de un codigo de ERROR.
    }
}

op_code planificar_largo_plazo_con_pmcp(t_log* logger, t_list* cola, pthread_mutex_t mutex){

    //NEW: oportunida de mejora. Utilzar list_get_minimum() para obtener siempre el proceso de menor tamanio de la lista
    //Se ordena la lista por tamanio ascendente, por lo que siempre el primer pcb es el menor. Siempre se vuelve a ordenar la lista pero es una forma segura de mantenerla ordenada
    pthread_mutex_lock(&mutex);
    list_sort(cola, es_de_menor_tamanio);
    pthread_mutex_unlock(&mutex);

    //Tomo el primer pcb e intento inicializar
    t_pcb* pcb = list_get(cola, 0);

    if(pcb->estado == NEW){

        if(pedir_crear_proceso_en_memoria(pcb) == SUCCESS){

            temporal_stop(pcb->temporizador_new);
            pcb->metrica_tiempo_en_new = temporal_gettime(pcb->temporizador_new);
            temporal_destroy(pcb->temporizador_new);

            pthread_mutex_lock(&mutex);
            t_pcb* pcb_a_mandar_a_ready = list_remove(cola, 0);
            pthread_mutex_unlock(&mutex);

            log_info(logger, "## (%d) Pasa del estado %s al estado READY", pcb_a_mandar_a_ready->pid, obtener_estado_proceso(pcb_a_mandar_a_ready->estado));
            pcb_a_mandar_a_ready->estado = READY;
            pcb_a_mandar_a_ready->temporizador_ready = temporal_create();
            pcb_a_mandar_a_ready->metrica_veces_en_ready++;

            pthread_mutex_lock(&mutex_ready);
            list_add(cola_ready, pcb_a_mandar_a_ready);
            pthread_mutex_unlock(&mutex_ready);

            sem_post(&sem_nuevo_proceso_en_ready);
            if(strcmp(algoritmo_corto_plazo, "SRT") == 0){ sem_post(&sem_check_srt); }
        
        } else { return SIZE_ERROR; }

        return SUCCESS;

    } else if(pcb->estado == SUSP_READY){

        if(pedir_des_swapear_proceso_en_memoria(pcb) == SUCCESS){

            temporal_stop(pcb->temporizador_susp_ready);
            pcb->metrica_tiempo_en_susp_ready += temporal_gettime(pcb->temporizador_susp_ready);
            temporal_destroy(pcb->temporizador_susp_ready);

            pthread_mutex_lock(&mutex);
            t_pcb* pcb_a_mandar_a_ready = list_remove(cola, 0);
            pthread_mutex_unlock(&mutex);

            log_info(logger, "## (%d) Pasa del estado %s al estado READY", pcb_a_mandar_a_ready->pid, obtener_estado_proceso(pcb_a_mandar_a_ready->estado));
            pcb_a_mandar_a_ready->estado = READY;
            pcb_a_mandar_a_ready->temporizador_ready = temporal_create();
            pcb_a_mandar_a_ready->metrica_veces_en_ready++;

            pthread_mutex_lock(&mutex_ready);
            list_add(cola_ready, pcb_a_mandar_a_ready);
            pthread_mutex_unlock(&mutex_ready);

            sem_post(&sem_nuevo_proceso_en_ready);
            if(strcmp(algoritmo_corto_plazo, "SRT") == 0){ sem_post(&sem_check_srt); }
        
        } else { return SIZE_ERROR; }

        return SUCCESS; // Ali: faltaba agregar esto no? Porque este else if() no tiene return si no.
    }
    else
    {
        log_error(logger, "El proceso no estaba ni en NEW ni en SUSP_READY.");
        return SIZE_ERROR; // a falta de un codigo de ERROR.
    }
}

op_code pedir_des_swapear_proceso_en_memoria(t_pcb* pcb){

    log_trace(logger_kernel, "Inicio de comunicacion con Memoria."); //logger_kernel
	int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_kernel);
    hs_client_to_module_valid(fd_conexion_memoria, HSKERNEL, HSMEMORIA, logger_kernel);

    //Envio solicitud de deswapear
    t_package* paquete_peticion = crear_paquete(DES_SWAPEAR_PROCESO, buffer_vacio());
    agregar_a_paquete(paquete_peticion, &pcb->pid, sizeof(uint32_t));
    enviar_paquete(paquete_peticion, fd_conexion_memoria);
    eliminar_paquete(paquete_peticion);

    //Memoria de acuerdo a si hubo espacio disponible o no, me responde SUCESS o SIZE_ERROR
    t_package* paquete_respuesta = recibir_paquete(fd_conexion_memoria);
    op_code respuesta = paquete_respuesta->codigo_operacion;
    eliminar_paquete(paquete_respuesta);
    cerrar_socket(fd_conexion_memoria, logger_kernel); //logger_kernel

    return respuesta;
}

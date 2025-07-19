#ifndef PLANIFICADOR_LARGO_PLAZO_H
#define PLANIFICADOR_LARGO_PLAZO_H

#include <stdio.h>
#include <string.h>
#include <commons/log.h>
#include <pthread.h>
#include "procesos.h"

typedef struct{
    char* algoritmo;
    t_log* logger;
} struct_parametros_planificador_largo_plazo;

void presionar_enter(t_log*);
bool es_de_menor_tamanio(void*, void*);
void* ejecutar_planificador_largo_plazo(void*);
op_code planificar_largo_plazo_segun_algoritmo(char*, t_log*, t_list*, pthread_mutex_t);
op_code planificar_largo_plazo_con_fifo(t_log*, t_list*, pthread_mutex_t);
op_code planificar_largo_plazo_con_pmcp(t_log*, t_list*, pthread_mutex_t);

op_code pedir_des_swapear_proceso_en_memoria(t_pcb*);

//void planificar_largo_plazo_segun_algoritmo(char*);
#endif /* PLANIFICADOR_LARGO_PLAZO_H_ */
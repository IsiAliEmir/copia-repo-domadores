#ifndef PLANIFICADOR_LARGO_PLAZO_H
#define PLANIFICADOR_LARGO_PLAZO_H

#include <stdio.h>
#include <string.h>
#include <commons/log.h>
#include <pthread.h>
#include "procesos.h"

typedef struct{
    char* algoritmo;
    int conexion;
    t_log* logger;

} struct_parametros_planificador_largo_plazo;

extern pthread_t thr_largo_plazo;

void iniciar_planificador_largo_plazo(t_log*, struct_parametros_planificador_largo_plazo*);
void presionar_enter(t_log*);
void* ejecutar_planificador_largo_plazo(void*);
void intentar_inicializar_procesos_bloqueados(struct_parametros_planificador_largo_plazo*);
void planificar_largo_plazo_con_fifo(struct_parametros_planificador_largo_plazo*);
void planificar_largo_plazo_con_pmcp();

//void planificar_largo_plazo_segun_algoritmo(char*);
#endif /* PLANIFICADOR_LARGO_PLAZO_H_ */
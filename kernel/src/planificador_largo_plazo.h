#ifndef PLANIFICADOR_LARGO_PLAZO_H
#define PLANIFICADOR_LARGO_PLAZO_H

#include <stdio.h>
#include <string.h>
#include <commons/log.h>
#include <pthread.h>
#include "procesos.h"

extern pthread_t thr_largo_plazo;

void iniciar_planificador_largo_plazo(t_log*, char*);
void presionar_enter();
void* ejecutar_planificador_largo_plazo(void*);
void planificar_largo_plazo_segun_algoritmo(char*);
void planificar_largo_plazo_con_fifo();
void planificar_largo_plazo_con_pmcp();

#endif /* PLANIFICADOR_LARGO_PLAZO_H_ */
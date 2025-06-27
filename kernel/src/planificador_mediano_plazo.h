#ifndef PLANIFICADOR_MEDIANO_PLAZO_H
#define PLANIFICADOR_MEDIANO_PLAZO_H

#include <commons/log.h>
#include <pthread.h>
#include <utils/utils.h>
#include "procesos.h"

extern t_list* suspendidos_que_finalizaron_IO;
extern pthread_mutex_t mutex_suspendidos_que_finalizaron_IO;
extern sem_t hay_suspendido_que_finalizo_IO;

void inicializar_variables_globales_mediano_plazo(void);
void* ejecutar_planificador_mediano_plazo(void*);
void atender_suspendidos_que_finalizaron_IO(void);
void cargar_suspendido_que_finalizo_IO(t_pcb*);
void finalizar_variables_globales_mediano_plazo(void);

#endif
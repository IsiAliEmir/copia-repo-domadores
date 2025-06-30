#ifndef PLANIFICADOR_MEDIANO_PLAZO_H
#define PLANIFICADOR_MEDIANO_PLAZO_H

#include <commons/log.h>
#include <pthread.h>
#include <utils/utils.h>
#include "procesos.h"

extern t_list* suspendidos_que_finalizaron_IO;
extern pthread_mutex_t mutex_suspendidos_que_finalizaron_IO;
extern sem_t hay_suspendido_que_finalizo_IO;
extern sem_t nuevo_proceso_en_susp_ready;
extern pthread_t planificador_mediano_plazo;

int iniciar_planificador_mediano_plazo(char*);
int inicializar_variables_globales_mediano_plazo(void);
int crear_hilo_planificador_mediano_plazo(char*);

void* ejecutar_planificador_mediano_plazo(void*);
int lanzar_manejador_suspendidos_que_finalizaron_IO(void);
void* atender_suspendidos_que_finalizaron_IO(void*);
void planificar_segun_algoritmo(char*); // TODO.

int finalizar_planificador_mediano_plazo(void);
int destruir_variables_globales_mediano_plazo(void);
int cerrar_hilo_planificador_mediano_plazo(void);

void cargar_suspendido_que_finalizo_IO(t_pcb*);
t_pcb* traer_suspendido_que_finalizo_IO(void);

#endif
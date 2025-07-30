#ifndef PLANIFICADOR_MEDIANO_PLAZO_H
#define PLANIFICADOR_MEDIANO_PLAZO_H

#include <commons/log.h>
#include <pthread.h>
#include <utils/utils.h>
#include "procesos.h"

extern pthread_t manejador_bloqueados;
extern sem_t nuevo_proceso_en_blocked;
extern int tiempo_de_suspension;

extern pthread_t manejador_suspendidos;
extern sem_t nuevo_proceso_en_susp_ready;
extern char* algoritmo_planificacion;

int iniciar_planificador_mediano_plazo(int, char*);
int inicializar_variables_mediano_plazo(int, char*);

int iniciar_manejador_bloqueados();
void* planificar_bloqueados(void*);
int lanzar_temporizador(t_pcb*);
void* temporizar_suspension(void*);
void encolar_en_susp_blocked_con_metricas(t_pcb*);
bool existe_y_sigue_bloqueado(t_pcb*, int);
int pedir_swapear(t_pcb*);

int iniciar_manejador_suspendidos();
void* planificar_suspendidos(void*);

int finalizar_planificador_mediano_plazo(void);
int cerrar_manejador_suspendidos(void);
int cerrar_manejador_bloqueados(void);
int destruir_variables_mediano_plazo(void);

#endif
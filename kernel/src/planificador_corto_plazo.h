#ifndef PLANIFICADOR_CORTO_PLAZO_H
#define PLANIFICADOR_CORTO_PLAZO_H

#include "comunicacion_con_cpu.h"
#include "comunicacion_con_io.h"
#include "procesos.h"
#include "syscalls.h"

extern pthread_t thr_corto_plazo;
extern pthread_t thr_ejecucion_por_cpu;
extern t_list* lista_hilos_ejecucion;
extern t_list* lista_cpus;

typedef struct{
    char* algoritmo;
    t_log* logger;
} struct_parametros_planificador_corto_plazo;

typedef struct{
    t_cpu_conexion* cpu;
    t_pcb* proceso;
    t_log* logger;
} struct_parametros_ejecutar_proceso;

void iniciar_planificador_corto_plazo(t_log*);
void* ejecutar_planificador_corto_plazo(void*);
t_pcb* planificar_corto_plazo_segun_algoritmo(char*);
t_pcb* planificar_corto_plazo_con_fifo();
t_pcb* planificar_corto_plazo_con_sjf();
t_pcb* planificar_corto_plazo_con_srt();

void* ejecutar_proceso(void*);

void peticion_IO(char*, int);
void dump_memory();
void finalizar_proceso(t_log*, int, int);

t_dispositivo_IO* buscar_dispositivo_por_ID(char*);

#endif /* PLANIFICADOR_CORTO_PLAZO_H_ */
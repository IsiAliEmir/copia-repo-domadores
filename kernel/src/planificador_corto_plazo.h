#ifndef PLANIFICADOR_CORTO_PLAZO_H
#define PLANIFICADOR_CORTO_PLAZO_H

#include "comunicacion_con_cpu.h"
#include "comunicacion_con_io.h"
#include "procesos.h"
#include "syscalls.h"

extern pthread_t thr_ejecucion_por_cpu;
extern t_list* lista_hilos_ejecucion;
extern t_list* lista_cpus;
extern t_list* lista_cpus_interrupt;

extern pthread_mutex_t mutex_hay_interrupt_srt_pendiente;
extern bool hay_interrupt_srt_pendiente;

extern pthread_mutex_t mutex_hubo_syscall_previa;
extern bool hubo_syscall_previa;

typedef struct{
    char* algoritmo;
    t_log* logger;
} struct_parametros_planificador_corto_plazo;

typedef struct{
    t_cpu_conexion* cpu;
    t_cpu_conexion_interrupt* cpu_interrupt;
    t_pcb* proceso;
    t_log* logger;
} struct_parametros_ejecutar_proceso;

typedef struct{
    t_pcb* proceso;
    t_log* logger;
} struct_parametros_dumpear_proceso;

int iniciar_planificador_corto_plazo(char*);
void* iniciar_plani_CP_FIFO(void*);
void* iniciar_plani_CP_SJF(void*);
void* iniciar_plani_CP_SRT(void*);
t_pcb* planificar_READY_con_FIFO(void);
t_pcb* planificar_READY_con_SJF(void);
t_pcb* planificar_READY_con_SRT(void);
t_pcb* comparar_estimacion(t_pcb*, t_pcb*);
void enviar_interrupcion(int);

void* ejecutar_proceso(void*);
void finalizar_proceso(t_log*, int);
void cargar_cpu_disponible(t_cpu_conexion*);

// syscalls
void atender_syscall_IO(char*, int, int);
void dump_memory(t_log*, int);
void* atender_syscall_dump(void*);

void desalojar(t_log*, int);
void detener_timer_y_actualizar_estimacion(t_pcb*);
void bloquear_por_IO(t_pcb*, t_dispositivo_IO*);
void desbloquear_por_fin_de_IO(t_pcb*);

#endif /* PLANIFICADOR_CORTO_PLAZO_H_ */
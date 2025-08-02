#ifndef PROCESOS_H
#define PROCESOS_H

#include <stdlib.h> //malloc
#include <commons/string.h> //Para funcion del string_duplicate()
#include <commons/collections/list.h>
#include <commons/temporal.h> //Manejo de tiempo con cronometro
#include <commons/log.h>
#include <pthread.h>
#include <semaphore.h>
#include <utils/serializar_mensajes.h>
#include <utils/structs_hs.h>
#include "utils_kernel.h"

//#include <commons/collections/queue.h> Seria si solo necesitaramos implementar colas FIFO, en vez de listas ?

typedef enum{
    NEW,
    READY,
    EXEC,
    BLOCKED,
    SUSP_BLOCKED,
    SUSP_READY,
    EXIT
} t_estado;

typedef struct{
    uint32_t pid;
    uint32_t pc;
    char* archivo;
    uint32_t tamanio;
    t_estado estado;
    t_motivo_desalojo motivo_bloqueo;

    t_temporal* temporizador_new; //Unico caso donde el proceso esta una unica vez
    long metrica_tiempo_en_new;
    int metrica_veces_en_new; //siempre 1

    //Estos demas casos el proceso puede estar varias veces y necesito poder crear y destruir el cronometro acumulando en una variable
    t_temporal* temporizador_ready;
    long metrica_tiempo_en_ready;
    int metrica_veces_en_ready;

    t_temporal* temporizador_exec; // sirve diferenciar del srt?
    long metrica_tiempo_en_exec;
    int metrica_veces_en_exec;

    t_temporal* temporizador_blocked;
    long metrica_tiempo_en_blocked;
    int metrica_veces_en_blocked;

    t_temporal* temporizador_susp_blocked;
    long metrica_tiempo_en_susp_blocked;
    int metrica_veces_en_susp_blocked;

    t_temporal* temporizador_susp_ready;
    long metrica_tiempo_en_susp_ready;
    int metrica_veces_en_susp_ready;

    //t_temporal* temporizador_exit; //No tiene utilidad segun lean en un issue
    int metrica_veces_en_exit; //?

    t_temporal* temporizador_exec_sjf;
    long estimacion_actual;
} t_pcb;

extern int pid_counter;

extern t_list* cola_new;
extern t_list* cola_susp_ready;
extern t_list* cola_ready;
extern t_list* cola_blocked;
extern t_list* cola_susp_blocked;
extern t_list* cola_exec;
extern t_list* procesos_existentes_en_sistema;

extern t_list* lista_cpus;
extern t_list* lista_cpus_interrupt;

extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_susp_ready;
extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_blocked;
extern pthread_mutex_t mutex_susp_blocked;
extern pthread_mutex_t mutex_exec;
extern pthread_mutex_t mutex_cpu_disponible;
extern pthread_mutex_t mutex_cpus_interrupt;

extern sem_t sem_nuevo_proceso_o_finalizado;
extern sem_t sem_nuevo_proceso_en_ready;
extern sem_t sem_nuevo_proceso_bloqueado;
extern sem_t sem_cpu_disponible;

t_pcb* crear_pcb(char*, int, t_log*);
void liberar_pcb(t_pcb*);

t_pcb* buscar_proceso_por_pid(uint32_t);
op_code pedir_crear_proceso_en_memoria(t_pcb*);
char* obtener_estado_proceso(t_estado);
char* obtener_codigo_operacion_en_string(op_code);

void encolar_en_new(t_pcb*, t_log*);
void encolar_en_ready(t_pcb*); //Agregado por ali
void encolar_en_susp_ready(t_pcb*);
void encolar_en_susp_ready_test(t_pcb*);
void encolar_en_blocked(t_pcb*, t_log*, t_motivo_desalojo);
void encolar_en_susp_blocked(t_pcb*);
void encolar_en_exec(t_pcb*, t_log*);
void desencolar_de_donde_este(t_pcb*);
void quitar_de_existentes_en_sistema(t_pcb*);

void mostrar_cola_blocked(void);
void mostrar_cola_exec(void);
void mostrar_cola_ready(void);
void mostrar_cola_ready_FIFO(void);
void mostrar_existentes_en_sistema(void);
void imprimir_proceso(void*);
void imprimir_proceso_SJF(void*);
void imprimir_proceso_FIFO(void*);

#endif /* PROCESOS_H_ */
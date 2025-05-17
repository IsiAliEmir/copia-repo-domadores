#ifndef PROCESOS_H
#define PROCESOS_H

#include <stdlib.h> //malloc
#include <commons/string.h> //Para funcion del string_duplicate()

#include <commons/collections/list.h>
#include <commons/temporal.h> //Manejo de tiempo con cronometro

#include <pthread.h>
#include <semaphore.h>

#include <commons/log.h>

#include <utils/serializar_mensajes.h>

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

//typedef enum{
//    FIFO,
//    PMCP
//} t_algoritmo;

typedef enum{
    NONE,
    MOTIVO_X
} t_motivo_devolucion;

/*

typedef enum{
    check
} t_motivo_bloqueo;

typedef enum{
    check
} t_motivo_desalojo;

*/

typedef struct{
    uint32_t pid;
    uint32_t pc;
    char* archivo;
    uint32_t tamanio;
    t_estado estado;
    t_motivo_devolucion motivo_devolucion;
    t_temporal* temporal; //De aca se sacan las metricas del estado: MT y ME
} t_pcb;

typedef enum{
    CREAR_PROCESO,
    SUCCESS,
    MAX_SIZE_ERROR,
    SIZE_ERROR
    //PATH_ERROR
} op_code;

extern int pid_counter;

extern t_list* cola_new;
extern t_list* cola_new_bloqueados_por_memoria;
extern t_list* cola_ready;
//extern t_list* cola_susp_ready;
//extern t_list* cola_susp_blocked;
//extern t_list* cola_blocked;
extern t_list* procesos_existentes_en_sistema;

extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_new_bloqueados_memoria;
extern pthread_mutex_t mutex_ready;
//extern pthread_mutex_t mutex_blocked;
//extern pthread_mutex_t mutex_susp_blocked;
//extern pthread_mutex_t mutex_susp_ready;

extern sem_t sem_nuevo_proceso_o_finalizado;
extern sem_t sem_nuevo_proceso_en_ready;
extern sem_t hay_pcbs_en_new; //funcion encolar_en_new
extern sem_t hay_pcbs_en_ready; //funcion encolar_en_ready
//extern sem_t hay_pcbs_en_blocked;

t_pcb* crear_pcb(char*, int, t_log*);
void liberar_pcb(t_pcb*);

t_pcb* buscar_proceso_por_pid(uint32_t);
op_code pedir_crear_proceso_en_memoria(t_pcb*, int);
char* obtener_estado_proceso(t_estado);
char* obtener_codigo_operacion_en_string(op_code);

void encolar_en_new(t_pcb*,  t_log*);
void encolar_en_ready(t_pcb*,  t_log*);
void encolar_en_blocked(t_pcb*,  t_log*);

bool iniciar_peticion_memoria(t_pcb*, int);

#endif /* PROCESOS_H_ */
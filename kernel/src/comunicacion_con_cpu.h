#ifndef COMUNICACION_CON_CPU_H
#define COMUNICACION_CON_CPU_H

#include <commons/collections/list.h>
#include <utils/serializar_mensajes.h>

typedef enum{
    DISPONIBLE,
    NO_DISPONIBLE
} estado_cpu;

typedef struct{
    char* id;
    int socket;
    //int socket_interrupt; //asigno a la cpu el socket para recibir interrupciones por algortimos srt
    int pid_proceso_ejecutando;
} t_cpu_conexion;

typedef struct{
    char* id;
    int socket_interrupt; //asigno a la cpu el socket para recibir interrupciones por algortimos srt
    int pid_proceso_ejecutando;
} t_cpu_conexion_interrupt;

/*
bool cpu_esta_disponible(void*);
bool hay_cpus_disponibles(t_list*);
t_cpu_conexion* tomar_primera_cpu_disponible(t_list*);
*/
void enviar_proceso_a_cpu(t_cpu_conexion*, t_cpu_conexion_interrupt*, t_pcb*);
t_cpu_conexion_interrupt* encontrar_cpu_por_nombre(char*);
t_cpu_conexion_interrupt* encontrar_cpu_por_pid(int);

#endif /* COMUNICACION_CON_CPU_H_ */
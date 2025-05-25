#ifndef COMUNICACION_CON_CPU_H
#define COMUNICACION_CON_CPU_H

#include <commons/collections/list.h>
#include <utils/serializar_mensajes.h>

typedef enum{
    DISPONIBLE,
    NO_DISPONIBLE
} estado_cpu;

typedef struct{
    int socket;
    char* id;
    estado_cpu estado;
} t_cpu_conexion;

bool cpu_esta_disponible(void*);
bool hay_cpus_disponibles(t_list*);
t_cpu_conexion* tomar_primera_cpu_disponible(t_list*);
//void enviar_proceso_a_cpu(t_cpu_conexion*, t_pcb*);
void enviar_proceso_a_cpu(t_pcb*, int);

#endif /* COMUNICACION_CON_CPU_H_ */
#ifndef COMUNICACION_CON_IO_H
#define COMUNICACION_CON_IO_H

#define MAX_BUFFER_SIZE 50

#include <utils/utils.h>
#include "procesos.h"

typedef enum{
    LIBRE,
    OCUPADO
} t_estado_io;

typedef struct{
    char* ID;
    int fd_socket;
    t_estado_io estado;
    t_pcb* proceso_ejecutando; // t_list* ?
    t_pcb* procesos_esperando; // t_list* ?
} t_dispositivo_io;

typedef struct{
    char* ID_dispositivo;
    int tiempo_de_uso;
} t_peticion_io;

extern t_list* dispositivos_io;
extern pthread_mutex_t mutex_dispositivos_io;
extern pthread_t manejador_solicitudes_io;

extern sem_t hay_nueva_conexion;
extern sem_t hubo_desconexion;
extern sem_t hubo_fin_de_io;

void* atender_solicitudes_io(void*);
void* escuchar_mensajes_io (void*);
void esperar_identificacion(int);
t_dispositivo_io* crear_dispositivo(char*);
void lanzar_receptor_mensajes_io(int);
void enviar_peticion_io(int);
void esperar_aviso_fin_de_io(int);
void imprimir_dispositivo(void*);
void eliminar_dispositivo(void*);

#endif
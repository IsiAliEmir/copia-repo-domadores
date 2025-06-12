#ifndef COMUNICACION_CON_IO_H
#define COMUNICACION_CON_IO_H

#define CANT_SEMAFOROS 4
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
    t_pcb* proceso_ejecutando;
    t_list* procesos_esperando;
} t_dispositivo_io;

typedef struct{
    char* ID_dispositivo;
    int tiempo_de_uso;
} t_peticion_IO;

extern t_list* dispositivos_IO;
extern pthread_mutex_t mutex_dispositivos_IO;

extern t_list* peticiones_IO;
extern pthread_mutex_t mutex_peticiones_IO;

extern sem_t hay_peticion_IO;
extern sem_t hubo_fin_de_IO;
extern sem_t hubo_desconexion_IO;
extern sem_t hay_nueva_conexion_IO;

extern sem_t* semaforos_IO[CANT_SEMAFOROS];

extern pthread_t manejador_solicitudes_IO;

int iniciar_comunicacion_IO();
int lanzar_manejador_solicitudes_IO(int);
void* atender_solicitudes_IO(void*);
void esperar_ID_y_registrar_dispositivo(int);
t_dispositivo_io* crear_dispositivo(char*);
void imprimir_dispositivo(void*);
void lanzar_receptor_mensajes_IO(int);
void* escuchar_mensajes_io (void*);
void enviar_peticion_io(int);
void esperar_aviso_fin_de_io(int);
void finalizar_comunicacion_IO(void);

#endif
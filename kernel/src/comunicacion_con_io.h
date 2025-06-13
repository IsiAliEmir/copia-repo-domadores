#ifndef COMUNICACION_CON_IO_H
#define COMUNICACION_CON_IO_H

#define CANT_LISTAS_IO 2
#define CANT_MUTEXES_IO 2
#define CANT_SEMAFOROS_IO 4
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
} t_dispositivo_IO;

typedef struct{
    char* ID_dispositivo;
    int tiempo_de_uso;
} t_peticion_IO;

extern t_list* dispositivos_IO;
extern t_list* peticiones_IO;
extern t_list** listas_IO[CANT_LISTAS_IO];

extern pthread_mutex_t mutex_dispositivos_IO;
extern pthread_mutex_t mutex_peticiones_IO;
extern pthread_mutex_t* mutexes_IO[CANT_MUTEXES_IO];

extern sem_t hay_peticion_IO;
extern sem_t hubo_fin_de_IO;
extern sem_t hubo_desconexion_IO;
extern sem_t hay_nueva_conexion_IO;
extern sem_t* semaforos_IO[CANT_SEMAFOROS_IO];

extern int fd_escucha_IO;

extern pthread_t manejador_solicitudes_IO;

int iniciar_comunicacion_IO(void);
int inicializar_manejador_solicitudes_IO(void);
void* atender_solicitudes_IO(void*);
char* esperar_ID(int);
void registrar_dispositivo(char*, int);
t_dispositivo_IO* crear_dispositivo(char*, int);
void imprimir_dispositivo(void*);
int lanzar_receptor_mensajes_IO(int);
void* escuchar_mensajes_IO (void*);
void enviar_peticion_io(int);
void esperar_aviso_fin_de_io(int);
int finalizar_comunicacion_IO(void);

#endif
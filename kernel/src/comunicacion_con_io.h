#ifndef COMUNICACION_CON_IO_H
#define COMUNICACION_CON_IO_H

#define CANT_LISTAS_IO 3
#define CANT_MUTEXES_IO 3
#define CANT_SEMAFOROS_IO 2
#define CANT_MANEJADORES 2
#define TAM_MAX_ID 50

#include <utils/utils.h>
#include "procesos.h"

typedef enum{
    LIBRE,
    OCUPADO
} t_estado_IO;

typedef struct{
    char* ID;
    int fd_conexion;
    t_estado_IO estado;
    t_pcb* proceso_ejecutando;
    t_list* procesos_esperando;
} t_dispositivo_IO;

typedef struct{
    char* ID_dispositivo;
    int tiempo_de_uso;
    t_pcb* proceso_solicitante;
} t_peticion_IO;

typedef enum{
    FIN_DE_IO,
    DESCONEXION,
    NUEVA_CONEXION
} t_codigo_mensaje_IO;

typedef struct{
    t_codigo_mensaje_IO codigo_mensaje;
    t_dispositivo_IO* dispositivo;
} t_mensaje_IO;

extern t_list* dispositivos_IO;
extern t_list* peticiones_IO;
extern t_list* mensajes_IO;
extern t_list** listas_IO[CANT_LISTAS_IO];

extern pthread_mutex_t mutex_dispositivos_IO;
extern pthread_mutex_t mutex_peticiones_IO;
extern pthread_mutex_t mutex_mensajes_IO;
extern pthread_mutex_t* mutexes_IO[CANT_MUTEXES_IO];

extern sem_t hay_mensaje_IO;
extern sem_t hay_peticion_IO;
extern sem_t* semaforos_IO[CANT_SEMAFOROS_IO];

extern int fd_escucha_IO;

extern pthread_t manejador_solicitudes_IO;
extern pthread_t manejador_peticiones_IO;
extern pthread_t* manejadores_IO[CANT_MANEJADORES];

// comunicacion
int iniciar_comunicacion_IO(void);
int finalizar_comunicacion_IO(void);

// solicitudes
int inicializar_manejador_solicitudes_IO(void);
void* atender_solicitudes_IO(void*);
char* esperar_ID(int);

// peticiones
int inicializar_manejador_peticiones_IO(void);
void* atender_peticiones_IO (void*);
int enviar_peticion_IO(t_peticion_IO*, int);
t_peticion_IO* crear_peticion_IO(char*, int, t_pcb*);
void destruir_peticion_IO(void*);

// mensajes
int lanzar_receptor_mensajes_IO(t_dispositivo_IO*);
void* escuchar_mensajes_IO (void*);
t_codigo_mensaje_IO esperar_codigo_mensaje_IO(int);
t_mensaje_IO* crear_mensaje_IO(t_dispositivo_IO*, t_codigo_mensaje_IO);
void destruir_mensaje_IO(void*);

// dispositivos
t_dispositivo_IO* crear_dispositivo(char*, int);
void registrar_dispositivo(t_dispositivo_IO*);
void mostrar_dispositivos(void);
void imprimir_dispositivo(void*);
t_dispositivo_IO* buscar_dispositivo_por_ID(char*);
void destruir_dispositivo(void*);

// otros
void destruir_proceso(void*);

#endif
#ifndef COMUNICACION_CON_IO_H
#define COMUNICACION_CON_IO_H

#define CANT_LISTAS_IO 4
#define CANT_MUTEXES_IO 4
#define CANT_SEMAFOROS_IO 2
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
    int PID_ejecutando;
    t_list* PIDs_esperando;
} t_dispositivo_IO;

typedef struct{
    char* ID_dispositivo;
    int fd_conexion;
    int tiempo_de_uso;
    int PID;
} t_peticion_IO;

typedef enum{
    FIN_DE_IO,
    DESCONEXION,
    NUEVA_CONEXION
} t_codigo_mensaje_IO;

typedef struct{
    char* ID_dispositivo;
    int fd_conexion;
    t_codigo_mensaje_IO codigo_mensaje;
} t_mensaje_IO;

extern t_list* dispositivos_IO;
extern t_list* mensajes_IO;
extern t_list* peticiones_IO;
extern t_list* peticiones_pendientes;
extern t_list** listas_IO[CANT_LISTAS_IO];

extern pthread_mutex_t mutex_dispositivos_IO;
extern pthread_mutex_t mutex_mensajes_IO;
extern pthread_mutex_t mutex_peticiones_IO;
extern pthread_mutex_t mutex_peticiones_pendientes;
extern pthread_mutex_t* mutexes_IO[CANT_MUTEXES_IO];

extern sem_t hay_mensaje_IO;
extern sem_t hay_peticion_IO;
extern sem_t* semaforos_IO[CANT_SEMAFOROS_IO];

extern int fd_escucha_IO;

// inicio y fin de comunicacion
int iniciar_comunicacion_IO(void);
int finalizar_comunicacion_IO(void);

// manejador de solicitudes
int lanzar_manejador_solicitudes_IO(void);
void* atender_solicitudes_IO(void*);
char* esperar_ID(int);

// receptor de mensajes
int lanzar_receptor_mensajes_IO(t_dispositivo_IO*);
void* escuchar_mensajes_IO(void*);
t_codigo_mensaje_IO esperar_codigo_mensaje_IO(int);

// manejador de mensajes
int lanzar_manejador_mensajes_IO(void);
void* atender_mensajes_IO(void*);
void atender_peticion_pendiente(int);

// manejador de peticiones
int lanzar_manejador_peticiones_IO(void);
void* atender_peticiones_IO(void*);
int enviar_peticion_IO(t_peticion_IO*, int);

// auxiliares de peticiones
t_peticion_IO* crear_peticion_IO(char*, int, int, int);
void imprimir_peticion(t_peticion_IO*);
void cargar_peticion_IO(t_peticion_IO*);
void destruir_peticion_IO(void*);
void cargar_peticion_pendiente(t_peticion_IO*);
void quitar_peticion_pendiente(t_peticion_IO*);
void destruir_peticion_pendiente(int);
void imprimir_peticion_pendiente(void*);
void mostrar_peticiones_pendientes(void);
t_peticion_IO* buscar_peticion_pendiente(int);
void actualizar_peticion_pendiente(int, int);

// auxiliares de mensajes
t_mensaje_IO* crear_mensaje_IO(char*, int, t_codigo_mensaje_IO);
void cargar_mensaje_IO(t_mensaje_IO*);
void destruir_mensaje_IO(void*);

// auxiliares de dispositivos
t_dispositivo_IO* crear_dispositivo(char*, int);
void cargar_dispositivo(t_dispositivo_IO*);
void quitar_dispositivo(t_dispositivo_IO*);
void mostrar_dispositivos(void);
void imprimir_dispositivo(void*);
char* mostrar_estado_disp(t_estado_IO);
void mostrar_PIDs_esperando(t_dispositivo_IO*);
void imprimir_PIDs_esperando(void*);
t_dispositivo_IO* buscar_disp_optimo(char*);
t_dispositivo_IO* buscar_disp_por_ID(char*);
t_dispositivo_IO* buscar_disp_por_socket(int);
t_dispositivo_IO* buscar_otra_instancia(t_dispositivo_IO*);
void destruir_dispositivo(void*);

// procesos y dispositivos
void poner_a_ejecutar_IO(t_dispositivo_IO*, int);
void poner_en_cola_de_espera(t_dispositivo_IO*, int);
void transferir_procesos_en_espera(t_dispositivo_IO*, t_dispositivo_IO*);
void finalizar_procesos_en_espera(t_dispositivo_IO*);

#endif
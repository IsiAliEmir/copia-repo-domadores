#ifndef UTILS_H
#define UTILS_H

#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>

#include <signal.h>
#include <unistd.h>
#include <netdb.h>
#include <string.h>
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/socket.h>
#include <readline/readline.h>

#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>

#define HANDSHAKE 777

typedef enum{
	MENSAJE,
	PAQUETE
} op_code_de_envio;

// Comunicacion cliente -> servidor
int crear_conexion(char*, char*, t_log*);
int enviar_saludo(int, t_log*);

// Comunicacion servidor -> cliente
int iniciar_servidor(char*, t_log*);
int esperar_cliente(int, t_log*);
int esperar_saludo(int, t_log*);

// Inicializacion de variables globales
int inicializar_listas(t_list**[], int, t_log*);
int inicializar_mutexes(pthread_mutex_t*[], int, t_log*);
int inicializar_semaforos(sem_t*[], int, t_log*);

// Destruccion de variables globales
int joinear_hilos(pthread_t*[], int, t_log*);
int destruir_semaforos(sem_t*[], int, t_log*);
int destruir_mutexes(pthread_mutex_t*[], int, t_log*);
void cerrar_socket(int, t_log*);

#endif
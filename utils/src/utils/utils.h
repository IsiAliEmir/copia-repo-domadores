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

int crear_conexion(char*, char*, t_log*);
int iniciar_servidor(char*, t_log*);
int esperar_cliente(int, t_log*);
void enviar_saludo(int, t_log*);
void esperar_saludo(int, t_log*);

#endif
#ifndef CLIENTE_H
#define CLIENTE_H

#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>

#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>
#include <readline/readline.h>

#include <signal.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netdb.h>
#include <string.h>
#include <errno.h>
#include <pthread.h>
#include "utils.h"

#define HANDSHAKE 777

/*
//old
typedef struct
{
	int size;
	void* stream;
} t_buffer;

typedef struct
{
	op_code_de_envio codigo_operacion;
	t_buffer* buffer;
} t_paquete;
//old
*/

int crear_conexion(char*, char*, t_log*);

/*
void enviar_mensaje(char*, int);
void* serializar_paquete(t_paquete*, int);
void eliminar_paquete(t_paquete*);
*/

#endif /* CLIENTE_H_ */

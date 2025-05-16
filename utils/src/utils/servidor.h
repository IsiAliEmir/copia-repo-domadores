#ifndef SERVIDOR_H
#define SERVIDOR_H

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

extern t_log* logger;

int iniciar_servidor(char*, t_log*);
int esperar_cliente(int, t_log*);
/*
int recibir_operacion(int);
void* recibir_buffer(int*, int);
void recibir_mensaje(int, t_log*);
t_list* recibir_paquete(int);
*/

#endif /* SERVIDOR_H_ */
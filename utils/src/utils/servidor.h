#ifndef SERVIDOR_H
#define SERVIDOR_H

#include <stdlib.h>
#include <stdio.h>

#include<commons/log.h>
#include<commons/string.h>
#include<commons/config.h>
#include<readline/readline.h>

#include<signal.h>
#include<unistd.h>
#include<sys/socket.h>
#include<netdb.h>
#include<string.h>

#define PUERTO "4446"

typedef enum
{
	MENSAJE,
	PAQUETE
}op_code;

extern t_log* logger;

int iniciar_servidor(char*);
int esperar_cliente(int);
int recibir_operacion(int);
void* recibir_buffer(int*, int);
void recibir_mensaje(int);
t_list* recibir_paquete(int);

#endif /* SERVIDOR_H_ */
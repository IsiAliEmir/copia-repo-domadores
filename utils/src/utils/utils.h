#ifndef UTILS_H_
#define UTILS_H_

#include <stdlib.h>
#include <stdio.h>
#include <commons/log.h>

typedef enum{
	MENSAJE,
	PAQUETE
}op_code_de_envio;

extern t_log* logger;

t_log * crear_logger(void);

#endif
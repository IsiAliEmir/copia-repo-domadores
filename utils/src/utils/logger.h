#ifndef _LOGGER_H_
#define LOGGER_H_

#include <stdlib.h>
#include <stdio.h>
#include <commons/log.h>

extern t_log* logger;

t_log * crear_logger(void);

#endif
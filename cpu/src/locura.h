#ifndef LOCURA_H
#define LOCURA_H

#include <stdlib.h>
#include <stdio.h>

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
//#include "utils.h"
/*check arriba*/

typedef struct{
    int socket; //Socket de conexion
    int HS_module; //El modulo cliente que quiere hacer handshake es:
} t_client_connection;

typedef enum{
    HSKERNEL,
    HSCPU,
    HSCPUINTERRUPTION,
    HSIO,
    HSMEMORIA,
    HSOK,
    HSFAIL
} hs_code;

#endif /* LOCURA_H_ */
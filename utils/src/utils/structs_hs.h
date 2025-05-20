#ifndef STRUCTS_HS_H
#define STRUCTS_HS_H

#include <sys/socket.h>
#include <commons/log.h>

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

int hs_server_to_module_get_type(int, hs_code, t_log*);
bool hs_client_to_module_valid(int, hs_code, hs_code, t_log*);

#endif /* STRUCTSHS_H_ */
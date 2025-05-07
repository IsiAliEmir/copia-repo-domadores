#ifndef STRUCTSHS_H
#define STRUCTSHS_H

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

#endif /* STRUCTSHS_H_ */
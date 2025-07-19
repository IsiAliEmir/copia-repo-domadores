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

typedef enum{
    CPU_ID,
    DISPATCH_PROCESO,
    CREAR_PROCESO,
    FINALIZAR_PROCESO,
    DUMPEAR_PROCESO,
    SWAPEAR_PROCESO,
    DES_SWAPEAR_PROCESO,
    OK_MEMORIA,
    SUCCESS,
    SIZE_ERROR,
    //PATH_ERROR
    //Memoria recibe de CPU: procesar_peticion_cpu()
    INFO_ESQUEMA_MEMORIA,
    OBTENER_DIRECCION_FISICA,
    RECIBIR_DIRECCION_FISICA,
    OBTENER_INSTRUCCION,
    READ_MEM,
    WRITE_MEM,
    SOLICITAR_CONTENIDO_FRAME,
    ENVIAR_CONTENIDO_FRAME,
    ACTUALIZAR_FRAME_COMPLETO,
    //Memoria envia a CPU: Instruccion del PID recibido o le dice que PID no encontrado. En memoria obtener_instruccion()
    INSTRUCCION,
    PID_NOT_FOUND,
    INSTRUCCION_NOT_FOUND,
    //CPU
    MOTIVO_DESALOJO,
    TLB_ACTIVADA,
    TLB_DESACTIVADA,
    CACHE_DESACTIVADA,
    CACHE_ACTIVADA,
    RECIBIR_INTERRUPCION
} op_code;

typedef enum{
    NONE,
    CONTINUE,
    M_DUMP_MEMORY,
    M_IO,
    M_INIT_PROC,
    M_EXIT,
    M_INTERRUPT,
    SEGFAULT
} t_motivo_desalojo;

int hs_server_to_module_get_type(int, hs_code, t_log*);
bool hs_client_to_module_valid(int, hs_code, hs_code, t_log*);

#endif /* STRUCTSHS_H_ */
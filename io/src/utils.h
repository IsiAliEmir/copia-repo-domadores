#ifndef UTILS_H
#define UTILS_H

#include <utils/cliente.h>

typedef enum{
    SALUDO,
    ID,
    PID,
    TIEMPO,
    FIN_DE_IO,
    DESCONEXION
} t_opcode;

extern t_log* logger_io;
extern t_config* config_io;
extern char* ip_kernel;
extern char* puerto_kernel;
extern char* log_level;
extern int fd_conexion;

void crear_logger_io(void);
void crear_config_io(void);
void extraer_parametros_io(void);
void iniciar_programa(int);
void enviar_mensaje_kernel(t_opcode);
void enviar_identificacion(char*);
void esperar_peticiones(void);
void esperar_PID(int*);
void esperar_tiempo(int*);
void enviar_aviso_fin_de_IO(void);
void enviar_aviso_desconexion(void);
void cerrar_socket(int);
void finalizar_programa(int);

void enviar_saludo(int, t_log*); // mandarlo a un utils general.

#endif

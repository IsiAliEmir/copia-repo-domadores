#ifndef UTILS_IO_H
#define UTILS_IO_H

#include <utils/utils.h>

typedef enum{
    FIN_DE_IO,
    DESCONEXION,
    NUEVA_CONEXION
} t_codigo_mensaje_IO;

extern t_log* logger_IO;
extern t_config* config_IO;
extern char* IP_kernel;
extern char* puerto_kernel;
extern char* log_level;
extern int fd_conexion;

void crear_logger_IO(void);
void crear_config_IO(void);
void extraer_parametros_IO(void);
void iniciar_programa(int);
void enviar_identificacion(char*);
void esperar_peticiones(void);
void esperar_PID(int*);
void esperar_tiempo(int*);
void enviar_aviso_fin_de_IO(void);
void enviar_aviso_desconexion(void);
void finalizar_programa(int);

#endif

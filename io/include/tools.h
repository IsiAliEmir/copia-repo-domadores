#ifndef TOOLS_H_
#define TOOLS_H_

#include <utils/client/cliente.h>

extern t_log* logger_io;
extern t_config* config_io;

extern char* ip_kernel;
extern char* puerto_kernel;
extern char* log_level;

void iniciar_programa_io(void);
void crear_logger_io(void);
void crear_config_io(void);
void extraer_parametros_io(void);
void finalizar_programa_io(void);

#endif /* TOOLS_H_ */
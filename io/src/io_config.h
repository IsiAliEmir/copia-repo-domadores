#include <utils/config.h>
#include <utils/utils.h>
#include <commons/string.h>

typedef struct {
    char* ip_kernel;
    char* puerto_kernel;
    char* log_level;
} io_config_t;

void cargar_configuracion_io(char* path);

extern io_config_t* io_config;
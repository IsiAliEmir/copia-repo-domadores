#include <utils/config.h>
#include <utils/utils.h>
#include <commons/string.h>

typedef struct {
    char* ip_memoria;
    char* puerto_memoria;
    char* puerto_escucha_dispatch;
    char* puerto_escucha_interrupt;
    char* puerto_escucha_io;
    char* algoritmo_corto_plazo;
    char* algoritmo_ingreso_a_ready;
    char* alfa;
    char* tiempo_suspension;
    char* log_level;
} kernel_config_t;

void cargar_configuracion_kernel(char* path);

extern kernel_config_t* kernel_config;
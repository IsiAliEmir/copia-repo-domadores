#include <utils/config.h>
#include <utils/utils.h>

typedef struct{
    char* ip_memoria;
    char* puerto_memoria;
    char* ip_kernel;
    char* puerto_kernel_dispatch;
    char* puerto_kernel_interrupt;
    char* entradas_tlb;
    char* reemplazo_tlb;
    char* entradas_cache;
    char* reemplazo_cache;
    char* retardo_cache;
    char* log_level;
} cpu_config_t;

void cargar_configuracion_cpu(char*);
void destroy_config();

extern cpu_config_t* cpu_config;
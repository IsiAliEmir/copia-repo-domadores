#include <utils/cliente.h>

// -------------------------------------------------------
// Variables globales y prototipos de funciones (cpu_utils.h)
// -------------------------------------------------------

t_log* logger_cpu;
t_config* config_cpu;

char* ip_memoria;
char* puerto_memoria;
char* ip_kernel;
char* puerto_kernel_dispatch;

void iniciar_programa_cpu(void);
void crear_logger_cpu(void);
void crear_config_cpu(void);
void extraer_parametros_cpu(void);
void finalizar_programa_cpu(void);

// -------------------------------------------------------
// Programa principal (cpu_main.c)
// -------------------------------------------------------

int main(int argc, char* argv[]){
    int conexion_memoria, conexion_kernel;
    // memoria
    iniciar_programa_cpu();
    conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_cpu);
    if(conexion_memoria != -1){
        enviar_mensaje("HOLA MEMORIA", conexion_memoria);
        close(conexion_memoria);
    }
    // kernel
    conexion_kernel = crear_conexion(ip_kernel, puerto_kernel_dispatch, logger_cpu);
    printf("SOCKET KERNEL: %d\n", conexion_kernel);
    if(conexion_kernel != -1){
        enviar_mensaje("HOLA KERNEL", conexion_kernel);
        close(conexion_kernel);
    }
    finalizar_programa_cpu();
    return 0;
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (cpu_utils.c)
// -------------------------------------------------------

void iniciar_programa_cpu(){
    crear_logger_cpu();
    log_info(logger_cpu, "Inicio de CPU.");
    crear_config_cpu();
    extraer_parametros_cpu();
}

void crear_logger_cpu(){
    if((logger_cpu = log_create("cpu.log", "CPU", true, LOG_LEVEL_INFO)) == NULL)
    {
        printf("Error. No se pudo crear el logger.\n"); // es el unico printf. Luego siempre usamos logs.
        abort();
    }
}

void crear_config_cpu(){
    if((config_cpu = config_create("../cpu.config")) == NULL) // ejecutar desde /bin y en Bash.
    {
        log_error(logger_cpu, "Error. No se pudo crear el config.\n");
        abort();
    }
}

void extraer_parametros_cpu(){
    ip_memoria = config_get_string_value(config_cpu, "IP_MEMORIA");
    puerto_memoria = config_get_string_value(config_cpu, "PUERTO_MEMORIA");
    ip_kernel = config_get_string_value(config_cpu, "IP_KERNEL");
    puerto_kernel_dispatch = config_get_string_value(config_cpu, "PUERTO_KERNEL_DISPATCH");
}

void finalizar_programa_cpu(){
    log_info(logger_cpu, "Fin de CPU.");
    log_destroy(logger_cpu);
    config_destroy(config_cpu);
}
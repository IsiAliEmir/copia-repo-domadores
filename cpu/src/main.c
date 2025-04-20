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
char* puerto_kernel_interrupt;
char* entradas_tlb;
char* reemplazo_tlb;
char* entradas_cache;
char* reemplazo_cache;
char* retardo_cache;
char* log_level;

void iniciar_programa_cpu(void);
void crear_logger_cpu(void);
void crear_config_cpu(void);
void extraer_parametros_cpu(void);
void finalizar_programa_cpu(void);

// -------------------------------------------------------
// Programa principal (cpu_main.c)
// -------------------------------------------------------

int main(int argc, char* argv[]){
    int conexion_memoria, conexion_kernel_dispatch, conexion_kernel_interrupt;

    int handshake_io = 777;
	int result_io;

    iniciar_programa_cpu();

    // -------------------------------------------------------
    // Conexion y handshake con Memoria
    // -------------------------------------------------------
    log_info(logger_cpu, "Iniciando conexion con Memoria...");
    conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_cpu);

    if(conexion_memoria != -1){
        log_info(logger_cpu, "Inicio de handshake.");
        //enviar_mensaje("HOLA MEMORIA", conexion_memoria);
        send(conexion_memoria, &handshake_io, sizeof(int), 0);
        log_info(logger_cpu, "Esperando respuesta del servidor...");
        recv(conexion_memoria, &result_io, sizeof(int), MSG_WAITALL);

        if(result_io == 1)
            log_info(logger_cpu, "El handshake fue exitoso.");
        else
            log_error(logger_cpu, "Error en el handshake.");

        close(conexion_memoria);
    }

    // -------------------------------------------------------
    // Conexion y handshake con Kernel (Dispatch)
    // -------------------------------------------------------

    log_info(logger_cpu, "Iniciando conexion con Kernel (Dispatch)...");
    conexion_kernel_dispatch = crear_conexion(ip_kernel, puerto_kernel_dispatch, logger_cpu);

    if(conexion_kernel_dispatch != -1){
        log_info(logger_cpu, "Inicio de handshake.");
        //enviar_mensaje("HOLA KERNEL", conexion_kernel_dispatch);
        send(conexion_kernel_dispatch, &handshake_io, sizeof(int), 0);
        log_info(logger_cpu, "Esperando respuesta del servidor...");
        recv(conexion_kernel_dispatch, &result_io, sizeof(int), MSG_WAITALL);

        if(result_io == 1)
            log_info(logger_cpu, "El handshake fue exitoso.");
        else
            log_error(logger_cpu, "Error en el handshake.");

        close(conexion_kernel_dispatch);
    }
    
    // -------------------------------------------------------
    // Conexion y handshake con Kernel (Interrupt)
    // -------------------------------------------------------

    log_info(logger_cpu, "Iniciando conexion con Kernel (Interrupt)...");
    conexion_kernel_interrupt = crear_conexion(ip_kernel, puerto_kernel_interrupt, logger_cpu);

    if(conexion_kernel_interrupt != -1){
        log_info(logger_cpu, "Inicio de handshake.");
        //enviar_mensaje("HOLA KERNEL", conexion_kernel_interrupt);
        send(conexion_kernel_interrupt, &handshake_io, sizeof(int), 0);
        log_info(logger_cpu, "Esperando respuesta del servidor...");
        recv(conexion_kernel_interrupt, &result_io, sizeof(int), MSG_WAITALL);

        if(result_io == 1)
            log_info(logger_cpu, "El handshake fue exitoso.");
        else
            log_error(logger_cpu, "Error en el handshake.");

        close(conexion_kernel_interrupt);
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
    puerto_kernel_interrupt = config_get_string_value(config_cpu, "PUERTO_KERNEL_INTERRUPT");
    entradas_tlb = config_get_string_value(config_cpu, "ENTRADAS_TLB");
    reemplazo_tlb = config_get_string_value(config_cpu, "REEMPLAZO_TLB");
    entradas_cache = config_get_string_value(config_cpu, "ENTRADAS_CACHE");
    reemplazo_cache = config_get_string_value(config_cpu, "REEMPLAZO_CACHE");
    retardo_cache = config_get_string_value(config_cpu, "RETARDO_CACHE");
    log_level = config_get_string_value(config_cpu, "LOG_LEVEL");
}

void finalizar_programa_cpu(){
    log_info(logger_cpu, "Fin de CPU.");
    log_destroy(logger_cpu);
    config_destroy(config_cpu);
}
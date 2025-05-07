#include <utils/cliente.h>
#include <utils/structsHS.h>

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

void crear_logger_cpu(void);
void crear_config_cpu(void);
void extraer_parametros_cpu(void);
void enviar_saludo(int, t_log*);

bool hs_client_to_module_valid(int, hs_code, hs_code, t_log*); //mejor void no?

// -------------------------------------------------------
// Programa principal (cpu_main.c)
// -------------------------------------------------------

int main(int argc, char* argv[]){
    crear_logger_cpu();
    crear_config_cpu();
    extraer_parametros_cpu();
    log_info(logger_cpu, "Inicio de CPU.");

    log_trace(logger_cpu, "Inicio de conexion con Memoria.");
    int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_cpu);

    if(fd_conexion_memoria != -1){
        //log_info(logger_cpu, "Inicio de handshake.");
        //enviar_saludo(fd_conexion_memoria, logger_cpu);
        hs_client_to_module_valid(fd_conexion_memoria, HSCPU, HSMEMORIA, logger_cpu);
        close(fd_conexion_memoria);
    }
    else{
        log_error(logger_cpu, "Error al conectar con la memoria");
        //se hace close del socket -1?
        //return;
    }

    /*
    // -------------------------------------------------------
    // Conexion y handshake con Memoria
    // -------------------------------------------------------
    
    log_trace(logger_cpu, "Inicio de conexion con Memoria.");
    int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_cpu);
    if(fd_conexion_memoria != -1)
    {
        log_info(logger_cpu, "Inicio de handshake.");
        enviar_saludo(fd_conexion_memoria, logger_cpu);
        close(fd_conexion_memoria);
    }
    
    // -------------------------------------------------------
    // Conexion y handshake con Kernel (Dispatch)
    // -------------------------------------------------------

    log_trace(logger_cpu, "Inicio de conexion con Kernel (Dispatch).");
    int fd_conexion_kernel_dispatch = crear_conexion(ip_kernel, puerto_kernel_dispatch, logger_cpu);
    if(fd_conexion_kernel_dispatch != -1)
    {
        log_info(logger_cpu, "Inicio de handshake.");
        enviar_saludo(fd_conexion_kernel_dispatch, logger_cpu);
        close(fd_conexion_kernel_dispatch);
    }
    
    // -------------------------------------------------------
    // Conexion y handshake con Kernel (Interrupt)
    // -------------------------------------------------------

    log_trace(logger_cpu, "Inicio de conexion con Kernel (Interrupt).");
    int fd_conexion_kernel_interrupt = crear_conexion(ip_kernel, puerto_kernel_interrupt, logger_cpu);
    if(fd_conexion_kernel_interrupt != -1)
    {
        log_info(logger_cpu, "Inicio de handshake.");
        enviar_saludo(fd_conexion_kernel_interrupt, logger_cpu);
        close(fd_conexion_kernel_interrupt);
    }
    */
    
    log_info(logger_cpu, "Fin de CPU.");
    log_destroy(logger_cpu);
    config_destroy(config_cpu);
    return 0;
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (cpu_utils.c)
// -------------------------------------------------------

void crear_logger_cpu(){
    if((logger_cpu = log_create("cpu.log", "CPU", true, LOG_LEVEL_TRACE)) == NULL)
    {
        printf("Error. No se pudo crear el logger."); // es el unico printf. Luego siempre usamos logs.
        abort();
    }
}

void crear_config_cpu(){
    if((config_cpu = config_create("../cpu.config")) == NULL) // ejecutar desde /bin y en Bash.
    {
        log_error(logger_cpu, "Error. No se pudo crear el config.");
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

void enviar_saludo(int fd_conexion, t_log* logger) // se puede dejar en /utils/cliente.c y /utils/cliente.h
{
    int handshake = 777;
	int result;
	if(send(fd_conexion, &handshake, sizeof(int), 0) == -1)
    {
        log_error(logger, "Error. No se pudo enviar el saludo (%s).", strerror(errno));
        return;
    }
    log_info(logger, "Esperando respuesta del servidor...");
	if(recv(fd_conexion, &result, sizeof(int), MSG_WAITALL) == -1)
    {
        log_error(logger, "Error. No se pudo recibir la respuesta (%s).", strerror(errno));
        return;
    }
	if(result == 1)
		log_info(logger, "Handshake exitoso.");
	else
		log_error(logger, "Error. Lo recibido y lo enviado no coinciden.");
}

bool hs_client_to_module_valid(int socket_server, hs_code hs_module_origin, hs_code hs_module_expected, t_log *logger){
    int HS_Recv_A = -1;
    int HS_Send_A = -1;
    int HS_Origin = hs_module_origin;
    int HS_Expected = hs_module_expected;

    // Mando quien soy
    send(socket_server, &HS_Origin, sizeof(int), 0);

    // Recibo quien es el otro
    recv(socket_server, &HS_Recv_A, sizeof(int), MSG_WAITALL);

    // Chequeo si es el modulo que espero
    if (HS_Recv_A == HS_Expected){
        log_info(logger, "Handshake valido - Conexion aceptada");
        HS_Send_A = HSOK;
    }
    else{
        log_warning(logger, "Handshake invalido - Conexion rechazada");
        HS_Send_A = HSFAIL;
    }
    
    // Mando estado del handshake. Confirmacion o no de la conexion.
    send(socket_server, &HS_Send_A, sizeof(int), 0);

    return (HS_Send_A == HSOK);
}
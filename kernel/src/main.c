#include <utils/cliente.h>
#include <utils/servidor.h>

// -------------------------------------------------------
// Variables globales y prototipos de funciones (kernel_utils.h)
// -------------------------------------------------------

t_log* logger_kernel;
t_config* config_kernel;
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

void crear_logger_kernel();
void crear_config_kernel();
void extraer_parametros_kernel();
void enviar_saludo(int, t_log*);
void esperar_saludo(int, t_log*); 

// -------------------------------------------------------
// Programa principal (kernel_main.c)
// -------------------------------------------------------

int main()
{
	crear_logger_kernel();
    crear_config_kernel();
    extraer_parametros_kernel();
	log_info(logger_kernel, "Inicio de Kernel.");

	// -------------------------------------------------------
	// Conexion y handshake con Memoria (como cliente)
	// -------------------------------------------------------

	log_trace(logger_kernel, "Inicio de conexion con Memoria.");
    int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_kernel);
	if(fd_conexion_memoria != -1)
    {
        log_info(logger_kernel, "Inicio de handshake.");
        enviar_saludo(fd_conexion_memoria, logger_kernel);
		close(fd_conexion_memoria);
    }

	// -------------------------------------------------------
	// Conexion y handshake con IO (como server)
	// -------------------------------------------------------
	
	log_trace(logger_kernel, "Inicio de conexion con IO.");
	int fd_escucha_io = iniciar_servidor(puerto_escucha_io, logger_kernel);
	int fd_conexion_io = -1;

	if(fd_escucha_io != -1)
	{
		log_info(logger_kernel, "Esperando solicitudes de conexion...");
		fd_conexion_io = esperar_cliente(fd_escucha_io, logger_kernel);
	}
	if(fd_conexion_io != -1)
    {
        log_info(logger_kernel, "Inicio de handshake.");
        esperar_saludo(fd_conexion_io, logger_kernel);
		close(fd_conexion_io);
		close(fd_escucha_io);
    }

	// -------------------------------------------------------
	// Conexion y handshake con CPU (Dispatch) (como server)
	// -------------------------------------------------------

	log_trace(logger_kernel, "Inicio de conexion con CPU (Dispatch).");
	int fd_escucha_cpu_dispatch = iniciar_servidor(puerto_escucha_dispatch, logger_kernel);
	int fd_conexion_cpu_dispatch = -1;
	
	if(fd_escucha_cpu_dispatch != -1)
	{
		log_info(logger_kernel, "Esperando solicitudes de conexion...");
		fd_conexion_cpu_dispatch = esperar_cliente(fd_escucha_cpu_dispatch, logger_kernel);
	}
	if(fd_conexion_cpu_dispatch != -1)
    {
        log_info(logger_kernel, "Inicio de handshake.");
        esperar_saludo(fd_conexion_cpu_dispatch, logger_kernel);
		close(fd_conexion_cpu_dispatch);
		close(fd_escucha_cpu_dispatch);
    }

	// -------------------------------------------------------
	// Conexion y handshake con CPU (Interrupt) (como server)
	// -------------------------------------------------------

	log_trace(logger_kernel, "Inicio de conexion con CPU (Interrupt).");
	int fd_escucha_cpu_interrupt = iniciar_servidor(puerto_escucha_interrupt, logger_kernel);
	int fd_conexion_cpu_interrupt = -1;
	
	if(fd_escucha_cpu_interrupt != -1)
	{
		log_info(logger_kernel, "Esperando solicitudes de conexion...");
		fd_conexion_cpu_interrupt = esperar_cliente(fd_escucha_cpu_interrupt, logger_kernel);
	}
	if(fd_conexion_cpu_interrupt != -1)
    {
        log_info(logger_kernel, "Inicio de handshake.");
        esperar_saludo(fd_conexion_cpu_interrupt, logger_kernel);
		close(fd_conexion_cpu_interrupt);
		close(fd_escucha_cpu_interrupt);
    }

	log_info(logger_kernel, "Fin de Kernel.");
	log_destroy(logger_kernel);
	config_destroy(config_kernel);
	return EXIT_SUCCESS;
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (kernel_utils.c)
// -------------------------------------------------------

void crear_logger_kernel()
{
    if((logger_kernel = log_create("kernel.log", "KERNEL", true, LOG_LEVEL_TRACE)) == NULL)
    {
        printf("Error. No se pudo crear el logger.");
        abort();
    }
}

void crear_config_kernel()
{
    if((config_kernel = config_create("../kernel.config")) == NULL)
    {
        log_error(logger_kernel, "Error. No se pudo crear el config.");
        abort();
    }
}

void extraer_parametros_kernel()
{
	ip_memoria = config_get_string_value(config_kernel, "IP_MEMORIA");
    puerto_memoria = config_get_string_value(config_kernel, "PUERTO_MEMORIA");
    puerto_escucha_dispatch = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_DISPATCH");
    puerto_escucha_interrupt = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_INTERRUPT");
    puerto_escucha_io = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_IO");
    algoritmo_corto_plazo = config_get_string_value(config_kernel, "ALGORITMO_CORTO_PLAZO");
    algoritmo_ingreso_a_ready = config_get_string_value(config_kernel, "ALGORITMO_INGRESO_A_READY");
    alfa = config_get_string_value(config_kernel, "ALFA");
    tiempo_suspension = config_get_string_value(config_kernel, "TIEMPO_SUSPENSION");
    log_level = config_get_string_value(config_kernel, "LOG_LEVEL");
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

void esperar_saludo(int fd_conexion, t_log* logger) // se puede dejar en /utils/servidor.c y /utils/servidor.h
{
	int handshake;
	int resultado; // OK es 1, error es 0.

	log_info(logger, "Esperando saludo del cliente...");
	if(recv(fd_conexion, &handshake, sizeof(int), MSG_WAITALL) == -1)
    {
        log_error(logger, "Error. No se pudo recibir el saludo (%s).", strerror(errno));
        return;
    }
	resultado = (handshake == 777) ? 1 : 0;

	if (send(fd_conexion, &resultado, sizeof(int), 0) == -1) {
        log_error(logger, "Error. No se pudo enviar la respuesta (%s).", strerror(errno));
        return;
    }
	log_info(logger, "Fin del handshake.");
}
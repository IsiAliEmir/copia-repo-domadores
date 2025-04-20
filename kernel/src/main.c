#include <utils/cliente.h>
#include <utils/servidor.h>

// -------------------------------------------------------
// Variables globales y prototipos de funciones (.h)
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

void iniciar_programa_kernel();
void crear_logger_kernel();
void crear_config_kernel();
void extraer_parametros_kernel();
void saludar_a_servidor(int, t_log*);
void finalizar_programa_kernel();

// -------------------------------------------------------
// Programa principal (.c)
// -------------------------------------------------------

int main(){
	iniciar_programa_kernel();

	// -------------------------------------------------------
	// Conexion y handshake con memoria (como cliente)
	// -------------------------------------------------------

	log_info(logger_kernel, "Inicio de conexion con Memoria.");
    int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_kernel); // esto hace socket() y connect().
    saludar_a_servidor(fd_conexion_memoria, logger_kernel); // esto hace el send() y recv() del handshake.

	/*--------------------------El KERNEL SE UTILIZA COMO SERVER PARA 3 COMPONENTES. DESCOMENTAR UNO Y COMENTAR AQUELLOS QUE NO USEN.--------------------------*/
	/*-------------Posteriormente se usaran hilos para manejar el socket escucha por un lado y los sockets de conexion por otro---------------------------------------------*/

	// -------------------------------------------------------
	// Conexion y handshake con IO (como server)
	// -------------------------------------------------------
	
	/*
	int fd_escucha_io = iniciar_servidor(puerto_escucha_io, logger_kernel); // esto hace socket(), bind() y listen().
	int fd_conexion_io = esperar_cliente(fd_escucha_io, logger_kernel); // esto hace accept().

	int handshake_io;
	int resultOK_io = 1;
	int resultError_io = 0;

	log_info(logger_kernel, "Esperando saludo del cliente...");
	recv(fd_conexion_io, &handshake_io, sizeof(int), MSG_WAITALL);
	if (handshake_io == 777) 
    	send(fd_conexion_io, &resultOK_io, sizeof(int), 0);
	else 
    	send(fd_conexion_io, &resultError_io, sizeof(int), 0);
	log_info(logger_kernel, "Fin del handshake.");
	*/

	// -------------------------------------------------------
	// Conexion y handshake con CPU (Dispatch) (como server)
	// -------------------------------------------------------

	/*
	int fd_escucha_cpu_dispatch = iniciar_servidor(puerto_escucha_dispatch, logger_kernel); // esto hace socket(), bind() y listen().
	int fd_conexion_cpu_dispatch = esperar_cliente(fd_escucha_cpu_dispatch, logger_kernel); // esto hace accept().

	int handshake_io;
	int resultOK_io = 1;
	int resultError_io = 0;

	log_info(logger_kernel, "Esperando saludo del cliente...");

	recv(fd_conexion_cpu_dispatch, &handshake_io, sizeof(int), MSG_WAITALL);
	if (handshake_io == 777) 
    	send(fd_conexion_cpu_dispatch, &resultOK_io, sizeof(int), 0);
	else 
    	send(fd_conexion_cpu_dispatch, &resultError_io, sizeof(int), 0);
	log_info(logger_kernel, "Fin del handshake.");
	*/

	// -------------------------------------------------------
	// Conexion y handshake con CPU (Interrupts) (como server)
	// -------------------------------------------------------

	/*
	int fd_escucha_cpu_interrupt = iniciar_servidor(puerto_escucha_interrupt, logger_kernel); // esto hace socket(), bind() y listen().
	int fd_conexion_cpu_interrupt = esperar_cliente(fd_escucha_cpu_interrupt, logger_kernel); // esto hace accept().

	int handshake_io;
	int resultOK_io = 1;
	int resultError_io = 0;

	log_info(logger_kernel, "Esperando saludo del cliente...");

	recv(fd_conexion_cpu_interrupt, &handshake_io, sizeof(int), MSG_WAITALL);
	if (handshake_io == 777) 
    	send(fd_conexion_cpu_interrupt, &resultOK_io, sizeof(int), 0);
	else 
    	send(fd_conexion_cpu_interrupt, &resultError_io, sizeof(int), 0);
	log_info(logger_kernel, "Fin del handshake.");
	*/

	return EXIT_SUCCESS;
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (.c)
// -------------------------------------------------------

void iniciar_programa_kernel()
{
    crear_logger_kernel();
    log_info(logger_kernel, "Inicio de Kernel.");
    crear_config_kernel();
    extraer_parametros_kernel();
}

void crear_logger_kernel()
{
    if((logger_kernel = log_create("kernel.log", "KERNEL", true, LOG_LEVEL_INFO)) == NULL) //TODO: LOG LEVEL INFO O DEBUG? Kernel tenia debug
    {
        printf("Error. No se pudo crear el logger.\n");
        abort();
    }
}

void crear_config_kernel()
{
    if((config_kernel = config_create("../kernel.config")) == NULL)
    {
        log_error(logger_kernel, "Error. No se pudo crear el config.\n");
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

void saludar_a_servidor(int fd_conexion, t_log* logger) // se puede dejar generica en /utils/cliente.c
{
    if (fd_conexion == -1)
    {
        log_error(logger, "Error. No se pudo realizar el handshake.");
        return;
    }
    int handshake = 777;
	int result;

    log_info(logger, "Inicio de handshake.");
	send(fd_conexion, &handshake, sizeof(int), 0);
    log_info(logger, "Esperando respuesta del servidor...");
	recv(fd_conexion, &result, sizeof(int), MSG_WAITALL);
    
	if(result == 1)
		log_info(logger, "El handshake fue exitoso.");
	else
		log_error(logger, "Error en el handshake.");
}

void finalizar_programa_kernel()
{
    log_info(logger_kernel, "Fin de KERNEL.");
    log_destroy(logger_kernel);
    config_destroy(config_kernel);
}

#include <utils/servidor.h>

// -------------------------------------------------------
// Variables globales y prototipos de funciones (memoria_utils.h)
// -------------------------------------------------------

t_log* logger_memoria;
t_config* config_memoria;
char* puerto_escucha;
char* tam_memoria;
char* tam_pagina;
char* cantidad_niveles;
char* retardo_memoria;
char* path_swapfile;
char* retard_swap;
char* log_level;
char* dump_path;

void crear_logger_memoria(void);
void crear_config_memoria(void);
void extraer_parametros_memoria(void);
void esperar_saludo(int, t_log*); 

// -------------------------------------------------------
// Programa principal (memoria_main.c)
// -------------------------------------------------------

int main()
{
	crear_logger_memoria();
    crear_config_memoria();
    extraer_parametros_memoria();
	log_info(logger_memoria, "Inicio de Memoria.");

	int fd_escucha = iniciar_servidor(puerto_escucha, logger_memoria); // abro socket de escucha.

	// -------------------------------------------------------
	// Conexion y handshake con Kernel (como server)
	// -------------------------------------------------------
	
	log_trace(logger_memoria, "Inicio de conexion con Kernel.");
	int fd_conexion_kernel = -1;
	if(fd_escucha != -1)
	{
		log_info(logger_memoria, "Esperando solicitudes de conexion...");
		fd_conexion_kernel = esperar_cliente(fd_escucha, logger_memoria);
	}
	if(fd_conexion_kernel != -1)
    {
        log_info(logger_memoria, "Inicio de handshake.");
        esperar_saludo(fd_conexion_kernel, logger_memoria);
		close(fd_conexion_kernel);
    }

	// -------------------------------------------------------
	// Conexion y handshake con CPU (como server)
	// -------------------------------------------------------

	log_trace(logger_memoria, "Inicio de conexion con CPU.");
	int fd_conexion_cpu = -1;
	if(fd_escucha != -1)
	{
		log_info(logger_memoria, "Esperando solicitudes de conexion...");
		fd_conexion_cpu = esperar_cliente(fd_escucha, logger_memoria);
	}
	if(fd_conexion_cpu != -1)
    {
        log_info(logger_memoria, "Inicio de handshake.");
        esperar_saludo(fd_conexion_cpu, logger_memoria);
		close(fd_conexion_cpu);
    }
	close(fd_escucha); // cierro socket de escucha.

	log_info(logger_memoria, "Fin de Memoria.");
    log_destroy(logger_memoria);
    config_destroy(config_memoria);
	return EXIT_SUCCESS;
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (memoria_utils.c)
// -------------------------------------------------------

void crear_logger_memoria()
{
    if((logger_memoria = log_create("memoria.log", "MEMORIA", true, LOG_LEVEL_TRACE)) == NULL)
    {
        printf("Error. No se pudo crear el logger.");
        abort();
    }
}

void crear_config_memoria()
{
    if((config_memoria = config_create("../memoria.config")) == NULL)
    {
        log_error(logger_memoria, "Error. No se pudo crear el config.");
        abort();
    }
}

void extraer_parametros_memoria()
{
    puerto_escucha = config_get_string_value(config_memoria, "PUERTO_ESCUCHA");
    tam_memoria = config_get_string_value(config_memoria, "TAM_MEMORIA");
    tam_pagina = config_get_string_value(config_memoria, "ENTRADAS_POR_TABLA");
    cantidad_niveles = config_get_string_value(config_memoria, "CANTIDAD_NIVELES");
    retardo_memoria = config_get_string_value(config_memoria, "RETARDO_MEMORIA");
    path_swapfile = config_get_string_value(config_memoria, "PATH_SWAPFILE");
    retard_swap = config_get_string_value(config_memoria, "RETARDO_SWAP");
    log_level = config_get_string_value(config_memoria, "LOG_LEVEL");
    dump_path = config_get_string_value(config_memoria, "DUMP_PATH");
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
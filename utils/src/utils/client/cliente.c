#include "cliente.h"

t_log* iniciar_logger(char* nombre_log, char* modulo)
{
	t_log* nuevo_logger = log_create(nombre_log, modulo, true, LOG_LEVEL_INFO);
	if (nuevo_logger == NULL)
	{
		printf("Error. No se pudo crear el logger.\n");
		abort();
	}

	return nuevo_logger;
}

t_config* iniciar_config(char* archivo_config)
{
	t_config* nuevo_config = config_create(archivo_config);
	if (nuevo_config == NULL)
	{
		printf("Error. No se pudo crear el config.\n");
		abort();
	}

	return nuevo_config;
}

void leer_consola(t_log* logger)
{
	char* leido;

	// La primera te la dejo de yapa
	leido = readline("CONSOLA> ");

	// El resto, las vamos leyendo y logueando hasta recibir un string vacío
	while(strcmp(leido, "") != 0)
	{
		log_info(logger, "%s", leido);
		free(leido);
		leido = readline("CONSOLA> ");
	}
	// ¡No te olvides de liberar las lineas antes de regresar!
	free(leido);
}

void paquete(int conexion)
{
	// Ahora toca lo divertido!
	char* leido;
	t_paquete* paquete;
	paquete = crear_paquete();

	// Leemos y esta vez agregamos las lineas al paquete
	leido = readline("PAQUETE> ");
	while(strcmp(leido, "") != 0)
	{
		agregar_a_paquete(paquete, leido, strlen(leido) + 1);
		free(leido);
		leido = readline("PAQUETE> ");
	}

	// ¡No te olvides de liberar las líneas y el paquete antes de regresar!
	
	enviar_paquete(paquete, conexion);
	free(leido);
	eliminar_paquete(paquete);
}

void terminar_programa(int conexion, t_log* logger, t_config* config)
{	
	log_destroy(logger);
	config_destroy(config);
	liberar_conexion(conexion);
}
#include <utils/servidor.h>

// -------------------------------------------------------
// Variables globales y prototipos de funciones (.h)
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

void iniciar_programa_memoria();
void crear_logger_memoria();
void crear_config_memoria();
void extraer_parametros_memoria();
void finalizar_programa_memoria();

// -------------------------------------------------------
// Programa principal (.c)
// -------------------------------------------------------

int main(){
	iniciar_programa_memoria();

	// -------------------------------------------------------
	// Conexion y handshake con Kernel (como server)
	// -------------------------------------------------------
	
	int fd_escucha_kernel = iniciar_servidor(puerto_escucha, logger_memoria); // esto hace socket(), bind() y listen().
	int fd_conexion_kernel = esperar_cliente(fd_escucha_kernel, logger_memoria); // esto hace accept().

	int handshake_kernel;
	int resultOK_kernel = 1;
	int resultError_kernel = 0;

	log_info(logger_memoria, "Esperando saludo del cliente...");
	recv(fd_conexion_kernel, &handshake_kernel, sizeof(int), MSG_WAITALL);
	if (handshake_kernel == 777) 
    	send(fd_conexion_kernel, &resultOK_kernel, sizeof(int), 0);
	else 
    	send(fd_conexion_kernel, &resultError_kernel, sizeof(int), 0);
	log_info(logger_memoria, "Fin del handshake.");

	// -------------------------------------------------------
	// Conexion y handshake con CPU (como server)
	// -------------------------------------------------------





	/*
	t_list* lista;
	while (1) {
		int cod_op = recibir_operacion(cliente_fd);
		switch (cod_op) {
		case MENSAJE:
			printf("(Switch. Case: MENSAJE)");
			recibir_mensaje(cliente_fd, logger_memoria);
			break;
		//case PAQUETE:
		//	printf("Entre por aca: Caso de envio de paquete");
		//	lista = recibir_paquete(cliente_fd);
		//	log_info(logger, "Me llegaron los siguientes valores:\n");
		//	list_iterate(lista, (void*) iterator);
		//	break;
		case -1:
			//printf("Entre por aca: Caso de error en el receive. valor -1 ");
			printf("(Switch. Case: -1)");
			log_error(logger_memoria, "el cliente se desconecto. Terminando servidor");
			return EXIT_FAILURE;
		default:
			printf("Entre por aca: Caso borde, operacion desconocida");
			log_warning(logger_memoria,"Operacion desconocida. No quieras meter la pata");
			break;
		}
	}
	*/
	
	return EXIT_SUCCESS;
}

void iterator(char* value) {
	log_info(logger,"%s", value);
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (.c)
// -------------------------------------------------------

void iniciar_programa_memoria()
{
    crear_logger_memoria();
    log_info(logger_memoria, "Inicio de Memoria.");
    crear_config_memoria();
    extraer_parametros_memoria();
}

void crear_logger_memoria()
{
    if((logger_memoria = log_create("memoria.log", "MEMORIA", true, LOG_LEVEL_INFO)) == NULL)
    {
        printf("Error. No se pudo crear el logger.\n");
        abort();
    }
}

void crear_config_memoria()
{
    if((config_memoria = config_create("../memoria.config")) == NULL)
    {
        log_error(logger_memoria, "Error. No se pudo crear el config.\n");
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

void finalizar_programa_memoria()
{
    log_info(logger_memoria, "Fin de MEMORIA.");
    log_destroy(logger_memoria);
    config_destroy(config_memoria);
}
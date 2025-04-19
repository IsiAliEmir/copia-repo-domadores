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
void finalizar_programa_kernel();

// -------------------------------------------------------
// Programa principal (.c)
// -------------------------------------------------------

int main(){
	iniciar_programa_kernel();
	int conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_kernel);
	if(conexion_memoria != -1){
		log_info(logger_kernel, "SOY KERNEL, EL CLIENTE");
        enviar_mensaje("HOLA MEMORIA, SOY KERNEL", conexion_memoria);
        close(conexion_memoria);
    }

	// -------------------------------------------------------
	// Conexion y handshake con IO
	// -------------------------------------------------------
	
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

	/* Socket Escucha para CPU: Dispatch */
	
	/*
	int server_fd = iniciar_servidor(puerto_escucha_dispatch, logger_kernel);
	log_info(logger_kernel, "Servidor (Kernel) listo para recibir al cliente\n");
	int cliente_fd = esperar_cliente(server_fd, logger_kernel);
	*/

	/* Socket Escucha para CPU: Interrupts */

	/*
	int server_fd = iniciar_servidor(puerto_escucha_interrupt, logger_kernel);
	log_info(logger_kernel, "Servidor (Kernel) listo para recibir al cliente\n");
	int cliente_fd = esperar_cliente(server_fd, logger_kernel);
	*/

	//TODO: A futuro cuando usemos hilos cambiar nombre de la variable cliente_fd, sino seria el mismo socket siempre. Por ahora dejar uno solo descomentado.

	/*
	t_list* lista;
	while (1) {
		int cod_op = recibir_operacion(cliente_fd);
		switch (cod_op) {
		case MENSAJE:
			printf("(Switch. Case: MENSAJE)");
			recibir_mensaje(cliente_fd, logger_kernel);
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
			log_error(logger_kernel, "el cliente se desconecto. Terminando servidor");
			return EXIT_FAILURE;
		default:
			printf("Entre por aca: Caso borde, operacion desconocida");
			log_warning(logger_kernel,"Operacion desconocida. No quieras meter la pata");
			break;
		}
	}
	*/
	
	return EXIT_SUCCESS;
}

void iterator(char* value) {
	log_info(logger_kernel,"%s", value);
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

void finalizar_programa_kernel()
{
    log_info(logger_kernel, "Fin de KERNEL.");
    log_destroy(logger_kernel);
    config_destroy(config_kernel);
}

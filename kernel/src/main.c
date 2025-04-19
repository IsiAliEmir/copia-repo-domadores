#include <utils/cliente.h>
#include <utils/servidor.h>
#include "kernel_config.h"

/* Variables globales */
kernel_config_t* kernel_config  = NULL;

int main(){
	logger = log_create("kernel.log", "KERNEL", 1, LOG_LEVEL_DEBUG);
	cargar_configuracion_kernel("../kernel.config");
	
	int conexion_memoria = crear_conexion(kernel_config->ip_memoria, kernel_config->puerto_memoria, logger);
	if(conexion_memoria != -1){
		log_info(logger, "SOY KERNEL, EL CLIENTE");
        enviar_mensaje("HOLA MEMORIA, SOY KERNEL", conexion_memoria);
        close(conexion_memoria);
    }

	/* Socket Escucha para Dispositivos IO

	int server_fd = iniciar_servidor(kernel_config->puerto_escucha_io);
	log_info(logger, "Servidor (Kernel) listo para recibir al cliente\n");
	int cliente_fd = esperar_cliente(server_fd);
	*/
	
	/* Socket Escucha para CPU */
	
	int server_fd = iniciar_servidor(kernel_config->puerto_escucha_dispatch);
	log_info(logger, "Servidor (Kernel) listo para recibir al cliente\n");
	int cliente_fd = esperar_cliente(server_fd);
	
	//Si se desea mantener ambos sockets a la vez, cambiar nombre de la variable cliente_fd

	t_list* lista;
	while (1) {
		int cod_op = recibir_operacion(cliente_fd);
		switch (cod_op) {
		case MENSAJE:
			printf("Entre por aca: Caso de envio de mensaje ");
			recibir_mensaje(cliente_fd);
			break;
		//case PAQUETE:
		//	printf("Entre por aca: Caso de envio de paquete");
		//	lista = recibir_paquete(cliente_fd);
		//	log_info(logger, "Me llegaron los siguientes valores:\n");
		//	list_iterate(lista, (void*) iterator);
		//	break;
		case -1:
			printf("Entre por aca: Caso de error en el receive. valor -1 ");
			log_error(logger, "el cliente se desconecto. Terminando servidor");
			return EXIT_FAILURE;
		default:
			printf("Entre por aca: Caso borde, operacion desconocida");
			log_warning(logger,"Operacion desconocida. No quieras meter la pata");
			break;
		}
	}
	
	return EXIT_SUCCESS;
}

void iterator(char* value) {
	log_info(logger,"%s", value);
}

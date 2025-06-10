#include "comunicacion_con_io.h"
#include "utils_kernel.h"

t_list* dispositivos_io = NULL;
pthread_t manejador_solicitudes_io = -1;

void* atender_solicitudes_io(void* arg)
{
	log_trace(logger_kernel, "Inicio de comunicacion con IO.");
	int fd_escucha_io = iniciar_servidor(puerto_escucha_io, logger_kernel); // hace socket(), bind() y listen().
	if(fd_escucha_io == -1)
		return NULL;

	while(true) // loop de escucha para solicitudes de conexion de dispositivos IO.
	{
		log_info(logger_kernel, "Esperando solicitudes de conexion...");
		int fd_conexion_io = esperar_cliente(fd_escucha_io, logger_kernel); // se queda en accept().
		if(fd_conexion_io == -1)
			break;
		esperar_saludo(fd_conexion_io, logger_kernel);
		esperar_identificacion(fd_conexion_io);

		int* fd_conexion_io_ptr = malloc(sizeof(int)); // se necesita para, y se libera dentro de, escuchar_mensajes_io().
		*fd_conexion_io_ptr = fd_conexion_io;

		pthread_t receptor_mensajes_io;
		int res_create = pthread_create(&receptor_mensajes_io, NULL, escuchar_mensajes_io, (void*)fd_conexion_io_ptr);
		if(res_create != 0)
		{
			log_error(logger_kernel, "Error. No se pudo crear el hilo receptor de mensajes del dispositivo de IO (%s).", strerror(res_create));
			pthread_exit(NULL);
		}
		int res_join = pthread_detach(receptor_mensajes_io);
		if(res_join != 0)
		{
			log_error(logger_kernel, "Error. No se pudo detachear el hilo receptor de mensajes del dispositivo de IO (%s).", strerror(res_join));
			pthread_exit(NULL);
		}
		/*
		pthread_t receptor_mensajes_planificador;
		int res_create = pthread_create(&receptor_mensajes_planificador, NULL, escuchar_mensajes_planificador, (void*)fd_conexion_io_ptr); // SOCKET??
		if(res_create != 0)
		{
			log_error(logger_kernel, "Error. No se pudo crear el hilo receptor de mensajes del planificador (%s).", strerror(res_create));
			pthread_exit(NULL);
		}
		int res_join = pthread_detach(receptor_mensajes_planificador);
		if(res_join != 0)
		{
			log_error(logger_kernel, "Error. No se pudo detachear el hilo receptor de mensajes del planificador (%s).", strerror(res_join));
			pthread_exit(NULL);
		}
		*/

	}
	cerrar_socket(fd_escucha_io);
	return NULL;
}

void* escuchar_mensajes_io (void* arg)
{
	int fd_conexion_io = *(int*)arg;
	free(arg);

	while(true) // loop de escucha para mensajes del dispositivo de IO correspondiente.
	{
		/*
		t_mensaje* mensaje = recibir_mensaje(fd_conexion_io);
		switch(mensaje->opcode)
		{
			case FIN_DE_IO:
				enviar_aviso_fin_de_io() // debe indicarle el nombre del dispositivo al menos.
				break;
			case DESCONEXION:
				enviar_aviso_desconexion() // idem antes.
				break;
			default:
				break;
		}
		*/
		// ESTO VUELA O VA PARA EL OTRO HILO (receptor_mensajes_planificador):
		// esperar_solicitud_io() // debe recibir una solicitud de IO (DEL PLANIFICADOR) con PID y tiempo de uso.
		// log_warning(logger_kernel, "Enviando peticion de uso a un dispositivo de IO.");
		// enviar_peticion_io(fd_conexion_io); // debe poder enviar la peticion como parametro (un struct).
		// esperar_aviso_fin_de_io(fd_conexion_io);
	}
	cerrar_socket(fd_conexion_io);
	return NULL;
}

void esperar_identificacion(int fd_conexion_io)
{
	char buffer[MAX_BUFFER_SIZE];
	log_info(logger_kernel, "Esperando ID del dispositivo de IO...");
	int bytes_recibidos = recv(fd_conexion_io, buffer, MAX_BUFFER_SIZE - 1, 0);
	if (bytes_recibidos == -1)
	{
		log_error(logger_kernel, "Error. No se pudo recibir el ID del dispositivo de IO (%s).", strerror(errno));
		return;
	}
	if(bytes_recibidos == 0) 
    {
        log_error(logger_kernel, "Error. El remitente cerro la conexion.");
        return;
    }
	log_debug(logger_kernel, "Se recibieron %d bytes.", bytes_recibidos);
	char* ID_dispositivo = strdup(buffer); // hace malloc() y strcpy().
	if(ID_dispositivo == 0)
	{
		log_error(logger_kernel, "Error. No se pudo copiar el ID del dispositivo de IO.");
		return;
	}
	log_info(logger_kernel, "Se registro el dispositivo '%s'.", ID_dispositivo);
	list_add(dispositivos_io, crear_dispositivo(ID_dispositivo));
	//enviar_aviso_nueva_conexion(ID_dispositivo); // le avisa al plani para que reubique procesos encolados para una instancia anterior de este mismo disp.
} 
// Nota: al hacer return, la referencia 'char* dispositivo' desaparece pero la memoria sigue reservada en el heap. Liberar al eliminar la lista!

t_dispositivo_io* crear_dispositivo(char* ID_disp)
{
	t_dispositivo_io* dispositivo = malloc(sizeof(t_dispositivo_io));
    dispositivo->ID = strdup(ID_disp);
	dispositivo->fd_socket = -1;
	dispositivo->estado = LIBRE;
	dispositivo->proceso_ejecutando = NULL;
	dispositivo->procesos_esperando = NULL;
    return dispositivo;
}

void enviar_peticion_io(int fd_conexion_io)
{
	int pid = 5; // esto deberia llegar por parametro.
	int tiempo = 10000000; // esto deberia llegar por parametro.

	int bytes_enviados = -1;

	bytes_enviados = send(fd_conexion_io, &pid, sizeof(int), 0);
	if(bytes_enviados == -1)
	{
		log_error(logger_kernel, "Error. No se pudo enviar el PID (%s).", strerror(errno));
        return;
	}
	log_debug(logger_kernel, "Se enviaron %d bytes.", bytes_enviados);

	bytes_enviados = send(fd_conexion_io, &tiempo, sizeof(int), 0);
	if(bytes_enviados == -1)
	{
		log_error(logger_kernel, "Error. No se pudo enviar el tiempo de IO (%s).", strerror(errno));
        return;
	}
	log_debug(logger_kernel, "Se enviaron %d bytes.", bytes_enviados);
}

void esperar_aviso_fin_de_io(int fd_conexion_io)
{
	int bytes_recibidos = -1;
	int buffer_fin_de_io = -1;

	log_info(logger_kernel, "Esperando aviso de fin de IO...");
	bytes_recibidos = recv(fd_conexion_io, &buffer_fin_de_io, sizeof(int), 0);
	if(bytes_recibidos == -1) 
    {
        log_error(logger_kernel, "Error. No se pudo recibir el aviso de fin de IO (%s).", strerror(errno));
        return;
    }
	if(bytes_recibidos == 0) 
    {
        log_error(logger_kernel, "Error. El remitente cerro la conexion.");
        return;
    }
	log_debug(logger_kernel, "Se recibieron %d bytes.", bytes_recibidos);
	if(buffer_fin_de_io == 1)
	{
		log_info(logger_kernel, "Fin de IO (success).");
		return;
	}
	else if(buffer_fin_de_io == 0)
	{
		log_info(logger_kernel, "Fin de IO (desconexion).");
		return;
	}
}

void imprimir_dispositivo(void* disp_ptr)
{
	t_dispositivo_io* dispositivo = (t_dispositivo_io*) disp_ptr;
	log_info(logger_kernel, "- ID: %s", dispositivo->ID);
	log_info(logger_kernel, "- estado: %d", dispositivo->estado);
	log_info(logger_kernel, "- fd socket: %d", dispositivo->fd_socket);
}

void eliminar_dispositivo(void* dispositivo)
{
    free(dispositivo);
}

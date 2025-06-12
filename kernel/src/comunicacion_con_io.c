#include "comunicacion_con_io.h"
#include "utils_kernel.h"

// Semaforos para envio de señales de IO (entre planificador e hilo manejador de IO).
sem_t hay_peticion_IO;
sem_t hubo_fin_de_IO;
sem_t hubo_desconexion_IO;
sem_t hay_nueva_conexion_IO;

// Array global de semaforos para facilitar su inicializacion y destruccion al finalizar.
sem_t* semaforos_IO[CANT_SEMAFOROS] = {&hay_peticion_IO, &hubo_fin_de_IO, &hubo_desconexion_IO, &hay_nueva_conexion_IO};

// Hilo principal, manejador de solicitudes de conexion de dispositivos de IO (lanza subhilos).
pthread_t manejador_solicitudes_IO;

// Lista global de dispositivos de IO conectados, con su estado actual, proceso en ejecucion y procesos en espera.
t_list* dispositivos_IO = NULL;
pthread_mutex_t mutex_dispositivos_IO;

// Lista global de peticiones de IO, con ID del dispositivo solicitado y tiempo de uso.
t_list* peticiones_IO = NULL;
pthread_mutex_t mutex_peticiones_IO;


int iniciar_comunicacion_IO()
{
	dispositivos_IO = list_create();
	peticiones_IO = list_create();

	for (int i=0; i<CANT_SEMAFOROS; i++)
		if(sem_init(semaforos_IO[i], 0, 0) != 0)
		{
			log_error(logger_kernel, "Error. No se pudieron inicializar los semaforos (%s).", strerror(errno));
        	return -1; // manejar el error desde main().
		}
	int fd_escucha = iniciar_servidor(puerto_escucha_io, logger_kernel); // hace socket(), bind() y listen().
	if(fd_escucha == -1)
	{
		log_error(logger_kernel, "Error. No se pudo iniciar el servidor.");
		return -1; // manejar el error desde main().
	}
	if(lanzar_manejador_solicitudes_IO(fd_escucha) == -1)
	{
		log_error(logger_kernel, "Error. No se pudo lanzar el hilo manejador de solicitudes.");
		return -1; // manejar el error desde main().
	}
	return 0;
}

int lanzar_manejador_solicitudes_IO(int fd_escucha)
{
	int* fd_escucha_ptr = malloc(sizeof(int)); // se necesita para, y se libera dentro de, atender_solicitudes_IO().
	if (fd_escucha_ptr == NULL)
	{
		log_error(logger_kernel, "Error. No se pudo reservar memoria con malloc().");
		return -1;
	}
	*fd_escucha_ptr = fd_escucha;
	
	int res_pthread_create = pthread_create(&manejador_solicitudes_IO, NULL, atender_solicitudes_IO, (void*)fd_escucha_ptr);
	if(res_pthread_create != 0)
	{
		log_error(logger_kernel, "Error. No se pudo crear el hilo con pthread_create() (%s).", strerror(res_pthread_create));
		return -1;
	}
	return 0;
}

void* atender_solicitudes_IO(void* arg)
{
	int fd_escucha = *(int*)arg;
	free(arg);
	while(true) // loop de escucha para solicitudes de conexion de dispositivos de IO entrantes.
	{
		log_info(logger_kernel, "Esperando solicitudes de conexion...");
		int fd_conexion = esperar_cliente(fd_escucha, logger_kernel); // se queda en accept().
		if(fd_conexion == -1)
			continue; // si falla un intento de conexion vuelvo a intentar, pero no tiro el servidor.
		esperar_saludo(fd_conexion, logger_kernel);
		esperar_ID_y_registrar_dispositivo(fd_conexion);
		lanzar_receptor_mensajes_IO(fd_conexion);
	}
	cerrar_socket(fd_escucha); // en principio no hay condicion de corte, asi que nunca llega aca...
	return NULL;
}

void esperar_ID_y_registrar_dispositivo(int fd_conexion)
{
	char buffer[MAX_BUFFER_SIZE];
	log_info(logger_kernel, "Esperando ID del dispositivo de IO...");
	int bytes_recibidos = recv(fd_conexion, buffer, MAX_BUFFER_SIZE - 1, 0);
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
	pthread_mutex_lock(&mutex_dispositivos_IO);
	list_add(dispositivos_IO, crear_dispositivo(ID_dispositivo));
	pthread_mutex_unlock(&mutex_dispositivos_IO);

	log_info(logger_kernel, "Se registro el dispositivo '%s'.", ID_dispositivo);
	sem_post(&hay_nueva_conexion_IO);
	log_info(logger_kernel, "Se envio una señal de nueva conexion.");
	free(ID_dispositivo);
}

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

void imprimir_dispositivo(void* disp_ptr)
{
	t_dispositivo_io* dispositivo = (t_dispositivo_io*) disp_ptr;
	printf("\n- ID: %s", dispositivo->ID);
	printf("\n- estado: %d", dispositivo->estado);
	printf("\n- fd socket: %d\n", dispositivo->fd_socket);
}

void lanzar_receptor_mensajes_IO(int fd_socket)
{
	int* fd_conexion_IO_ptr = malloc(sizeof(int)); // se necesita para, y se libera dentro de, escuchar_mensajes_IO().
	*fd_conexion_IO_ptr = fd_socket;

	pthread_t receptor_mensajes_IO;
	int res_create = pthread_create(&receptor_mensajes_IO, NULL, escuchar_mensajes_io, (void*)fd_conexion_IO_ptr);
	if(res_create != 0)
	{
		log_error(logger_kernel, "Error. No se pudo crear el hilo receptor de mensajes para el dispositivo de IO (%s).", strerror(res_create));
		pthread_exit(NULL);
	}
	int res_join = pthread_detach(receptor_mensajes_IO);
	if(res_join != 0)
	{
		log_error(logger_kernel, "Error. No se pudo detachear el hilo receptor de mensajes para el dispositivo de IO (%s).", strerror(res_join));
		pthread_exit(NULL);
	}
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

void finalizar_comunicacion_IO()
{
	int res_join_io = pthread_join(manejador_solicitudes_IO, NULL);
	if(res_join_io != 0)
    {
        log_error(logger_kernel, "Error. No se pudo joinear el hilo (%s).", strerror(res_join_io));
        exit(EXIT_FAILURE);
    }
	for (int i=0; i<CANT_SEMAFOROS; i++)
		if(sem_destroy(semaforos_IO[i]) != 0)
			log_error(logger_kernel, "Error. No se pudieron destruir los semaforos (%s).", strerror(errno));

	list_destroy_and_destroy_elements(dispositivos_IO, free);
	list_destroy_and_destroy_elements(peticiones_IO, free);

	pthread_mutex_destroy(&mutex_dispositivos_IO);
	pthread_mutex_destroy(&mutex_peticiones_IO);
}
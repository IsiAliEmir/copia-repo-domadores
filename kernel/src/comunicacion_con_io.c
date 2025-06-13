#include "comunicacion_con_io.h"
#include "utils_kernel.h"

// Listas globales para comunicacion con dispositivos de IO.
t_list* dispositivos_IO = NULL;
t_list* peticiones_IO = NULL;
t_list** listas_IO[CANT_LISTAS_IO] = {&dispositivos_IO, &peticiones_IO};

// Mutexes para proteger listas globales.
pthread_mutex_t mutex_dispositivos_IO;
pthread_mutex_t mutex_peticiones_IO;
pthread_mutex_t* mutexes_IO[CANT_MUTEXES_IO] = {&mutex_dispositivos_IO, &mutex_peticiones_IO};

// Semaforos para envio de señales de IO (entre planificador e hilo manejador de IO).
sem_t hay_peticion_IO;
sem_t hubo_fin_de_IO;
sem_t hubo_desconexion_IO;
sem_t hay_nueva_conexion_IO;
sem_t* semaforos_IO[CANT_SEMAFOROS_IO] = {&hay_peticion_IO, &hubo_fin_de_IO, &hubo_desconexion_IO, &hay_nueva_conexion_IO};

// Socket de escucha global (es uno solo para todo el programa).
int fd_escucha_IO = -1;

// Hilo principal, manejador de solicitudes de conexion de dispositivos de IO (va lanzando subhilos).
pthread_t manejador_solicitudes_IO;


int iniciar_comunicacion_IO()
{
	if((inicializar_listas(listas_IO, CANT_LISTAS_IO, logger_kernel)) == -1)
		return 1;
	if((inicializar_mutexes(mutexes_IO, CANT_MUTEXES_IO, logger_kernel)) == -1)
		return 2;
	if((inicializar_semaforos(semaforos_IO, CANT_SEMAFOROS_IO, logger_kernel)) == -1)
		return 3;
	if((fd_escucha_IO = iniciar_servidor(puerto_escucha_io, logger_kernel)) == -1)
		return 4;
	if((inicializar_manejador_solicitudes_IO()) == -1)
		return 5;
	return 0;
}

int inicializar_manejador_solicitudes_IO()
{
	int res_pthread_create = pthread_create(&manejador_solicitudes_IO, NULL, atender_solicitudes_IO, NULL);
	if(res_pthread_create != 0)
	{
		log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_pthread_create));
		return -1;
	}
	return 0;
}

void* atender_solicitudes_IO(void* arg)
{
	while(true) // loop de escucha para solicitudes de conexion de dispositivos de IO entrantes.
	{
		log_info(logger_kernel, "Esperando solicitudes de conexion...");
		int fd_conexion = esperar_cliente(fd_escucha_IO, logger_kernel); // bloqueante.
		if(fd_conexion == -1)
			continue;
		if((esperar_saludo(fd_conexion, logger_kernel)) == -1) // bloqueante.
			continue;
		char* ID_dispositivo = esperar_ID(fd_conexion); // bloqueante.
		if(ID_dispositivo == NULL)
			continue;
		registrar_dispositivo(ID_dispositivo, fd_conexion);

		// tiene sentido esperar a que ocurra todo lo anterior antes de lanzar el receiver.
		if((lanzar_receptor_mensajes_IO(fd_conexion)) == -1) 
			log_error(logger_kernel, "No se pudo lanzar el hilo receptor de mensajes de IO.");
	}
	return NULL;
}
// Nota: si falla algo dentro del while, vuelvo a escuchar conexiones, pero no tiro el servidor. Por eso uso continue en vez de break.

char* esperar_ID(int fd_conexion)
{
	char buffer[MAX_BUFFER_SIZE];
	log_info(logger_kernel, "Esperando ID del dispositivo de IO...");

	int bytes_recibidos = recv(fd_conexion, buffer, MAX_BUFFER_SIZE - 1, 0);
	if (bytes_recibidos == -1)
	{
		log_error(logger_kernel, "Error de recv() (%s).", strerror(errno));
		return NULL;
	}
	if(bytes_recibidos == 0) 
    {
        log_error(logger_kernel, "Error de recv() (El remitente cerro la conexion).");
        return NULL;
    }
	log_debug(logger_kernel, "Se recibieron %d bytes.", bytes_recibidos);

	char* ID_dispositivo = strdup(buffer); // hace malloc() y strcpy().
	if(ID_dispositivo == NULL)
	{
		log_error(logger_kernel, "Error al copiar el ID del dispositivo.");
        return NULL;
	}
	return ID_dispositivo; // liberarlo por fuera!
}

void registrar_dispositivo(char* ID_dispositivo, int fd_conexion)
{
	pthread_mutex_lock(&mutex_dispositivos_IO);
	list_add(dispositivos_IO, crear_dispositivo(ID_dispositivo, fd_conexion));
	pthread_mutex_unlock(&mutex_dispositivos_IO);

	log_info(logger_kernel, "Se registro el dispositivo '%s'.", ID_dispositivo);
	sem_post(&hay_nueva_conexion_IO);
	log_info(logger_kernel, "Se envio una señal de nueva conexion.");

	free(ID_dispositivo); // liberamos el espacio de memoria alocado en esperar_ID().
}

t_dispositivo_IO* crear_dispositivo(char* ID_disp, int fd_conexion)
{
	t_dispositivo_IO* dispositivo = malloc(sizeof(t_dispositivo_IO)); // liberar por fuera al eliminar la lista de dispositivos.
    dispositivo->ID = strdup(ID_disp);
	dispositivo->fd_socket = fd_conexion;
	dispositivo->estado = LIBRE;
	dispositivo->proceso_ejecutando = NULL;
	dispositivo->procesos_esperando = list_create();
    return dispositivo;
}

void imprimir_dispositivo(void* disp_ptr) // funcion auxiliar para debuggear la lista de dispositivos conectados.
{
	t_dispositivo_IO* dispositivo = (t_dispositivo_IO*) disp_ptr;
	printf("\n- ID: %s", dispositivo->ID);
	printf("\n- estado: %d", dispositivo->estado);
	printf("\n- fd socket: %d\n", dispositivo->fd_socket);
}

int lanzar_receptor_mensajes_IO(int fd_conexion)
{
	int* fd_conexion_ptr = malloc(sizeof(int)); // se necesita para (y se libera dentro de) escuchar_mensajes_IO().
	*fd_conexion_ptr = fd_conexion;

	pthread_t receptor_mensajes_IO;
	int res_create = pthread_create(&receptor_mensajes_IO, NULL, escuchar_mensajes_IO, (void*)fd_conexion_ptr);
	if(res_create != 0)
	{
		log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_create));
		free(fd_conexion_ptr);
		return -1;
	}
	int res_detach = pthread_detach(receptor_mensajes_IO);
	if(res_detach != 0)
	{
		log_error(logger_kernel, "Error de pthread_detach() (%s).", strerror(res_detach));
		free(fd_conexion_ptr);
		return -1;
	}
	return 0;
}
/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void* escuchar_mensajes_IO (void* arg)
{
	int fd_conexion = *(int*)arg;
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
	cerrar_socket(fd_conexion);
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
        log_error(logger_kernel, "No se pudo recibir el aviso de fin de IO (%s).", strerror(errno));
        return;
    }
	if(bytes_recibidos == 0) 
    {
        log_error(logger_kernel, "El remitente cerro la conexion.");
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
/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int finalizar_comunicacion_IO()
{
	int res_join_io = pthread_join(manejador_solicitudes_IO, NULL);
	if(res_join_io != 0)
    {
        log_error(logger_kernel, "Error de pthread_join() (%s).", strerror(res_join_io));
        return 1;
    }
	cerrar_socket(fd_escucha_IO);

	if((destruir_semaforos(semaforos_IO, CANT_SEMAFOROS_IO, logger_kernel)) != 0)
		return 2;

	if((destruir_mutexes(mutexes_IO, CANT_MUTEXES_IO, logger_kernel)) != 0)
		return 3;

	destruir_listas(listas_IO, CANT_LISTAS_IO, logger_kernel);
	return 0;
}


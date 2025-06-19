#include "comunicacion_con_io.h"
#include "utils_kernel.h"

// Listas globales para comunicacion con dispositivos de IO.
t_list* dispositivos_IO = NULL;
t_list* peticiones_IO = NULL;
t_list* mensajes_IO = NULL;
t_list** listas_IO[CANT_LISTAS_IO] = {&dispositivos_IO, &peticiones_IO, &mensajes_IO};

// Mutexes para proteger listas globales.
pthread_mutex_t mutex_dispositivos_IO;
pthread_mutex_t mutex_peticiones_IO;
pthread_mutex_t mutex_mensajes_IO;
pthread_mutex_t* mutexes_IO[CANT_MUTEXES_IO] = {&mutex_dispositivos_IO, &mutex_peticiones_IO, &mutex_mensajes_IO};

// Semaforos para envio de señales entre los manejadores y el planificador.
sem_t hay_mensaje_IO;
sem_t hay_peticion_IO;
sem_t* semaforos_IO[CANT_SEMAFOROS_IO] = {&hay_mensaje_IO, &hay_peticion_IO};

// Socket de escucha global (es uno solo para todo el programa).
int fd_escucha_IO = -1;

// Hilo manejador de solicitudes de IO (acepta conexiones y lanza un hilo receptor por cada dispositivo conectado).
pthread_t manejador_solicitudes_IO;
pthread_t manejador_peticiones_IO;
pthread_t* manejadores_IO[CANT_MANEJADORES] = {&manejador_solicitudes_IO, &manejador_peticiones_IO};

// -------------------------------------------------------------------------------------------------------------------------------------
// ---------------------------------------- Inicio y fin de comunicacion con dispositivos de IO ----------------------------------------
// -------------------------------------------------------------------------------------------------------------------------------------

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
	if((inicializar_manejador_peticiones_IO()) == -1)
		return 6;
	return 0;
}

int finalizar_comunicacion_IO()
{
	if((joinear_hilos(manejadores_IO, CANT_MANEJADORES, logger_kernel)) != 0)
		return 1;
	cerrar_socket(fd_escucha_IO, logger_kernel);
	if((destruir_semaforos(semaforos_IO, CANT_SEMAFOROS_IO, logger_kernel)) != 0)
		return 2;
	if((destruir_mutexes(mutexes_IO, CANT_MUTEXES_IO, logger_kernel)) != 0)
		return 3;
	list_destroy_and_destroy_elements(dispositivos_IO, destruir_dispositivo);
	list_destroy_and_destroy_elements(peticiones_IO, destruir_peticion_IO);
	list_destroy_and_destroy_elements(mensajes_IO, destruir_mensaje_IO);
	return 0;
}

// -------------------------------------------------------------------------------------------------------------------------------------
// ------------------------------------ Recepcion de solicitudes de CONEXION de dispositivos de IO ------------------------------------- 
// -------------------------------------------------------------------------------------------------------------------------------------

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
	while(true)
	{
		log_info(logger_kernel, "Esperando nuevas solicitudes de conexion de dispositivos de IO...");
		int fd_conexion = esperar_cliente(fd_escucha_IO, logger_kernel); // bloqueante.
		if(fd_conexion == -1)
			continue;
		if((esperar_saludo(fd_conexion, logger_kernel)) == -1) // bloqueante.
		{
			cerrar_socket(fd_conexion, logger_kernel);
			continue;
		}
		char* ID_dispositivo = esperar_ID(fd_conexion); // bloqueante.
		if(ID_dispositivo == NULL)
		{
			cerrar_socket(fd_conexion, logger_kernel);
			continue;
		}
		t_dispositivo_IO* disp = crear_dispositivo(ID_dispositivo, fd_conexion);
		free(ID_dispositivo); // libero el espacio alocado por esperar_ID().
		registrar_dispositivo(disp);

		// lanzo un receptor de mensajes para ese disp solo cuando ya esta conectado y registrado.
		if((lanzar_receptor_mensajes_IO(disp)) == -1) 
			log_error(logger_kernel, "No se pudo lanzar el hilo receptor de mensajes de IO.");
	}
	return NULL;
}
// Nota: si falla algo dentro del while, vuelvo a escuchar conexiones, pero no tiro el servidor. Por eso uso continue en vez de break.

char* esperar_ID(int fd_conexion)
{
	char buffer_ID[TAM_MAX_ID];
	log_info(logger_kernel, "Esperando ID del dispositivo de IO...");

	int bytes_recibidos = recv(fd_conexion, buffer_ID, TAM_MAX_ID - 1, 0);
	if(bytes_recibidos == -1)
	{
		log_error(logger_kernel, "Error de recv() (%s).", strerror(errno));
		return NULL;
	}
	if(bytes_recibidos == 0) 
    {
        log_error(logger_kernel, "Error de recv() (El remitente cerro la conexion).");
        return NULL;
    }
	// log_debug(logger_kernel, "Se recibieron %d bytes.", bytes_recibidos);

	char* ID_dispositivo = strdup(buffer_ID); // se libera luego de haber registrado el dispositivo.
	if(ID_dispositivo == NULL)
	{
		log_error(logger_kernel, "Error al copiar el ID del dispositivo.");
        return NULL;
	}
	return ID_dispositivo;
}

void registrar_dispositivo(t_dispositivo_IO* disp)
{
	pthread_mutex_lock(&mutex_dispositivos_IO);
	list_add(dispositivos_IO, disp);
	pthread_mutex_unlock(&mutex_dispositivos_IO);

	pthread_mutex_lock(&mutex_mensajes_IO);
	list_add(mensajes_IO, crear_mensaje_IO(disp, NUEVA_CONEXION));
	pthread_mutex_unlock(&mutex_mensajes_IO);

	sem_post(&hay_mensaje_IO);
	log_warning(logger_kernel, "Se registro una NUEVA CONEXION de dispositivo de IO (%s).", disp->ID);
}
// Postcondicion: el disp actual queda agregado al final de la lista de dispositivos, y el planificador recibe una señal de NUEVA CONEXION.

// -------------------------------------------------------------------------------------------------------------------------------------
// ------------------ Recepcion y envio de mensajes de FIN DE IO y DESCONEXION de dispositivos de IO al planificador -------------------
// -------------------------------------------------------------------------------------------------------------------------------------

int lanzar_receptor_mensajes_IO(t_dispositivo_IO* dispositivo)
{
	pthread_t receptor_mensajes_IO;
	int res_create = pthread_create(&receptor_mensajes_IO, NULL, escuchar_mensajes_IO, (void*)dispositivo);
	if(res_create != 0)
	{
		log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_create));
		return -1;
	}
	int res_detach = pthread_detach(receptor_mensajes_IO);
	if(res_detach != 0)
	{
		log_error(logger_kernel, "Error de pthread_detach() (%s).", strerror(res_detach));
		return -1;
	}
	return 0;
}

void* escuchar_mensajes_IO (void* arg)
{
	t_dispositivo_IO* disp = (t_dispositivo_IO*)arg;
	log_info(logger_kernel, "Escuchando mensajes del dispositivo '%s'.", disp->ID);

	while(true)
	{
		t_codigo_mensaje_IO cod = esperar_codigo_mensaje_IO(disp->fd_conexion);
		switch(cod)
		{
			case FIN_DE_IO:
				log_warning(logger_kernel, "Se recibio un aviso de FIN DE IO del dispositivo '%s'.", disp->ID);

				pthread_mutex_lock(&mutex_mensajes_IO);
				list_add(mensajes_IO, crear_mensaje_IO(disp, cod));
				pthread_mutex_unlock(&mutex_mensajes_IO);

				sem_post(&hay_mensaje_IO);
				break; // sigo escuchando mensajes del dispositivo en cuestion.

		    case DESCONEXION:
			/* NOTA: cuando hagamos manejo de señales para finalizacion controlada, habilitar este caso separándolo del default.
				log_warning(logger_kernel, "Se recibio un aviso de DESCONEXION del dispositivo '%s'.", disp->ID);
				
				pthread_mutex_lock(&mutex_mensajes_IO);
				list_add(mensajes_IO, crear_mensaje_IO(disp, cod));
				pthread_mutex_unlock(&mutex_mensajes_IO);

				sem_post(&hay_mensaje_IO);
				return NULL; // dejo de escuchar mensajes (cierro el hilo), pero no destruyo el dispositivo.

			default:
				log_error(logger_kernel, "Se recibio un mensaje de codigo desconocido del dispositivo '%s'.", disp->ID);
				return NULL; // dejo de escuchar mensajes (cierro el hilo), pero no destruyo el dispositivo.
			*/
			default:
				log_warning(logger_kernel, "Se recibio un aviso de DESCONEXION del dispositivo '%s'.", disp->ID);

				pthread_mutex_lock(&mutex_mensajes_IO);
				list_add(mensajes_IO, crear_mensaje_IO(disp, DESCONEXION));
				pthread_mutex_unlock(&mutex_mensajes_IO);

				sem_post(&hay_mensaje_IO);
				return NULL; // dejo de escuchar mensajes (cierro el hilo), pero no destruyo el dispositivo.
		}
	}
	return NULL;
}

t_codigo_mensaje_IO esperar_codigo_mensaje_IO(int fd_conexion)
{
	int buffer = -1;
	int bytes_recibidos = recv(fd_conexion, &buffer, sizeof(int), 0);
	if(bytes_recibidos == -1)
	{
		log_error(logger_kernel, "Error de recv() (%s).", strerror(errno));
		return -1;
	}
	if(bytes_recibidos == 0) 
    {
        log_error(logger_kernel, "Error de recv() (El remitente cerro la conexion.");
        return -1;
    }
	// log_debug(logger_kernel, "Se recibieron %d bytes.", bytes_recibidos);
	return buffer;
}
// -------------------------------------------------------------------------------------------------------------------------------------
// --------------------------- Recepcion y envio de PETICIONES DE IO del planificador a dispositivos de IO ----------------------------
// -------------------------------------------------------------------------------------------------------------------------------------

int inicializar_manejador_peticiones_IO()
{
	int res_pthread_create = pthread_create(&manejador_peticiones_IO, NULL, atender_peticiones_IO, NULL);
	if(res_pthread_create != 0)
	{
		log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_pthread_create));
		return -1;
	}
	log_debug(logger_kernel, "SE INICIALIZO EL MANEJADOR DE PETICIONES DE IO.");
	return 0;
}

void* atender_peticiones_IO (void* arg)
{
	while(true) // verificador de señales de HAY_PETICION_IO.
	{
		sem_wait(&hay_peticion_IO);

		pthread_mutex_lock(&mutex_peticiones_IO);
		t_peticion_IO* peticion = list_remove(peticiones_IO, list_size(peticiones_IO)-1); // guardo una copia local de la ultima peticion, y la quito de la lista.
		pthread_mutex_unlock(&mutex_peticiones_IO);

		t_dispositivo_IO* disp = buscar_dispositivo_por_ID(peticion->ID_dispositivo); // creo una copia local del dispositivo asociado a dicha peticion.
		if((enviar_peticion_IO(peticion, disp->fd_conexion)) == -1)
			log_error(logger_kernel, "No se pudo enviar la peticion de IO a '%s'.", peticion->ID_dispositivo);

		free(peticion); // libero la peticion pero no sus campos (perderia el proceso e ID del dispositivo asociados).
	}
	return NULL;
}

// Precondicion: el dispositivo solicitado existe (está conectado y registrado) y está LIBRE (puede atender peticiones).
int enviar_peticion_IO(t_peticion_IO* peticion, int fd_conexion)
{
	int bytes_enviados = -1;
    
	int PID = peticion->proceso_solicitante->pid;
    bytes_enviados = send(fd_conexion, &PID, sizeof(int), 0);
    if(bytes_enviados == -1)
    {
        log_error(logger_kernel, "Error de send() (%s).", strerror(errno));
        return -1;
    }
	int tiempo = peticion->tiempo_de_uso;
	bytes_enviados = send(fd_conexion, &tiempo, sizeof(int), 0);
    if(bytes_enviados == -1)
    {
        log_error(logger_kernel, "Error de send() (%s).", strerror(errno));
        return -1;
    }
	log_debug(logger_kernel, "Se envio una peticion de IO (PID: %d, ID disp: '%s').", peticion->proceso_solicitante->pid, peticion->ID_dispositivo);
	return 0;
}

// -------------------------------------------------------------------------------------------------------------------------------------
// ------------------------------------- Funciones auxiliares para el manejo de dispositivos de IO -------------------------------------
// -------------------------------------------------------------------------------------------------------------------------------------

t_dispositivo_IO* crear_dispositivo(char* ID_disp, int fd_conexion)
{
	if(ID_disp == NULL) 
	{
		log_error(logger_kernel, "No se pudo crear el dispositivo (ID invalido).");
		return NULL;
	}
	t_dispositivo_IO* disp = malloc(sizeof(t_dispositivo_IO)); // se libera al finalizar la comunicacion y eliminar el dispositivo.
    disp->ID = strdup(ID_disp); // se libera al finalizar la comunicacion y eliminar el dispositivo.
	disp->fd_conexion = fd_conexion; // el socket de conexion ahora esta asociado al dispositivo (se libera al destruirlo).
	disp->estado = LIBRE;
	disp->proceso_ejecutando = NULL;
	disp->procesos_esperando = list_create();
    return disp;
}

void destruir_dispositivo(void* ptr)
{
    if(!ptr) return;
	t_dispositivo_IO* disp = (t_dispositivo_IO*)ptr;
    if(disp->ID) free(disp->ID);
    cerrar_socket(disp->fd_conexion, logger_kernel);
	if(disp->proceso_ejecutando) destruir_proceso(disp->proceso_ejecutando);
	list_destroy_and_destroy_elements(disp->procesos_esperando, destruir_proceso);
	free(disp);
}

t_dispositivo_IO* buscar_dispositivo_por_ID(char* id_buscado)
{
    t_dispositivo_IO* dispositivo_buscado = NULL;
    for(int i = 0; i < list_size(dispositivos_IO); i++)
    {
        dispositivo_buscado = (t_dispositivo_IO*)list_get(dispositivos_IO, i);
        if (dispositivo_buscado != NULL && !strcmp(dispositivo_buscado->ID,id_buscado))
            return dispositivo_buscado;
    }
    return NULL;
}

void mostrar_dispositivos()
{
	if(dispositivos_IO == NULL)
	{
		log_warning(logger_kernel, "No hay dispositivos de IO conectados.");
		return;
	}
	log_info(logger_kernel, "Lista de dispositivos de IO conectados al momento:");
	list_iterate(dispositivos_IO, imprimir_dispositivo);
}


void imprimir_dispositivo(void* disp_ptr)
{
	t_dispositivo_IO* dispositivo = (t_dispositivo_IO*)disp_ptr;
	log_info(logger_kernel, "- ID: %s", dispositivo->ID);
	log_info(logger_kernel, "- estado: %d", dispositivo->estado);
	log_info(logger_kernel, "- fd_conexion: %d\n", dispositivo->fd_conexion);
}

// -------------------------------------------------------------------------------------------------------------------------------------
// -------------------------------------- Funciones auxiliares para el manejo de peticiones de IO --------------------------------------
// -------------------------------------------------------------------------------------------------------------------------------------

t_peticion_IO* crear_peticion_IO(char* ID_disp, int tiempo, t_pcb* proceso)
{
	if(ID_disp == NULL || proceso == NULL)
	{
		log_error(logger_kernel, "No se pudo crear la peticion de IO.");
		return NULL;
	}
	t_peticion_IO* peticion = malloc(sizeof(t_peticion_IO)); // se libera al eliminar la peticion.
	peticion->ID_dispositivo = strdup(ID_disp); // se libera al eliminar la peticion (pero el ID sigue existiendo siempre y cuando exista el disp).
	peticion->tiempo_de_uso = tiempo;
	peticion->proceso_solicitante = proceso;
    return peticion;
}

void destruir_peticion_IO(void* ptr)
{
	if(!ptr) return;
	t_peticion_IO* peticion = (t_peticion_IO*)ptr;
	if(peticion->ID_dispositivo) free(peticion->ID_dispositivo);
	if(peticion->proceso_solicitante) destruir_proceso(peticion->proceso_solicitante);
	free(peticion);
}

// -------------------------------------------------------------------------------------------------------------------------------------
// -------------------------------------- Funciones auxiliares para el manejo de mensajes de IO ----------------------------------------
// -------------------------------------------------------------------------------------------------------------------------------------

t_mensaje_IO* crear_mensaje_IO(t_dispositivo_IO* disp, t_codigo_mensaje_IO cod_mensaje)
{
	if(disp == NULL)
	{
		log_error(logger_kernel, "No se pudo crear el mensaje de IO.");
		return NULL;
	}
	t_mensaje_IO* mensaje = malloc(sizeof(t_mensaje_IO)); // se libera al finalizar la comunicacion.
    mensaje->dispositivo = disp;
	mensaje->codigo_mensaje = cod_mensaje;
    return mensaje;
}

void destruir_mensaje_IO(void* ptr)
{
	if(!ptr) return;
	t_mensaje_IO* mensaje = (t_mensaje_IO*)ptr;
	if(mensaje->dispositivo) destruir_dispositivo(mensaje->dispositivo);
	free(mensaje);
}

// esta deberia ir en procesos.c

void destruir_proceso(void* ptr)
{
	if(!ptr) return;
	t_pcb* proceso = (t_pcb*)ptr; // un proceso es un t_pcb.
	if(proceso->archivo) free(proceso->archivo);
	free(proceso);
}
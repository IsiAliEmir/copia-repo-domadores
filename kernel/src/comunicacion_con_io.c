#include "planificador_mediano_plazo.h"
#include "planificador_corto_plazo.h"
#include "comunicacion_con_io.h"
#include "utils_kernel.h"

// Listas
t_list* dispositivos_IO = NULL;
t_list* mensajes_IO = NULL;
t_list* peticiones_IO = NULL;
t_list* peticiones_pendientes = NULL;
t_list** listas_IO[CANT_LISTAS_IO] = {&dispositivos_IO, &mensajes_IO, &peticiones_IO, &peticiones_pendientes};

// Mutexes
pthread_mutex_t mutex_dispositivos_IO;
pthread_mutex_t mutex_mensajes_IO;
pthread_mutex_t mutex_peticiones_IO;
pthread_mutex_t mutex_peticiones_pendientes;
pthread_mutex_t* mutexes_IO[CANT_MUTEXES_IO] = {&mutex_dispositivos_IO, &mutex_mensajes_IO, &mutex_peticiones_IO, &mutex_peticiones_pendientes};

// Semaforos
sem_t hay_mensaje_IO;
sem_t hay_peticion_IO;
sem_t* semaforos_IO[CANT_SEMAFOROS_IO] = {&hay_mensaje_IO, &hay_peticion_IO};

// Socket de escucha global (es uno solo para todo el programa).
int fd_escucha_IO = -1;

/* RESUMEN

1) iniciar_comunicacion_IO()

	1.1) inicializar_listas()

	1.2) inicializar_mutexes()

	1.3) inicializar_semaforos()

	1.4) iniciar_servidor()

	1.5) lanzar_manejador_solicitudes_IO() --> atender_solicitudes_IO() --> esperar_ID()

		1.5.1) lanzar_receptor_mensajes_IO() --> escuchar_mensajes_IO() --> esperar_codigo_mensaje_IO()

	1.6) lanzar_manejador_mensajes_IO() --> atender_mensajes_IO() --> avisar a los planis, finalizar, etc.

	1.7) lanzar_manejador_peticiones_IO() --> atender_peticiones_IO() --> enviar_peticion()

2) finalizar_comunicacion_IO()

	2.1) cerrar_socket()

	2.2) destruir_semaforos()

	2.3) destruir_mutexes()

	2.4) destruir_listas()
*/

// 1)

int iniciar_comunicacion_IO()
{
	if(inicializar_listas(listas_IO, CANT_LISTAS_IO, logger_kernel))
	{
		log_error(logger_kernel, "No se pudieron inicializar las listas para IO.");
		return -1;
	}
	if(inicializar_mutexes(mutexes_IO, CANT_MUTEXES_IO, logger_kernel))
	{
		log_error(logger_kernel, "No se pudieron inicializar los mutexes para IO.");
		return -1;
	}
	if(inicializar_semaforos(semaforos_IO, CANT_SEMAFOROS_IO, logger_kernel))
	{
		log_error(logger_kernel, "No se pudieron inicializar los semaforos para IO.");
		return -1;
	}
	if((fd_escucha_IO = iniciar_servidor(puerto_escucha_io, logger_kernel)) == -1)
	{
		log_error(logger_kernel, "No se pudo iniciar el servidor para dispositivos de IO.");
		return -1;
	}
	if(lanzar_manejador_solicitudes_IO())
	{
		log_error(logger_kernel, "No se pudo lanzar el hilo manejador de solicitudes de IO.");
		return -1;
	}
	if(lanzar_manejador_mensajes_IO())
	{
		log_error(logger_kernel, "No se pudo lanzar el hilo manejador de mensajes de IO.");
		return -1;
	}
	if(lanzar_manejador_peticiones_IO())
	{
		log_error(logger_kernel, "No se pudo lanzar el hilo manejador de peticiones de IO.");
		return -1;
	}
	return 0;
}

// 1.5)

// Hilo manejador de solicitudes de conexion de dispositivos de IO (instancias del modulo IO).
int lanzar_manejador_solicitudes_IO()
{
	pthread_t manejador_solicitudes_IO;
	int res_pthread_create = pthread_create(&manejador_solicitudes_IO, NULL, atender_solicitudes_IO, NULL);
	if(res_pthread_create != 0)
	{
		log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_pthread_create));
		return -1;
	}
	int res_pthread_detach = pthread_detach(manejador_solicitudes_IO);
	if(res_pthread_detach != 0)
	{
		log_error(logger_kernel, "Error de pthread_detach() (%s).", strerror(res_pthread_detach));
		return -1;
	}
	return 0;
}

// Espera conexiones con accept(), las maneja (crea y registra el disp) y hace sem_post() de NUEVA CONEXION.
void* atender_solicitudes_IO(void* arg)
{
	log_debug(logger_kernel, "Escuchando solicitudes de conexion de dispositivos de IO.");
	while(fd_escucha_IO != -1)
	{
		int fd_conexion = esperar_cliente(fd_escucha_IO, logger_kernel); // bloqueante.
		if(fd_conexion == -1)
			continue; // vuelvo a escuchar conexiones.
		if((esperar_saludo(fd_conexion, logger_kernel)) == -1) // bloqueante.
		{
			cerrar_socket(fd_conexion, logger_kernel);
			continue; // vuelvo a escuchar conexiones.
		}
		char* ID_dispositivo = esperar_ID(fd_conexion); // bloqueante.
		if(!ID_dispositivo)
		{
			cerrar_socket(fd_conexion, logger_kernel);
			continue; // vuelvo a escuchar conexiones.
		}
		t_dispositivo_IO* disp = crear_dispositivo(ID_dispositivo, fd_conexion);
		free(ID_dispositivo); // libero el espacio reservado por esperar_ID().
		cargar_dispositivo(disp);
		log_warning(logger_kernel, "Se registro una NUEVA CONEXION de dispositivo de IO: '%s' (socket %d).", disp->ID, disp->fd_conexion);
		cargar_mensaje_IO(crear_mensaje_IO(disp->ID, disp->fd_conexion, NUEVA_CONEXION));
		sem_post(&hay_mensaje_IO);

		// lanzo un receptor de mensajes para ese disp solo cuando ya esta conectado y cargado.
		if((lanzar_receptor_mensajes_IO(disp)) == -1) 
			log_error(logger_kernel, "No se pudo lanzar el hilo receptor de mensajes para %s.", disp->ID);
	}
	return NULL;
}

char* esperar_ID(int fd_conexion)
{
	char buffer_ID[TAM_MAX_ID];
	// log_debug(logger_kernel, "Esperando ID del dispositivo de IO...");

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
	// log_trace(logger_kernel, "Se recibieron %d bytes.", bytes_recibidos);

	char* ID_dispositivo = strdup(buffer_ID); // se libera luego de crear el dispositivo.
	if(!ID_dispositivo)
	{
		log_error(logger_kernel, "Error al copiar el ID del dispositivo.");
        return NULL;
	}
	return ID_dispositivo;
}

// 1.5.1) 

// Hilo receptor de mensajes, particular para cada dispositivo de IO.
// Precondicion: el dispositivo recibido por parametro esta conectado y cargado en el sistema.
int lanzar_receptor_mensajes_IO(t_dispositivo_IO* disp)
{
	pthread_t receptor_mensajes_IO;
	int res_create = pthread_create(&receptor_mensajes_IO, NULL, escuchar_mensajes_IO, (void*)disp);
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

// Espera mensajes de un dispositivo particular con recv() y los carga con sem_post(), 
// triggereando una accion del manejador principal segun el codigo del mensaje.
void* escuchar_mensajes_IO (void* arg)
{
	t_dispositivo_IO* disp = (t_dispositivo_IO*)arg;
	log_debug(logger_kernel, "Escuchando mensajes del dispositivo '%s'.", disp->ID);
	while(true)
	{
		t_codigo_mensaje_IO cod = esperar_codigo_mensaje_IO(disp->fd_conexion);
		switch(cod)
		{
			case FIN_DE_IO:
				log_warning(logger_kernel, "Se recibio un aviso de FIN DE IO de '%s' (socket %d).", disp->ID, disp->fd_conexion);
				cargar_mensaje_IO(crear_mensaje_IO(disp->ID, disp->fd_conexion, cod));
				sem_post(&hay_mensaje_IO);
				break; // sigo escuchando mensajes del dispositivo.

		    case DESCONEXION: 
				// NOTA: cuando agreguemos manejo de señales, separar este caso del default.
			default:
				log_warning(logger_kernel, "Se recibio un aviso de DESCONEXION de '%s' (socket %d).", disp->ID, disp->fd_conexion);
				cargar_mensaje_IO(crear_mensaje_IO(disp->ID, disp->fd_conexion, DESCONEXION));
				sem_post(&hay_mensaje_IO);
				return NULL; // dejo de escuchar mensajes del dispositivo (cierro el hilo), pero aun no lo destruyo.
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
        return DESCONEXION;
    }
	// log_trace(logger_kernel, "Se recibieron %d bytes.", bytes_recibidos);
	return buffer;
}

// 1.6) 

// Hilo manejador de mensajes, general para mensajes provenientes de cualquier dispositivo de IO.
int lanzar_manejador_mensajes_IO()
{
    pthread_t manejador_mensajes_IO;
	int res_create = pthread_create(&manejador_mensajes_IO, NULL, atender_mensajes_IO, NULL);
	if(res_create != 0)
	{
		log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_create));
		return -1;
	}
	int res_detach = pthread_detach(manejador_mensajes_IO);
	if(res_detach != 0)
	{
		log_error(logger_kernel, "Error de pthread_detach() (%s).", strerror(res_detach));
		return -1;
	}
	return 0;
}

/* Espera mensajes con sem_wait() y los maneja segun el tipo, realizando distintos sem_post():

- avisa al planificador de mediano plazo que hay un nuevo proceso en SUSP_READY.
- avisa al planificador de corto plazo que hay un nuevo proceso en READY.
- avisa al manejador de peticiones que hay una nueva peticion.

Sin embargo tmb finaliza procesos cuando corresponde (tarea que sería del plani de largo plazo).

Nota: solo necesita de los planificadores en el caso de FIN DE IO, y para que haya FIN DE IO tiene
que haber procesos ejecutando (en cuyo caso los planificadores ya estaban andando). Luego, este hilo 
puede arrancar antes o despues de los planificadores, da igual el orden de ejecución. 
*/
void* atender_mensajes_IO(void* arg)
{
	log_debug(logger_kernel, "Escuchando mensajes de dispositivos de IO.");
	while(true)
	{
		sem_wait(&hay_mensaje_IO);

        pthread_mutex_lock(&mutex_mensajes_IO);
		t_mensaje_IO* mensaje = list_remove(mensajes_IO, list_size(mensajes_IO)-1);
		pthread_mutex_unlock(&mutex_mensajes_IO);

        t_dispositivo_IO* disp = buscar_disp_por_socket(mensaje->fd_conexion);
        
        switch(mensaje->codigo_mensaje)
        {
            case FIN_DE_IO:
                t_pcb* proceso = buscar_proceso_por_pid(disp->PID_ejecutando);
                if(!proceso)
                {
                    log_error(logger_kernel, "El proceso asociado (%d) no existe en el sistema.", disp->PID_ejecutando);
                    break;
                }
                if(proceso->estado == SUSP_BLOCKED)
                {
                    log_debug(logger_kernel, "El proceso estaba en SUSP_BLOCKED.");
					log_info(logger_kernel, "## (%d) finalizó IO y pasa a SUSP_READY.", proceso->pid);
					desbloquear_por_fin_de_IO(proceso);
					sem_post(&nuevo_proceso_en_susp_ready); // avisa al plani de mediano plazo para que planifique (en realidad es el de largo).
                }
                else
                {
                    log_info(logger_kernel, "## (%d) finalizó IO y pasa a READY.", proceso->pid);
					desbloquear_por_fin_de_IO(proceso);
                    sem_post(&sem_nuevo_proceso_en_ready); // avisa al plani de corto plazo para que planifique.
                }
                if(list_is_empty(disp->PIDs_esperando))
                {
                    disp->PID_ejecutando = -1;
                    disp->estado = LIBRE;
                    //imprimir_dispositivo(disp);
                }
                else
                {
                    log_debug(logger_kernel, "El dispositivo tenia otros procesos esperando. Enviando a ejecutar el primero en cola.");
                    int* primero_en_cola = list_remove(disp->PIDs_esperando, 0);
					int PID_a_ejecutar = *primero_en_cola;
					free(primero_en_cola);
					poner_a_ejecutar_IO(disp, PID_a_ejecutar);
                    atender_peticion_pendiente(disp->PID_ejecutando);
                    //imprimir_dispositivo(disp);
                }
                destruir_mensaje_IO(mensaje);
                break;

            case NUEVA_CONEXION:
                t_dispositivo_IO* instancia_anterior = buscar_otra_instancia(disp);
                if(instancia_anterior != NULL && !list_is_empty(instancia_anterior->PIDs_esperando))
                {
                    log_debug(logger_kernel, "Hay una instancia anterior con procesos esperando. Transfiriendo el primero en cola.");
					int* primero_en_cola = list_remove(instancia_anterior->PIDs_esperando, 0);
					int PID_a_ejecutar = *primero_en_cola;
					free(primero_en_cola);
	                poner_a_ejecutar_IO(disp, PID_a_ejecutar);
					actualizar_peticion_pendiente(disp->PID_ejecutando, disp->fd_conexion); // IMPORTANTE!
                    atender_peticion_pendiente(disp->PID_ejecutando);
					//imprimir_dispositivo(disp);
                }
                mostrar_dispositivos(); // debug.
                destruir_mensaje_IO(mensaje);
                break;

            case DESCONEXION:
                if((buscar_proceso_por_pid(disp->PID_ejecutando)) != NULL)
                {
                    log_debug(logger_kernel, "El dispositivo tenia un proceso ejecutando. Finalizando proceso.");
                    finalizar_proceso(logger_kernel, disp->PID_ejecutando);
                }
                if(!list_is_empty(disp->PIDs_esperando))
                {
                    log_debug(logger_kernel, "El dispositivo tenia procesos en espera.");
                    t_dispositivo_IO* otra_instancia = buscar_otra_instancia(disp);
                    if(otra_instancia)
                    {
                        log_debug(logger_kernel, "Hay otra instancia del mismo dispositivo. Transfiriendo procesos en cola de espera.");
                        transferir_procesos_en_espera(disp, otra_instancia); // esto ya pone a ejecutar el primero en cola.
                    }
                    else
                    {
                        log_debug(logger_kernel, "No hay otras instancias del mismo dispositivo. Finalizando procesos en cola de espera.");
                        finalizar_procesos_en_espera(disp);
                    }
                }
                quitar_dispositivo(disp);
                destruir_dispositivo(disp);
                mostrar_dispositivos(); // debug.
                destruir_mensaje_IO(mensaje);
                break;

            default:
                log_error(logger_kernel, "Codigo de mensaje desconocido.");
                destruir_mensaje_IO(mensaje);
                break;
        }
	}
	return NULL;
}

void atender_peticion_pendiente(int pid)
{
    t_peticion_IO* peticion = buscar_peticion_pendiente(pid);
    if(!peticion)
    {
        log_error(logger_kernel, "No se pudo atender la peticion pendiente asociada al PID ingresado (la peticion no existe).");
        return;
    }
    quitar_peticion_pendiente(peticion);
    cargar_peticion_IO(peticion);
    sem_post(&hay_peticion_IO);
}

// 1.7) 

// Hilo manejador de peticiones de IO, general para peticiones provenientes de cualquier proceso del sistema.
int lanzar_manejador_peticiones_IO()
{
	pthread_t manejador_peticiones_IO;
	int res_pthread_create = pthread_create(&manejador_peticiones_IO, NULL, atender_peticiones_IO, NULL);
	if(res_pthread_create != 0)
	{
		log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_pthread_create));
		return -1;
	}
	int res_pthread_detach = pthread_detach(manejador_peticiones_IO);
	if(res_pthread_detach != 0)
	{
		log_error(logger_kernel, "Error de pthread_detach() (%s).", strerror(res_pthread_detach));
		return -1;
	}
	return 0;
}

// Espera peticiones con sem_wait() y las redirige al dispositivo correspondiente, destruyendolas luego.
void* atender_peticiones_IO (void* arg)
{
	log_debug(logger_kernel, "Escuchando peticiones de IO.");
	while(true)
	{
		sem_wait(&hay_peticion_IO);

		pthread_mutex_lock(&mutex_peticiones_IO);
		t_peticion_IO* peticion = list_remove(peticiones_IO, list_size(peticiones_IO)-1); // creo una copia local a la ultima peticion y la quito de la lista.
		pthread_mutex_unlock(&mutex_peticiones_IO);

		if((enviar_peticion_IO(peticion, peticion->fd_conexion)) == -1)
			log_error(logger_kernel, "No se pudo enviar la peticion de IO a '%s'.", peticion->ID_dispositivo);

		destruir_peticion_IO(peticion);
	}
	return NULL;
}
// Refactor 22-07: las peticiones asocian de forma UNIVOCA el PID con el SOCKET del disp asignado por el planificador en atender_syscall_IO().
// Ya no se vuelve a buscar y copiar el dispositivo, y mucho menos por ID.

// Precondicion: el dispositivo solicitado existe (está conectado y cargado en el sistema) y está LIBRE (esperando peticiones).
int enviar_peticion_IO(t_peticion_IO* peticion, int fd_conexion)
{
	int bytes_enviados = -1;
    
	int PID = peticion->PID;
    bytes_enviados = send(fd_conexion, &PID, sizeof(int), 0);
    if(bytes_enviados == -1)
    {
        log_error(logger_kernel, "Error de send() (%s).", strerror(errno));
        return -1;
    }
	int tiempo = peticion->tiempo_de_uso; // en milisegundos.
	bytes_enviados = send(fd_conexion, &tiempo, sizeof(int), 0);
    if(bytes_enviados == -1)
    {
        log_error(logger_kernel, "Error de send() (%s).", strerror(errno));
        return -1;
    }
	log_debug(logger_kernel, "Se envio una peticion de IO del proceso (%d) al disp de socket %d.", PID, fd_conexion);
	return 0;
}
// Poscondicion: el PID (un int) y tiempo de uso (en milisegundos) son enviados al dispositivo correspondiente.

// 2)

int finalizar_comunicacion_IO()
{
	cerrar_socket(fd_escucha_IO, logger_kernel);
	if(destruir_semaforos(semaforos_IO, CANT_SEMAFOROS_IO, logger_kernel))
	{
		log_error(logger_kernel, "No se pudieron destruir los semaforos de IO.");
		return -1;
	}
	if(destruir_mutexes(mutexes_IO, CANT_MUTEXES_IO, logger_kernel))
	{
		log_error(logger_kernel, "No se pudieron destruir los mutexes de IO.");
		return -1;
	}
	list_destroy_and_destroy_elements(dispositivos_IO, destruir_dispositivo);
	list_destroy_and_destroy_elements(mensajes_IO, destruir_mensaje_IO);
	list_destroy_and_destroy_elements(peticiones_IO, destruir_peticion_IO);
	list_destroy_and_destroy_elements(peticiones_pendientes, destruir_peticion_IO);
	return 0;
}

// =====================================================================================================================================

// Auxiliares para el manejo de dispositivos

t_dispositivo_IO* crear_dispositivo(char* ID_disp, int fd_conexion)
{
	if(!ID_disp) 
	{
		log_error(logger_kernel, "No se pudo crear el dispositivo (ID invalido).");
		return NULL;
	}
	t_dispositivo_IO* disp = malloc(sizeof(t_dispositivo_IO)); // se libera al destruir el dispositivo.
    disp->ID = strdup(ID_disp); // se libera al destruir el dispositivo (es independiente del ID recibido por parametro).
	disp->fd_conexion = fd_conexion; // se libera al destruir el dispositivo (el socket de conexion ahora esta asociado a él).
	disp->estado = LIBRE;
	disp->PID_ejecutando = -1;
	disp->PIDs_esperando = list_create(); // se libera al destruir el dispositivo.
    return disp;
}

void destruir_dispositivo(void* ptr)
{
    if(!ptr) return;
	t_dispositivo_IO* disp = (t_dispositivo_IO*)ptr;
    if(disp->ID) free(disp->ID);
    cerrar_socket(disp->fd_conexion, logger_kernel);
	list_destroy_and_destroy_elements(disp->PIDs_esperando, free); // sus elementos son punteros simples (int*).
	free(disp);
}

void cargar_dispositivo(t_dispositivo_IO* disp)
{
	if(!disp) 
	{
		log_error(logger_kernel, "No se pudo cargar el dispositivo (no existe).");
		return;
	}
	pthread_mutex_lock(&mutex_dispositivos_IO);
	list_add(dispositivos_IO, disp);
	pthread_mutex_unlock(&mutex_dispositivos_IO);
}

void quitar_dispositivo(t_dispositivo_IO* disp)
{
	if(!disp)
	{
		log_error(logger_kernel, "No se pudo quitar el dispositivo (no existe).");
		return;
	}
	pthread_mutex_lock(&mutex_dispositivos_IO);
	list_remove_element(dispositivos_IO, disp);
	pthread_mutex_unlock(&mutex_dispositivos_IO);
}

void mostrar_dispositivos()
{
	if(list_is_empty(dispositivos_IO))
	{
		log_trace(logger_kernel, "No hay dispositivos de IO conectados.");
		return;
	}
	log_trace(logger_kernel, "Dispositivos conectados:");
	list_iterate(dispositivos_IO, imprimir_dispositivo);
}

// Precondicion: el dispositivo existe y tiene un ID valido (disp && disp->ID).
void imprimir_dispositivo(void* ptr)
{
	t_dispositivo_IO* disp = (t_dispositivo_IO*)ptr;
	if(!disp || !disp->ID)
	{
		log_error(logger_kernel, "No se pudo imprimir el dispositivo (no existe o su ID es invalido).");
		return;
	}
	log_trace(logger_kernel, "- ID: %s", disp->ID);
	log_trace(logger_kernel, "- estado: %s", mostrar_estado_disp(disp->estado));
	log_trace(logger_kernel, "- fd socket: %d", disp->fd_conexion);
	if(disp->PID_ejecutando == -1)
		log_trace(logger_kernel, "- proceso ejecutando: no hay");
	else
		log_trace(logger_kernel, "- proceso ejecutando: %d", disp->PID_ejecutando);
	mostrar_PIDs_esperando(disp);
	log_trace(logger_kernel, "----------------------------");
}

char* mostrar_estado_disp(t_estado_IO estado)
{
    switch(estado)
	{
        case LIBRE:
            return "LIBRE";
        case OCUPADO:
            return "OCUPADO";
		default:
			return "DESCONOCIDO";
    }
}

void mostrar_PIDs_esperando(t_dispositivo_IO* disp)
{
	if(list_is_empty(disp->PIDs_esperando))
	{
		log_trace(logger_kernel, "- procesos en espera: no hay");
		return;
	}
	list_iterate(disp->PIDs_esperando, imprimir_PIDs_esperando);
}

void imprimir_PIDs_esperando(void* ptr)
{
	int* PID_esperando = (int*)ptr;
	log_trace(logger_kernel, "- proceso en espera: %d", *PID_esperando);
}

t_dispositivo_IO* buscar_disp_optimo(char* ID_buscado)
{
    t_dispositivo_IO* mejor_disp = NULL;
    int menor_cola = 25; // caso base para buscar el mínimo.

    for(int i=0; i < list_size(dispositivos_IO); i++)
	{
        t_dispositivo_IO* disp = (t_dispositivo_IO*)list_get(dispositivos_IO, i);

        if(!disp || strcmp(disp->ID, ID_buscado) != 0)
            continue; // incrementa y sigue iterando.

        if(disp->estado == LIBRE)
            return disp; // prioriza el que matchee ID y ademas esté libre.

        int tam_cola = list_size(disp->PIDs_esperando);
        if(tam_cola < menor_cola) 
		{
            menor_cola = tam_cola;
            mejor_disp = disp; // va guardando el de menor cola para cuando termine de iterar.
        }
    }
    return mejor_disp;
}
// Poscondicion: devuelve el primer disp LIBRE que encuentre, o el OCUPADO de menor cola de espera, o NULL si ninguno matchea por ID.

t_dispositivo_IO* buscar_disp_por_ID(char* ID_buscado)
{
    t_dispositivo_IO* disp;
    for(int i=(list_size(dispositivos_IO)-1); i >= 0; i--)
    {
        disp = (t_dispositivo_IO*)list_get(dispositivos_IO, i);
        if(disp && !strcmp(disp->ID, ID_buscado))
            return disp;
    }
    return NULL;
}
// Poscondicion: devuelve el ultimo dispositivo de la lista cuyo ID coincide con el buscado (priorizando los que además estén libres).
// Este orden de recorrido evita devolver instancias anteriores cuando se busca por ID un dispositivo recien conectado (porque está al final).
// PERO OJO: NO ES SEGURA PARA OTROS USOS! Ej.: al asociar mensaje con dispositivo remitente (no es un criterio univoco --> usar socket).

t_dispositivo_IO* buscar_disp_por_socket(int fd_socket)
{
    t_dispositivo_IO* disp;
    for(int i=0; i < list_size(dispositivos_IO); i++)
    {
        disp = (t_dispositivo_IO*)list_get(dispositivos_IO, i);
        if(disp && disp->fd_conexion == fd_socket)
            return disp;
    }
    return NULL;
}

t_dispositivo_IO* buscar_otra_instancia(t_dispositivo_IO* disp)
{
    t_dispositivo_IO* instancia;
    for(int i=0; i < list_size(dispositivos_IO); i++)
    {
        instancia = (t_dispositivo_IO*)list_get(dispositivos_IO, i);
        if(instancia && instancia != disp && !strcmp(instancia->ID, disp->ID))
            return instancia;
    }
    return NULL;
}
// Poscondicion: devuelve otra instancia del disp de referencia, o NULL si no la hay (usa la direccion real como criterio de comparacion).

void poner_a_ejecutar_IO(t_dispositivo_IO* disp, int pid)
{
	if(!disp)
	{
		log_error(logger_kernel, "El dispositivo no existe.");
		return;
	}
	disp->PID_ejecutando = pid;
    disp->estado = OCUPADO;
}

void poner_en_cola_de_espera(t_dispositivo_IO* disp, int pid)
{
	if(!disp)
	{
		log_error(logger_kernel, "El dispositivo no existe.");
		return;
	}
	int* PID_a_agregar = malloc(sizeof(int)); // se libera al destruir la lista de PIDs_esperando (o sea al destruir el disp).
    *PID_a_agregar = pid;
    list_add(disp->PIDs_esperando, PID_a_agregar);
}

void transferir_procesos_en_espera(t_dispositivo_IO* fuente, t_dispositivo_IO* destino)
{
    if(!fuente || !destino)
    {
        log_error(logger_kernel, "Alguno de los dos dispositivos no existe.");
        return;
    }
    if(list_is_empty(fuente->PIDs_esperando))
    {
        log_error(logger_kernel, "El dispositivo fuente no tiene procesos en espera.");
        return;
    }
    while(!list_is_empty(fuente->PIDs_esperando))
    {
        int* PID_a_transferir = malloc(sizeof(int)); // se libera al destruir el dispositivo (y con él, su cola de procesos en espera).
        int* primero_en_cola = list_remove(fuente->PIDs_esperando, 0); // va sacando de adelante hacia atras (la cola se va acortando).
		*PID_a_transferir = *primero_en_cola; // copio el contenido en una copia independiente.
		free(primero_en_cola);
        list_add(destino->PIDs_esperando, PID_a_transferir); // los transfiere como copias independientes (solo copia el contenido). NO LIBERAR.
		actualizar_peticion_pendiente(*PID_a_transferir, destino->fd_conexion); // y les actualiza su respectiva peticion al socket del nuevo disp.
    }
	if(destino->estado == LIBRE)
	{
		int* primero_en_cola = list_remove(destino->PIDs_esperando, 0); // si pasó por el while anterior, entonces hay al menos uno en espera.
		int PID_a_ejecutar = *primero_en_cola;
		free(primero_en_cola);
	    poner_a_ejecutar_IO(destino, PID_a_ejecutar);
		actualizar_peticion_pendiente(PID_a_ejecutar, destino->fd_conexion);
        atender_peticion_pendiente(destino->PID_ejecutando);
	}
}

void finalizar_procesos_en_espera(t_dispositivo_IO* disp)
{
	if(!disp)
	{
		log_error(logger_kernel, "No se pudieron finalizar los procesos en espera (el disp no existe).");
		return;
	}
	for(int i=0; i < list_size(disp->PIDs_esperando); i++)
	{
		int PID_a_finalizar = *(int*)list_get(disp->PIDs_esperando, i);
		finalizar_proceso(logger_kernel, PID_a_finalizar);
	}
}

// =====================================================================================================================================

// Auxiliares para el manejo de peticiones

t_peticion_IO* crear_peticion_IO(char* ID_disp, int fd_socket, int tiempo, int pid)
{
	if(ID_disp == NULL)
	{
		log_error(logger_kernel, "No se pudo crear la peticion de IO (ID invalido).");
		return NULL;
	}
	t_peticion_IO* peticion = malloc(sizeof(t_peticion_IO)); // se libera al eliminar la peticion.
	peticion->ID_dispositivo = strdup(ID_disp); // se libera al eliminar la peticion (es independiente del ID recibido por parametro).
	peticion->fd_conexion = fd_socket; // permite identificar al dispositivo asociado de forma univoca.
	peticion->tiempo_de_uso = tiempo;
	peticion->PID = pid;
    return peticion;
}

void cargar_peticion_IO(t_peticion_IO* peticion)
{
	if(!peticion)
	{
		log_error(logger_kernel, "La peticion no existe.");
		return;
	}
	pthread_mutex_lock(&mutex_peticiones_IO);
	list_add(peticiones_IO, peticion);
	pthread_mutex_unlock(&mutex_peticiones_IO);
}

void cargar_peticion_pendiente(t_peticion_IO* peticion_pend)
{
	if(!peticion_pend)
	{
		log_error(logger_kernel, "La peticion pendiente no existe.");
		return;
	}
	pthread_mutex_lock(&mutex_peticiones_pendientes);
	list_add(peticiones_pendientes, peticion_pend);
	pthread_mutex_unlock(&mutex_peticiones_pendientes);
}

void quitar_peticion_pendiente(t_peticion_IO* peticion_pend)
{
	if(!peticion_pend)
	{
		log_error(logger_kernel, "La peticion pendiente no existe.");
		return;
	}
	pthread_mutex_lock(&mutex_peticiones_pendientes);
	list_remove_element(peticiones_pendientes, peticion_pend);
	pthread_mutex_unlock(&mutex_peticiones_pendientes);
}

void destruir_peticion_pendiente(int pid)
{
	t_peticion_IO* peticion = buscar_peticion_pendiente(pid);
    if(!peticion) return;
    quitar_peticion_pendiente(peticion);
    destruir_peticion_IO(peticion);
}
// Poscondicion: destruye la peticion pendiente que tenga el proceso indicado, o no hace nada si no tiene ninguna (no imprime error).

void destruir_peticion_IO(void* ptr)
{
	if(!ptr) return;
	t_peticion_IO* peticion = (t_peticion_IO*)ptr;
	if(peticion->ID_dispositivo) free(peticion->ID_dispositivo);
	free(peticion);
}

void mostrar_peticiones_pendientes()
{
	if(list_is_empty(peticiones_pendientes))
	{
		log_debug(logger_kernel, "No hay peticiones pendientes.");
		return;
	}
	log_trace(logger_kernel, "Peticiones pendientes:");
	list_iterate(peticiones_pendientes, imprimir_peticion_pendiente);
}

void imprimir_peticion_pendiente(void* ptr)
{
	t_peticion_IO* peticion = (t_peticion_IO*)ptr;
	if(!peticion || !peticion->ID_dispositivo)
	{
		log_error(logger_kernel, "Peticion o ID disp invalidos.");
		return;
	}
	log_trace(logger_kernel, "- peticion: %p", peticion);
	log_trace(logger_kernel, "- PID: %d", peticion->PID);
	log_trace(logger_kernel, "- ID disp: %s", peticion->ID_dispositivo);
	log_trace(logger_kernel, "- fd conexion: %d", peticion->fd_conexion);
	log_trace(logger_kernel, "- tiempo de uso: %d ms", peticion->tiempo_de_uso);
	log_trace(logger_kernel, "----------------------------");
}

void imprimir_peticion(t_peticion_IO* peticion)
{
	log_trace(logger_kernel, "- PID: %d", peticion->PID);
	log_trace(logger_kernel, "- ID disp: %s", peticion->ID_dispositivo);
	log_trace(logger_kernel, "- fd conexion: %d", peticion->fd_conexion);
	log_trace(logger_kernel, "- tiempo de uso: %d ms", peticion->tiempo_de_uso);
}

t_peticion_IO* buscar_peticion_pendiente(int pid)
{
	t_peticion_IO* peticion;
    for(int i=0; i < list_size(peticiones_pendientes); i++)
    {
        peticion = (t_peticion_IO*)list_get(peticiones_pendientes, i);
        if(peticion != NULL && peticion->PID == pid)
            return peticion;
    }
    return NULL;
}

void actualizar_peticion_pendiente(int pid, int nuevo_socket)
{
	t_peticion_IO* peticion = buscar_peticion_pendiente(pid); // primero obtengo la peticion pendiente por PID.
	if(!peticion)
	{
		log_error(logger_kernel, "No se encontro ninguna peticion pendiente asociada al proceso (%d).", pid);
		return;
	}
	pthread_mutex_lock(&mutex_peticiones_pendientes);
	peticion->fd_conexion = nuevo_socket; // luego le actualizo el socket.
	pthread_mutex_unlock(&mutex_peticiones_pendientes);
	log_debug(logger_kernel, "Peticion pendiente del proceso (%d) actualizada con exito.", pid); // para debug. Luego lo quito.
}

// =====================================================================================================================================

// Auxiliares para el manejo de mensajes

t_mensaje_IO* crear_mensaje_IO(char* ID_disp, int fd_socket, t_codigo_mensaje_IO cod_mensaje)
{
	if(!ID_disp)
	{
		log_error(logger_kernel, "No se pudo crear el mensaje de IO (ID invalido).");
		return NULL;
	}
	t_mensaje_IO* mensaje = malloc(sizeof(t_mensaje_IO)); // se libera al destruir el mensaje.
    mensaje->ID_dispositivo = strdup(ID_disp); // se libera al destruir el mensaje (es independiente del ID recibido por parametro).
	mensaje->fd_conexion = fd_socket; // permite identificar al dispositivo remitente de forma univoca.
	mensaje->codigo_mensaje = cod_mensaje;
    return mensaje;
}

void cargar_mensaje_IO(t_mensaje_IO* mensaje)
{
	if(!mensaje) 
	{
		log_error(logger_kernel, "El mensaje no existe.");
		return;
	}
	pthread_mutex_lock(&mutex_mensajes_IO);
	list_add(mensajes_IO, mensaje);
	pthread_mutex_unlock(&mutex_mensajes_IO);
}

void destruir_mensaje_IO(void* ptr)
{
	if(!ptr) return;
	t_mensaje_IO* mensaje = (t_mensaje_IO*)ptr;
	if(mensaje->ID_dispositivo) free(mensaje->ID_dispositivo);
	free(mensaje);
}
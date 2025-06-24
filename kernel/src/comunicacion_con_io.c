#include "comunicacion_con_io.h"
#include "utils_kernel.h"

// Listas globales para comunicacion con dispositivos de IO.
t_list* dispositivos_IO = NULL;
t_list* mensajes_IO = NULL;
t_list* peticiones_IO = NULL;
t_list* peticiones_pendientes = NULL;
t_list** listas_IO[CANT_LISTAS_IO] = {&dispositivos_IO, &mensajes_IO, &peticiones_IO, &peticiones_pendientes};

// Mutexes para proteger listas globales.
pthread_mutex_t mutex_dispositivos_IO;
pthread_mutex_t mutex_mensajes_IO;
pthread_mutex_t mutex_peticiones_IO;
pthread_mutex_t mutex_peticiones_pendientes;
pthread_mutex_t* mutexes_IO[CANT_MUTEXES_IO] = {&mutex_dispositivos_IO, &mutex_mensajes_IO, &mutex_peticiones_IO, &mutex_peticiones_pendientes};

// Semaforos para envio de señales entre los manejadores y el planificador.
sem_t hay_mensaje_IO;
sem_t hay_peticion_IO;
sem_t* semaforos_IO[CANT_SEMAFOROS_IO] = {&hay_mensaje_IO, &hay_peticion_IO};

// Socket de escucha global (es uno solo para todo el programa).
int fd_escucha_IO = -1;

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
	if((lanzar_manejador_solicitudes_IO()) == -1)
		return 5;
	if((lanzar_manejador_peticiones_IO()) == -1)
		return 6;
	return 0;
}

int finalizar_comunicacion_IO()
{
	cerrar_socket(fd_escucha_IO, logger_kernel);
	if((destruir_semaforos(semaforos_IO, CANT_SEMAFOROS_IO, logger_kernel)) != 0)
		return 1;
	if((destruir_mutexes(mutexes_IO, CANT_MUTEXES_IO, logger_kernel)) != 0)
		return 2;
	list_destroy_and_destroy_elements(dispositivos_IO, destruir_dispositivo);
	list_destroy_and_destroy_elements(mensajes_IO, destruir_mensaje_IO);
	list_destroy_and_destroy_elements(peticiones_IO, destruir_peticion_IO);
	list_destroy_and_destroy_elements(peticiones_pendientes, destruir_peticion_IO);
	return 0;
}

// -------------------------------------------------------------------------------------------------------------------------------------
// ------------------------------------ Recepcion de solicitudes de CONEXION de dispositivos de IO ------------------------------------- 
// -------------------------------------------------------------------------------------------------------------------------------------

// Precondicion: todas las variables globales fueron debidamente inicializadas.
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

// Precondicion: hay un socket de escucha abierto y funcional (el server está levantado).
void* atender_solicitudes_IO(void* arg)
{
	while(true)
	{
		log_info(logger_kernel, "Esperando nuevas solicitudes de conexion de dispositivos de IO...");
		int fd_conexion = esperar_cliente(fd_escucha_IO, logger_kernel); // bloqueante.
		if(fd_conexion == -1)
			continue; // vuelvo a escuchar conexiones (no tiro el server).
		if((esperar_saludo(fd_conexion, logger_kernel)) == -1) // bloqueante.
		{
			cerrar_socket(fd_conexion, logger_kernel);
			continue; // vuelvo a escuchar conexiones (no tiro el server).
		}
		char* ID_dispositivo = esperar_ID(fd_conexion); // bloqueante.
		if(ID_dispositivo == NULL)
		{
			cerrar_socket(fd_conexion, logger_kernel);
			continue; // vuelvo a escuchar conexiones (no tiro el server).
		}
		t_dispositivo_IO* disp = crear_dispositivo(ID_dispositivo, fd_conexion);
		free(ID_dispositivo); // libero el espacio alocado por esperar_ID().
		registrar_dispositivo(disp); // lo agrego a la lista y aviso al plani.

		// lanzo un receptor de mensajes para ese disp solo cuando ya esta conectado y registrado.
		if((lanzar_receptor_mensajes_IO(disp)) == -1) 
			log_error(logger_kernel, "No se pudo lanzar el hilo receptor de mensajes de IO.");
	}
	return NULL;
}

// Precondicion: hay un socket de conexion abierto y funcional (estamos conectados a un disp de IO).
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
	// log_debug(logger_kernel, "Se recibieron %d bytes.", bytes_recibidos);

	char* ID_dispositivo = strdup(buffer_ID); // se libera luego de haber registrado el dispositivo.
	if(ID_dispositivo == NULL)
	{
		log_error(logger_kernel, "Error al copiar el ID del dispositivo.");
        return NULL;
	}
	return ID_dispositivo;
}

// Precondicion: el struct del dispositivo ya fue creado e inicializado.
void registrar_dispositivo(t_dispositivo_IO* disp)
{
	pthread_mutex_lock(&mutex_dispositivos_IO);
	list_add(dispositivos_IO, disp);
	pthread_mutex_unlock(&mutex_dispositivos_IO);

	pthread_mutex_lock(&mutex_mensajes_IO);
	list_add(mensajes_IO, crear_mensaje_IO(disp->ID, NUEVA_CONEXION));
	pthread_mutex_unlock(&mutex_mensajes_IO);

	sem_post(&hay_mensaje_IO);
}
// Poscondicion: el disp actual queda enlazado al final de la lista de dispositivos, y el planificador recibe una señal de NUEVA CONEXION.

// -------------------------------------------------------------------------------------------------------------------------------------
// ------------------ Recepcion y envio de mensajes de FIN DE IO y DESCONEXION de dispositivos de IO al planificador -------------------
// -------------------------------------------------------------------------------------------------------------------------------------

// Precondicion: el dispositivo recibido por parametro esta conectado y registrado.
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

void* escuchar_mensajes_IO (void* arg)
{
	t_dispositivo_IO* disp = (t_dispositivo_IO*)arg;
	log_info(logger_kernel, "Esperando mensajes del dispositivo '%s'...", disp->ID); // bloqueante.

	while(true)
	{
		t_codigo_mensaje_IO cod = esperar_codigo_mensaje_IO(disp->fd_conexion);
		switch(cod)
		{
			case FIN_DE_IO:
				pthread_mutex_lock(&mutex_mensajes_IO);
				list_add(mensajes_IO, crear_mensaje_IO(disp->ID, cod));
				pthread_mutex_unlock(&mutex_mensajes_IO);

				sem_post(&hay_mensaje_IO);
				break; // sigo escuchando mensajes del dispositivo.

		    case DESCONEXION:
			/* NOTA: cuando hagamos manejo de señales para finalizacion controlada, habilitar este caso separándolo del default.
				
				pthread_mutex_lock(&mutex_mensajes_IO);
				list_add(mensajes_IO, crear_mensaje_IO(disp->ID, cod));
				pthread_mutex_unlock(&mutex_mensajes_IO);

				sem_post(&hay_mensaje_IO);
				return NULL; // dejo de escuchar mensajes (cierro el hilo), pero no destruyo el dispositivo.

			default:
				return NULL; // dejo de escuchar mensajes (cierro el hilo), pero no destruyo el dispositivo.
			*/
			default:
				pthread_mutex_lock(&mutex_mensajes_IO);
				list_add(mensajes_IO, crear_mensaje_IO(disp->ID, DESCONEXION));
				pthread_mutex_unlock(&mutex_mensajes_IO);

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
	// log_debug(logger_kernel, "Se recibieron %d bytes.", bytes_recibidos);
	return buffer;
}
// -------------------------------------------------------------------------------------------------------------------------------------
// --------------------------- Recepcion y envio de PETICIONES DE IO del planificador a dispositivos de IO -----------------------------
// -------------------------------------------------------------------------------------------------------------------------------------

// Precondicion: las variables globales (listas, mutexes y semaforos) fueron debidamente inicializadas.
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

void* atender_peticiones_IO (void* arg)
{
	while(true)
	{
		log_info(logger_kernel, "Escuchando nuevas peticiones de IO.");
		sem_wait(&hay_peticion_IO);

		pthread_mutex_lock(&mutex_peticiones_IO);
		t_peticion_IO* peticion = list_remove(peticiones_IO, list_size(peticiones_IO)-1); // creo una copia local a la ultima peticion y la quito de la lista.
		pthread_mutex_unlock(&mutex_peticiones_IO);

		t_dispositivo_IO* disp = buscar_dispositivo_por_ID(peticion->ID_dispositivo); // creo una copia local al dispositivo asociado a dicha peticion.
		if((enviar_peticion_IO(peticion, disp->fd_conexion)) == -1)
			log_error(logger_kernel, "No se pudo enviar la peticion de IO a '%s'.", peticion->ID_dispositivo);

		destruir_peticion_IO(peticion);
	}
	return NULL;
}
// Poscondicion: la ultima peticion de la lista es removida, atendida y destruida.

// Precondicion: el dispositivo solicitado existe (está conectado y registrado) y está LIBRE (puede atender peticiones).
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
	log_debug(logger_kernel, "Se envio una peticion de IO.");
	imprimir_peticion(peticion);
	return 0;
}
// Poscondicion: el PID (un int) y tiempo de uso (en milisegundos) son enviados al dispositivo correspondiente.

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

t_dispositivo_IO* buscar_dispositivo_por_ID(char* ID_buscado)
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
// Poscondicion: devuelve el ultimo dispositivo de la lista cuyo ID coincide con el buscado.
// Este orden de recorrido evita devolver instancias anteriores cuando se busca por ID un dispositivo recien conectado.

// Precondicion: el disp de referencia esta al final de la lista.
t_dispositivo_IO* buscar_instancia_anterior_por_ID(char* ID_buscado)
{
    t_dispositivo_IO* instancia;
    for(int i=0; i < list_size(dispositivos_IO)-1; i++) // ojo, no seria <= ?
    {
        instancia = (t_dispositivo_IO*)list_get(dispositivos_IO, i);
        if(instancia && !strcmp(instancia->ID, ID_buscado))
            return instancia;
    }
    return NULL;
}
// Poscondicion: devuelve una instancia anterior del disp de referencia, o NULL si no la hay.

t_dispositivo_IO* buscar_otra_instancia(t_dispositivo_IO* disp)
{
    t_dispositivo_IO* instancia;
    for(int i=0; i < list_size(dispositivos_IO)-1; i++) // ojo, no seria <= ?
    {
        instancia = (t_dispositivo_IO*)list_get(dispositivos_IO, i);
        if(instancia && instancia != disp && !strcmp(instancia->ID, disp->ID))
            return instancia;
    }
    return NULL;
}
// Poscondicion: devuelve otra instancia del disp de referencia, o NULL si no la hay (usa la direccion real como criterio de comparacion).

void agregar_PID_ejecutando(t_dispositivo_IO* disp, int pid)
{
	if(!disp)
	{
		log_error(logger_kernel, "El dispositivo no existe.");
		return;
	}
	disp->PID_ejecutando = pid;
    disp->estado = OCUPADO;
}

void agregar_PID_esperando(t_dispositivo_IO* disp, int pid)
{
	if(!disp)
	{
		log_error(logger_kernel, "El dispositivo no existe.");
		return;
	}
	int* pid_ptr = malloc(sizeof(int)); // se libera al destruir la lista de PIDs_esperando (o sea al destruir el disp).
    *pid_ptr = pid;
    list_add(disp->PIDs_esperando, pid_ptr);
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
	log_trace(logger_kernel, "- disp: %p", disp);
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

void transferir_procesos_en_espera(t_dispositivo_IO* fuente, t_dispositivo_IO* destino)
{
    if(fuente == NULL || destino == NULL)
    {
        log_error(logger_kernel, "Alguno de los dispositivos es invalido (NULL).");
        return;
    }
    if(list_is_empty(fuente->PIDs_esperando))
    {
        log_error(logger_kernel, "El disp fuente no tiene procesos en espera.");
        return;
    }
    while(!list_is_empty(fuente->PIDs_esperando))
    {
        int* PID_a_transferir = malloc(sizeof(int)); // se libera al destruir el dispositivo (y con él, su cola de procesos en espera).
        *PID_a_transferir = *(int*)list_remove(fuente->PIDs_esperando, 0); // va sacando de adelante hacia atras (la cola se va acortando).
        list_add(destino->PIDs_esperando, PID_a_transferir); // los transfiere como copias independientes (solo copia el contenido). NO LIBERAR.
    }
}
/* Para testear:
	t_dispositivo_IO* impresora_1 = agregar_impresora_1();
	t_dispositivo_IO* impresora_2 = agregar_impresora_2();
	imprimir_dispositivo(impresora_1);
	imprimir_dispositivo(impresora_2);
	log_warning(logger_kernel, "TRANSFIRIENDO PROCESOS.");
	transferir_procesos_en_espera(impresora_1, impresora_2);
	imprimir_dispositivo(impresora_1);
	imprimir_dispositivo(impresora_2);
*/

t_dispositivo_IO* agregar_impresora_1()
{
	t_dispositivo_IO* impresora_ocupada = malloc(sizeof(t_dispositivo_IO));
	impresora_ocupada->ID = strdup("impresora");
	impresora_ocupada->fd_conexion = -20;
	impresora_ocupada->estado = OCUPADO;
	impresora_ocupada->PID_ejecutando = 78;
	impresora_ocupada->PIDs_esperando = list_create();

	int* primer_PID_esperando = malloc(sizeof(int));
	*primer_PID_esperando = 85;
	list_add(impresora_ocupada->PIDs_esperando, primer_PID_esperando);
	
	t_peticion_IO* peticion_85 = crear_peticion_IO("impresora", 8000, 85);

	pthread_mutex_lock(&mutex_peticiones_pendientes);
	list_add(peticiones_pendientes, peticion_85);
	pthread_mutex_unlock(&mutex_peticiones_pendientes);

	int* segundo_PID_esperando = malloc(sizeof(int));
	*segundo_PID_esperando = 92;
	list_add(impresora_ocupada->PIDs_esperando, segundo_PID_esperando);

	t_peticion_IO* peticion_92 = crear_peticion_IO("impresora", 8000, 92);

	pthread_mutex_lock(&mutex_peticiones_pendientes);
	list_add(peticiones_pendientes, peticion_92);
	pthread_mutex_unlock(&mutex_peticiones_pendientes);

	pthread_mutex_lock(&mutex_dispositivos_IO);
	list_add(dispositivos_IO, impresora_ocupada);
	pthread_mutex_unlock(&mutex_dispositivos_IO);

	return impresora_ocupada;
}

t_dispositivo_IO* agregar_impresora_2()
{
	t_dispositivo_IO* impresora_ocupada = malloc(sizeof(t_dispositivo_IO));
	impresora_ocupada->ID = strdup("impresora");
	impresora_ocupada->fd_conexion = 280;
	impresora_ocupada->estado = LIBRE;
	impresora_ocupada->PID_ejecutando = -1;
	impresora_ocupada->PIDs_esperando = list_create();

	int* primer_PID_esperando = malloc(sizeof(int));
	*primer_PID_esperando = 29;
	list_add(impresora_ocupada->PIDs_esperando, primer_PID_esperando);
	
	t_peticion_IO* peticion_29 = crear_peticion_IO("impresora", 8000, 29);

	pthread_mutex_lock(&mutex_peticiones_pendientes);
	list_add(peticiones_pendientes, peticion_29);
	pthread_mutex_unlock(&mutex_peticiones_pendientes);

	pthread_mutex_lock(&mutex_dispositivos_IO);
	list_add(dispositivos_IO, impresora_ocupada);
	pthread_mutex_unlock(&mutex_dispositivos_IO);

	return impresora_ocupada;
}

// -------------------------------------------------------------------------------------------------------------------------------------
// -------------------------------------- Funciones auxiliares para el manejo de peticiones de IO --------------------------------------
// -------------------------------------------------------------------------------------------------------------------------------------

t_peticion_IO* crear_peticion_IO(char* ID_disp, int tiempo, int pid)
{
	if(ID_disp == NULL)
	{
		log_error(logger_kernel, "No se pudo crear la peticion de IO (ID invalido).");
		return NULL;
	}
	t_peticion_IO* peticion = malloc(sizeof(t_peticion_IO)); // se libera al eliminar la peticion.
	peticion->ID_dispositivo = strdup(ID_disp); // se libera al eliminar la peticion (es independiente del ID recibido por parametro).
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

}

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
	log_debug(logger_kernel, "Peticiones pendientes:");
	list_iterate(peticiones_pendientes, imprimir_peticion_pendiente);
}

// Precondicion: la peticion existe y tiene un ID valido (peticion && peticion->ID_disp).
void imprimir_peticion_pendiente(void* ptr)
{
	t_peticion_IO* peticion = (t_peticion_IO*)ptr;
	log_debug(logger_kernel, "- peticion: %p", peticion);
	log_debug(logger_kernel, "- PID: %d", peticion->PID);
	log_debug(logger_kernel, "- ID disp: %s", peticion->ID_dispositivo);
	log_debug(logger_kernel, "- tiempo de uso: %d ms", peticion->tiempo_de_uso);
	log_debug(logger_kernel, "----------------------------");
}

void imprimir_peticion(t_peticion_IO* peticion)
{
	log_debug(logger_kernel, "- PID: %d", peticion->PID);
	log_debug(logger_kernel, "- ID disp: %s", peticion->ID_dispositivo);
	log_debug(logger_kernel, "- tiempo de uso: %d ms", peticion->tiempo_de_uso);
	log_debug(logger_kernel, "----------------------------");
}

t_peticion_IO* buscar_peticion_pendiente_por_PID(int pid)
{
	t_peticion_IO* peticion;
    for(int i=0; i < list_size(peticiones_pendientes)-1; i++) // ojo, no seria <= ?
    {
        peticion = (t_peticion_IO*)list_get(peticiones_pendientes, i);
        if(peticion != NULL && peticion->PID == pid)
            return peticion;
    }
    return NULL;
}

int atender_peticion_pendiente_por_PID(int pid)
{
	t_peticion_IO* peticion = buscar_peticion_pendiente_por_PID(pid); // devuelve una copia con list_get() (NO LIBERAR).
	if(peticion == NULL) 
		return -1; // se supone que todo proceso en espera tiene una peticion pendiente, pero por las dudas...

	pthread_mutex_lock(&mutex_peticiones_pendientes);
	list_remove_element(peticiones_pendientes, peticion);
	pthread_mutex_unlock(&mutex_peticiones_pendientes);

	pthread_mutex_lock(&mutex_peticiones_IO);
	list_add(peticiones_IO, peticion);
	pthread_mutex_unlock(&mutex_peticiones_IO);

	sem_post(&hay_peticion_IO);
	return 0;
}

// -------------------------------------------------------------------------------------------------------------------------------------
// -------------------------------------- Funciones auxiliares para el manejo de mensajes de IO ----------------------------------------
// -------------------------------------------------------------------------------------------------------------------------------------

t_mensaje_IO* crear_mensaje_IO(char* ID_disp, t_codigo_mensaje_IO cod_mensaje)
{
	if(ID_disp == NULL)
	{
		log_error(logger_kernel, "No se pudo crear el mensaje de IO (ID invalido).");
		return NULL;
	}
	t_mensaje_IO* mensaje = malloc(sizeof(t_mensaje_IO)); // se libera al destruir el mensaje.
    mensaje->ID_dispositivo = strdup(ID_disp); // se libera al destruir el mensaje (es independiente del ID recibido por parametro).
	mensaje->codigo_mensaje = cod_mensaje;
    return mensaje;
}

void destruir_mensaje_IO(void* ptr)
{
	if(!ptr) return;
	t_mensaje_IO* mensaje = (t_mensaje_IO*)ptr;
	if(mensaje->ID_dispositivo) free(mensaje->ID_dispositivo);
	free(mensaje);
}
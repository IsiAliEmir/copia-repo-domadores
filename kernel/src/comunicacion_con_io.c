#include "comunicacion_con_io.h"

t_list* dispositivos_io = NULL;

void* atender_conexiones_io(void* arg)
{
	log_trace(logger_kernel, "Inicio de comunicacion con IO.");
	int fd_escucha_io = iniciar_servidor(puerto_escucha_io, logger_kernel); // hace socket(), bind() y listen().
	if(fd_escucha_io == -1)
		return NULL;

	dispositivos_io = list_create(); // inicializo lista global (luego podria ser necesario sincronizar su acceso).

	for(int i=0; i<2; i++) // loop de escucha. Por ahora simulo dos conexiones en total, pero luego sera un while(true).
	{
		printf("DISPOSITIVO NUMERO %d\n", i+1);
		log_info(logger_kernel, "Esperando solicitudes de conexion...");
		int fd_conexion_io = esperar_cliente(fd_escucha_io, logger_kernel); // se queda en accept().
		if(fd_conexion_io == -1)
			break;

		int* fd_conexion_io_ptr = malloc(sizeof(int)); // se necesita para, y se libera dentro de, menejar_solicitudes_io().
		*fd_conexion_io_ptr = fd_conexion_io;

		pthread_t hilo_solicitudes_io; // hilo para manejar multiples solicitudes a un unico dispositivo de IO.

		int res_create = pthread_create(&hilo_solicitudes_io, NULL, manejar_solicitudes_io, fd_conexion_io_ptr);
		if(res_create != 0)
		{
			log_error(logger_kernel, "Error. No se pudo crear el hilo para manejar solicitudes de IO (%s).", strerror(res_create));
			pthread_exit(NULL);
		}
		int res_join = pthread_join(hilo_solicitudes_io, NULL); // TODO: deberia ser un detach!!!
		if(res_join != 0)
		{
			log_error(logger_kernel, "Error. No se pudo joinear el hilo para manejar solicitudes de IO (%s).", strerror(res_join));
			pthread_exit(NULL);
		}
	}
	log_info(logger_kernel, "Lista de dispositivos de IO registrados:");
	list_iterate(dispositivos_io, imprimir_dispositivo);
	list_destroy_and_destroy_elements(dispositivos_io, eliminar_dispositivo);

	cerrar_socket(fd_escucha_io);
	return NULL;
}

void* manejar_solicitudes_io (void* arg)
{
	int fd_conexion_io = *(int*)arg;
	free(arg);

	esperar_saludo(fd_conexion_io, logger_kernel);
	esperar_identificacion(fd_conexion_io);

	for(int i=0; i<2; i++) // loop de peticiones. Por ahora simulo dos peticiones por dispositivo, pero luego sera un while(true).
	{
		log_warning(logger_kernel, "Inicio de peticion a IO.");
		// esperar_aviso_inicio_de_io() // debe recibir (del planificador?) pid y tiempo a enviar (datos simples o un struct?).
		enviar_peticion_io(fd_conexion_io); // debe aceptar pid y tiempo como parametros (datos simples o un struct?).
		esperar_aviso_fin_de_io(fd_conexion_io);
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
	char* dispositivo = strdup(buffer); // hace malloc() y strcpy().
	if(dispositivo == 0)
	{
		log_error(logger_kernel, "Error. No se pudo copiar el ID del dispositivo de IO.");
		return;
	}
	log_info(logger_kernel, "Se registro el dispositivo '%s'.", dispositivo);
	list_add(dispositivos_io, dispositivo);
} 
// Nota: al hacer return, la referencia 'char* dispositivo' desaparece pero la memoria sigue reservada en el heap. Liberar al eliminar la lista!

void enviar_peticion_io(int fd_conexion_io)
{
	int pid = 5; // esto deberia llegar por parametro (dato simple o struct?).
	int tiempo = 5000000; // esto deberia llegar por parametro (dato simple o struct?).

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
		log_info(logger_kernel, "Fin de IO.");
		return;
	}
	else if(buffer_fin_de_io == 0)
	{
		log_info(logger_kernel, "Fin de IO.");
		return;
	}
}

void imprimir_dispositivo(void* dispositivo)
{
	log_info(logger_kernel, "- %s", (char*)dispositivo);
}

void eliminar_dispositivo(void* dispositivo)
{
    free(dispositivo);
}
#include <utils/cliente.h>
#include <utils/servidor.h>
#include <utils/structsHS.h>
#include "procesos.h" //tiene serializar_mensajes.h adentro
#include "planificador_largo_plazo.h"

#define MAX_BUFFER_SIZE 50
#define MAX_CONEXIONES 2

// -------------------------------------------------------
// Variables globales y prototipos de funciones (kernel_utils.h)
// -------------------------------------------------------

t_log* logger_kernel;
t_config* config_kernel;
t_list* dispositivos_io;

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

void crear_logger_kernel();
void crear_config_kernel();
void extraer_parametros_kernel();
void enviar_saludo(int, t_log*);
void esperar_saludo(int, t_log*);
void cerrar_socket(int);
// Funciones exclusivas de IO:
void* atender_conexiones_io(void*);
void* manejar_solicitudes_io (void*);
void esperar_identificacion(int);
void enviar_peticion_io(int);
void esperar_aviso_fin_de_io(int);
void imprimir_dispositivo(void*);
void eliminar_dispositivo(void*);

bool hs_client_to_module_valid(int, hs_code, hs_code, t_log*); //mejor void no?

// -------------------------------------------------------
// Programa principal (kernel_main.c)
// -------------------------------------------------------

int main(){
	crear_logger_kernel();
    crear_config_kernel();
    extraer_parametros_kernel();

	// -------------------------------------------------------
	// Conexion con Memoria. 
	// -------------------------------------------------------
	sem_init(&sem_nuevo_proceso_o_finalizado, 0, 0);

    procesos_existentes_en_sistema = list_create();
    cola_new = list_create();
	cola_new_bloqueados_por_memoria = list_create();
	cola_ready = list_create();

	log_trace(logger_kernel, "Inicio de conexion con Memoria.");
	int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_kernel);

	if(fd_conexion_memoria != -1){
        //log_info(logger_kernel, "Inicio de handshake.");
        hs_client_to_module_valid(fd_conexion_memoria, HSKERNEL, HSMEMORIA, logger_kernel);
		//no cerrar socket
		//close(fd_conexion_memoria);
    }
	else{
        log_error(logger_kernel, "Error al conectar con la memoria.");
		//se hace close del socket -1?
        //return;
    }

	struct_parametros_planificador_largo_plazo* parametros = malloc(sizeof(struct_parametros_planificador_largo_plazo));

	parametros->algoritmo = strdup(algoritmo_ingreso_a_ready);
	parametros->conexion = fd_conexion_memoria;
	parametros->logger = logger_kernel;

	//PARA TESTEAR EL PLANI: Creo un proceso y lo encolo en new como prueba
	t_pcb* procesito1 = crear_pcb("random", 15, logger_kernel);
	encolar_en_new(procesito1, logger_kernel);

	t_pcb* procesito2 = crear_pcb("random", 4, logger_kernel);
	encolar_en_new(procesito2, logger_kernel);

	t_pcb* procesito3 = crear_pcb("random", 5, logger_kernel);
	encolar_en_new(procesito3, logger_kernel);
	
	//(Descomentar si se desea probar el planificador de largo plazo)
	//iniciar_planificador_largo_plazo(logger_kernel, parametros);
	//NOTA: tiene un pthread_join adentro. Se queda ciclando... Con pthread_detach da seg fault al final

	free(parametros->algoritmo);
	free(parametros);

	//NOTA: Al no poder cerrar el socket de memoria porque el hilo nunca termina, si se quiere levantar nuevamente el modulo de memoria dara error (Address already in use)
	//Capaz por eso otra opcion era hacer una conexion cada vez que se necesite a memoria, y luego cerrar enseguida dicho socket. Kernel necesita a memoria cada vez que un proceso pase de NEW a READY,
	//y cada vez que pase de RUNNING a EXIT
	//SOLUCIONADO:
	//Se aniadio una linea a la funcion iniciar_servidor() en Servidor.c:
	//setsockopt(fd_escucha, SOL_SOCKET, SO_REUSEPORT, &(int){1}, sizeof(int));
	//Libera el socket

	// -------------------------------------------------------
	// Conexion con IO (como server)
	// -------------------------------------------------------
	
	pthread_t hilo_conexiones_io; // hilo para atender conexiones de multiples dispositivos de IO.

	int res_create_io = pthread_create(&hilo_conexiones_io, NULL, atender_conexiones_io, NULL);
	if(res_create_io != 0)
		log_error(logger_kernel, "Error. No se pudo crear el hilo para atender conexiones de IO (%s).", strerror(res_create_io));

	int res_join_io = pthread_join(hilo_conexiones_io, NULL); // habria que joinearlo al final del programa para que no bloquee a CPU.
	if(res_join_io != 0)
		log_error(logger_kernel, "Error. No se pudo joinear el hilo para atender conexiones de IO (%s).", strerror(res_join_io));

	// -------------------------------------------------------
	// Conexion con CPU (Dispatch) (como server)
	// -------------------------------------------------------

	log_trace(logger_kernel, "Inicio de conexion con CPU (Dispatch).");
	int fd_escucha_cpu_dispatch = iniciar_servidor(puerto_escucha_dispatch, logger_kernel);
	int fd_conexion_cpu_dispatch = -1;
	
	if(fd_escucha_cpu_dispatch != -1)
	{
		log_info(logger_kernel, "Esperando solicitudes de conexion...");
		fd_conexion_cpu_dispatch = esperar_cliente(fd_escucha_cpu_dispatch, logger_kernel);
	}
	if(fd_conexion_cpu_dispatch != -1)
    {
        log_info(logger_kernel, "Inicio de handshake.");
        esperar_saludo(fd_conexion_cpu_dispatch, logger_kernel);
		close(fd_conexion_cpu_dispatch);
		close(fd_escucha_cpu_dispatch);
    }

	// -------------------------------------------------------
	// Conexion con CPU (Interrupt) (como server)
	// -------------------------------------------------------

	log_trace(logger_kernel, "Inicio de conexion con CPU (Interrupt).");
	int fd_escucha_cpu_interrupt = iniciar_servidor(puerto_escucha_interrupt, logger_kernel);
	int fd_conexion_cpu_interrupt = -1;
	
	if(fd_escucha_cpu_interrupt != -1)
	{
		log_info(logger_kernel, "Esperando solicitudes de conexion...");
		fd_conexion_cpu_interrupt = esperar_cliente(fd_escucha_cpu_interrupt, logger_kernel);
	}
	if(fd_conexion_cpu_interrupt != -1)
    {
        log_info(logger_kernel, "Inicio de handshake.");
        esperar_saludo(fd_conexion_cpu_interrupt, logger_kernel);
		close(fd_conexion_cpu_interrupt);
		close(fd_escucha_cpu_interrupt);
    }

	log_info(logger_kernel, "Fin del programa.");
	log_destroy(logger_kernel);
	config_destroy(config_kernel);
	return EXIT_SUCCESS;
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (kernel_utils.c)
// -------------------------------------------------------

void crear_logger_kernel()
{
    if((logger_kernel = log_create("kernel.log", "KERNEL", true, LOG_LEVEL_TRACE)) == NULL)
    {
        printf("Error. No se pudo crear el logger.");
        exit(EXIT_FAILURE);
    }
}

void crear_config_kernel()
{
    if((config_kernel = config_create("./kernel.config")) == NULL) // ejecutar desde /src.
    {
        log_error(logger_kernel, "Error. No se pudo crear el config.");
        log_destroy(logger_kernel);
        exit(EXIT_FAILURE);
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

void enviar_saludo(int fd_conexion, t_log* logger) // se puede dejar en /utils/cliente.c y /utils/cliente.h
{
    int buffer = HANDSHAKE;
	int resultado;
	if(send(fd_conexion, &buffer, sizeof(int), 0) == -1)
    {
        log_error(logger, "Error. No se pudo enviar el saludo (%s).", strerror(errno));
        return;
    }
    log_info(logger, "Esperando respuesta del servidor...");
	if(recv(fd_conexion, &resultado, sizeof(int), MSG_WAITALL) == -1)
    {
        log_error(logger, "Error. No se pudo recibir la respuesta (%s).", strerror(errno));
        return;
    }
	if(resultado == 1)
		log_info(logger, "Handshake exitoso.");
	else
		log_error(logger, "Error. Lo recibido y lo enviado no coinciden.");
}

void esperar_saludo(int fd_conexion, t_log* logger) // se puede dejar en /utils/servidor.c y /utils/servidor.h
{
	int buffer;
	int resultado; // OK es 1, error es 0.
	log_info(logger, "Esperando saludo del cliente...");
	if(recv(fd_conexion, &buffer, sizeof(int), MSG_WAITALL) == -1)
    {
        log_error(logger, "Error. No se pudo recibir el saludo (%s).", strerror(errno));
        return;
    }
	resultado = (buffer == HANDSHAKE) ? 1 : 0;
	if(send(fd_conexion, &resultado, sizeof(int), 0) == -1)
	{
        log_error(logger, "Error. No se pudo enviar la respuesta (%s).", strerror(errno));
        return;
    }
	log_info(logger, "Handshake exitoso.");
}

void cerrar_socket(int fd_socket)
{
	if(fd_socket != -1)
		if(close(fd_socket) == -1)
			log_error(logger_kernel, "Error. No se pudo cerrar el socket (%s).", strerror(errno));
}

bool hs_client_to_module_valid(int socket_server, hs_code hs_module_origin, hs_code hs_module_expected, t_log *logger){
    int HS_Recv_A = -1;
    int HS_Send_A = -1;
    int HS_Origin = hs_module_origin;
    int HS_Expected = hs_module_expected;

    // Mando quien soy
    send(socket_server, &HS_Origin, sizeof(int), 0);

    // Recibo quien es el otro
    recv(socket_server, &HS_Recv_A, sizeof(int), MSG_WAITALL);

    // Chequeo si es el modulo que espero
    if (HS_Recv_A == HS_Expected){
        log_info(logger, "Handshake valido - Conexion aceptada");
        HS_Send_A = HSOK;
    }
    else{
        log_warning(logger, "Handshake invalido - Conexion rechazada");
        HS_Send_A = HSFAIL;
    }
    
    // Mando estado del handshake. Confirmacion o no de la conexion.
    send(socket_server, &HS_Send_A, sizeof(int), 0);

    return (HS_Send_A == HSOK);
}

void* atender_conexiones_io(void* arg)
{
	log_trace(logger_kernel, "Inicio de comunicacion con IO.");
	int fd_escucha_io = iniciar_servidor(puerto_escucha_io, logger_kernel); // hace socket(), bind() y listen().
	if(fd_escucha_io == -1)
		return NULL;

	dispositivos_io = list_create(); // inicializo lista global (luego podria ser necesario sincronizar su acceso).

	for(int i=0; i<MAX_CONEXIONES; i++) // loop de escucha. Por ahora simulo dos conexiones en total, pero luego sera un while(true).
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
	log_info(logger_kernel, "Fin de IO."); // TODO: tratar casos FIN_DE_IO / DESCONEXION.
}

void imprimir_dispositivo(void* dispositivo)
{
	log_info(logger_kernel, "- %s", (char*)dispositivo);
}

void eliminar_dispositivo(void* dispositivo)
{
    free(dispositivo);
}
#include <utils/structsHS.h>
#include "utils_kernel.h"
#include "comunicacion_con_io.h"
#include "planificador_largo_plazo.h"
#include "procesos.h" //tiene serializar_mensajes.h adentro

bool hs_client_to_module_valid(int, hs_code, hs_code, t_log*); //mejor void no?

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

	// -------------------------------------------------------
	// Fin del programa (cerrar hilos y liberar recursos)
	// -------------------------------------------------------
	
	log_info(logger_kernel, "Fin del programa.");

	int res_join_io = pthread_join(hilo_conexiones_io, NULL);
	if(res_join_io != 0)
		log_error(logger_kernel, "Error. No se pudo joinear el hilo (%s).", strerror(res_join_io));

	log_destroy(logger_kernel);
	config_destroy(config_kernel);
	return EXIT_SUCCESS;
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares
// -------------------------------------------------------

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
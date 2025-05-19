#include "utils_kernel.h"
#include "comunicacion_con_io.h"
#include "planificador_largo_plazo.h"
#include "procesos.h" //tiene serializar_mensajes.h adentro

int main(){

	iniciar_programa();

	// -------------------------------------------------------
	// Conexion con Memoria. 
	// -------------------------------------------------------

	sem_init(&sem_nuevo_proceso_o_finalizado, 0, 0);

    procesos_existentes_en_sistema = list_create();
    cola_new = list_create();
	cola_new_bloqueados_por_memoria = list_create();
	cola_ready = list_create();

	log_trace(logger_kernel, "Inicio de comunicacion con Memoria.");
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
	t_pcb* procesito1 = crear_pcb("Instrucciones", 15, logger_kernel);
	encolar_en_new(procesito1, logger_kernel);
	//En el caso del primer proceso el nombre del Archivo vendra del segundo parametro de consola
	//El resto de los nombres de los demas procesos es el segundo parametro de la syscall INIT_PROC

	//t_pcb* procesito2 = crear_pcb("NOMBRE_PROCESO2", 4, logger_kernel);
	//encolar_en_new(procesito2, logger_kernel);

	//t_pcb* procesito3 = crear_pcb("NOMBRE_PROCESO3", 5, logger_kernel);
	//encolar_en_new(procesito3, logger_kernel);
	
	//(Descomentar si se desea probar el planificador de largo plazo)
	iniciar_planificador_largo_plazo(logger_kernel, parametros);
	//NOTA: tiene un pthread_join adentro. Se queda ciclando...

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

	int res_create_io = pthread_create(&hilo_conexiones_io, NULL, atender_conexiones_io, NULL);
	if(res_create_io != 0)
		log_error(logger_kernel, "Error. No se pudo crear el hilo para atender conexiones de IO (%s).", strerror(res_create_io));

	// -------------------------------------------------------
	// Conexion con CPU (Dispatch) (como server)
	// -------------------------------------------------------

	log_trace(logger_kernel, "Inicio de comunicacion con CPU (Dispatch).");
	int fd_escucha_cpu_dispatch = iniciar_servidor(puerto_escucha_dispatch, logger_kernel);
	int fd_conexion_cpu_dispatch = -1;
	
	if(fd_escucha_cpu_dispatch != -1)
	{
		log_info(logger_kernel, "Esperando solicitudes de conexion...");
		fd_conexion_cpu_dispatch = esperar_cliente(fd_escucha_cpu_dispatch, logger_kernel);
	}
	if(fd_conexion_cpu_dispatch != -1)
    {
        esperar_saludo(fd_conexion_cpu_dispatch, logger_kernel);
		close(fd_conexion_cpu_dispatch);
		close(fd_escucha_cpu_dispatch);
    }

	// -------------------------------------------------------
	// Conexion con CPU (Interrupt) (como server)
	// -------------------------------------------------------

	log_trace(logger_kernel, "Inicio de comunicacion con CPU (Interrupt).");
	int fd_escucha_cpu_interrupt = iniciar_servidor(puerto_escucha_interrupt, logger_kernel);
	int fd_conexion_cpu_interrupt = -1;
	
	if(fd_escucha_cpu_interrupt != -1)
	{
		log_info(logger_kernel, "Esperando solicitudes de conexion...");
		fd_conexion_cpu_interrupt = esperar_cliente(fd_escucha_cpu_interrupt, logger_kernel);
	}
	if(fd_conexion_cpu_interrupt != -1)
    {
        esperar_saludo(fd_conexion_cpu_interrupt, logger_kernel);
		close(fd_conexion_cpu_interrupt);
		close(fd_escucha_cpu_interrupt);
    }

	finalizar_programa();
}
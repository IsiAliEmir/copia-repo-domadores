#include "utils_kernel.h"
#include "comunicacion_con_io.h"
#include "planificador_largo_plazo.h"
#include "planificador_corto_plazo.h"
#include "procesos.h" //tiene serializar_mensajes.h adentro
#include <utils/structs_hs.h>
#include "comunicacion_con_cpu.h"

int server_kernel_dispatch = -1;
int server_kernel_interrupt = -1;

int socket_una_cpu = -1;

pthread_t thr_server_kernel_dispatch;
pthread_t thr_cpu_dispatch;

pthread_t thr_server_kernel_interrupt;
pthread_t thr_cpu_interrupt;

void* comenzar_servidor_kernel_dispatch();
void* atender_dispatch_cpu(void*);
void* comenzar_servidor_kernel_interrupt();
void* atender_interrupt_cpu();

int main(){

	iniciar_programa();
	// -------------------------------------------------------
	// Conexion con IO (como server)
	// -------------------------------------------------------

	int res_create_io = pthread_create(&hilo_conexiones_io, NULL, atender_conexiones_io, NULL);
	if(res_create_io != 0)
		log_error(logger_kernel, "Error. No se pudo crear el hilo para atender conexiones de IO (%s).", strerror(res_create_io));

	// -------------------------------------------------------
	// Conexion con CPU (Dispatch) (como server)
	// -------------------------------------------------------

	pthread_create(&thr_server_kernel_dispatch, 0, comenzar_servidor_kernel_dispatch, NULL);

	// -------------------------------------------------------
	// Conexion con CPU (Interrupt) (como server)
	// -------------------------------------------------------
	pthread_create(&thr_server_kernel_interrupt, 0, comenzar_servidor_kernel_interrupt, NULL);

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
    }

	// -------------------------------------------------------
	// Inicio de Planificadores
	// -------------------------------------------------------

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
	//iniciar_planificador_largo_plazo(logger_kernel, parametros);
	presionar_enter(logger_kernel);
    log_info(logger_kernel, "Inicio de planificador de largo plazo");
    pthread_create(&thr_largo_plazo, 0, ejecutar_planificador_largo_plazo, (void*)parametros);

	log_debug(logger_kernel, "Conecte la CPU y presione ENTER para enviarle el proceso\n");
	getchar();
	enviar_proceso_a_cpu(procesito1, socket_una_cpu);
	log_debug(logger_kernel, "Proceso enviado a CPU\n");

    pthread_join(thr_largo_plazo, NULL);
	//pthread_detach(thr_largo_plazo);

	free(parametros->algoritmo);
	free(parametros);

	//NOTA: Al no poder cerrar el socket de memoria porque el hilo nunca termina, si se quiere levantar nuevamente el modulo de memoria dara error (Address already in use)
	//Capaz por eso otra opcion era hacer una conexion cada vez que se necesite a memoria, y luego cerrar enseguida dicho socket. Kernel necesita a memoria cada vez que un proceso pase de NEW a READY,
	//y cada vez que pase de RUNNING a EXIT
	//SOLUCIONADO:
	//Se aniadio una linea a la funcion iniciar_servidor() en Servidor.c:
	//setsockopt(fd_escucha, SOL_SOCKET, SO_REUSEPORT, &(int){1}, sizeof(int));
	//Libera el socket

	finalizar_programa();
}

void* comenzar_servidor_kernel_dispatch(){

	log_trace(logger_kernel, "Inicio de comunicacion con CPU para Dispatch.");

    server_kernel_dispatch = iniciar_servidor(puerto_escucha_dispatch, logger_kernel); 
    if (server_kernel_dispatch == -1){
        pthread_exit(0); //funcionamiento ?
    }

	lista_cpus = list_create();

	//Como pueden haber muchas CPUs, hago While.
    while(1){
		log_info(logger_kernel, "Esperando solicitudes de dispatch de CPUs...");
		t_client_connection *connection_info_dispatch = NULL;
		connection_info_dispatch = malloc(sizeof(t_client_connection));
        connection_info_dispatch->socket = esperar_cliente(server_kernel_dispatch, logger_kernel);
		socket_una_cpu = connection_info_dispatch->socket;

        if (connection_info_dispatch->socket != -1){
            //Handshake. Soy Servidor y me dice quien es el cliente.
            connection_info_dispatch->HS_module = hs_server_to_module_get_type(connection_info_dispatch->socket, HSKERNEL, logger_kernel);
			
			t_package* paquete_id_cpu = recibir_paquete(connection_info_dispatch->socket);
			t_list* lista_id_cpu = deserealizar_paquete(paquete_id_cpu);

			t_cpu_conexion* cpu = malloc(sizeof(t_cpu_conexion));
			char* id_temp_cpu = ((char*)list_get(lista_id_cpu, 0));
			cpu->id = strdup(id_temp_cpu);
			cpu->socket = connection_info_dispatch->socket;
			cpu->estado = DISPONIBLE;

			list_add(lista_cpus, cpu);
			log_info(logger_kernel, "Se conecto una CPU llamada %s en el socket %d.",cpu->id, cpu->socket);

			eliminar_paquete(paquete_id_cpu);
			//destroy_list(lista_id_cpu)


			if(connection_info_dispatch->HS_module == HSCPU){
            //Por cada CPU, utilizo un hilo para mantener la conexion en paralelo
            pthread_create(&thr_cpu_dispatch, 0, atender_dispatch_cpu, (void*)connection_info_dispatch);
			} else{
				free(connection_info_dispatch);
			}
        }
        else{
            free(connection_info_dispatch);
        }
    }
    
    pthread_exit(0); //funcionamiento ?
}

void* atender_dispatch_cpu(void* connection_info){
	log_info(logger_kernel, "Se conecto una CPU por puerto DISPATCH.");
	return NULL;
}

void* comenzar_servidor_kernel_interrupt(){

	log_trace(logger_kernel, "Inicio de comunicacion con CPU para Interrupciones.");

    server_kernel_interrupt = iniciar_servidor(puerto_escucha_interrupt, logger_kernel); 
    if (server_kernel_interrupt == -1){
        pthread_exit(0); //funcionamiento ?
    }

	//Como pueden haber muchas CPUs, hago While.
    while(1){
		log_info(logger_kernel, "Esperando solicitudes de interrupcion de CPUs...");
		t_client_connection *connection_info_interrupt = NULL;
		connection_info_interrupt = malloc(sizeof(t_client_connection));
        connection_info_interrupt->socket = esperar_cliente(server_kernel_interrupt, logger_kernel);

        if (connection_info_interrupt->socket != -1){
            //Handshake. Soy Servidor y me dice quien es el cliente.
            connection_info_interrupt->HS_module = hs_server_to_module_get_type(connection_info_interrupt->socket, HSKERNEL, logger_kernel);

			if(connection_info_interrupt->HS_module == HSCPUINTERRUPTION){
            //Por cada CPU, utilizo un hilo para mantener la conexion en paralelo
            pthread_create(&thr_cpu_interrupt, 0, atender_interrupt_cpu, (void*)connection_info_interrupt);
			} else{
				free(connection_info_interrupt);
			}
        }
        else{
            free(connection_info_interrupt);
        }
    }
    
    pthread_exit(0); //funcionamiento ?
}

void* atender_interrupt_cpu(){
	log_info(logger_kernel, "Se conecto una CPU por puerto Interrupt.");
	return NULL;
}
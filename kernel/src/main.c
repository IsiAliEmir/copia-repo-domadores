#include <utils/structs_hs.h>
#include "utils_kernel.h"
#include "procesos.h" //tiene serializar_mensajes.h adentro
#include "planificador_largo_plazo.h"
#include "planificador_corto_plazo.h"
#include "planificador_mediano_plazo.h"
#include "comunicacion_con_cpu.h"
#include "comunicacion_con_io.h"

int server_kernel_dispatch = -1;
int server_kernel_interrupt = -1;

pthread_t thr_server_kernel_dispatch;
pthread_t thr_cpu_dispatch;

pthread_t thr_server_kernel_interrupt;
pthread_t thr_cpu_interrupt;

pthread_t thr_largo_plazo;
pthread_t thr_mediano_plazo;
pthread_t thr_corto_plazo;

void* comenzar_servidor_kernel_dispatch();
//void* atender_dispatch_cpu(void*);
void* comenzar_servidor_kernel_interrupt();
void* atender_interrupt_cpu();
void detach_hilo_ejecucion(void*);

int main(int argc, char* argv[])
{
	iniciar_programa();

	char* nombre_pseudocodigo_inicial = argv[1]; //strdup
	char* tamanio_pseudocodigo_inicial_string = argv[2];
	int tamanio_pseudocodigo_inicial = atoi(tamanio_pseudocodigo_inicial_string);

	log_trace(logger_kernel, "Inicio de comunicacion con dispositivos de IO.");
	if(iniciar_comunicacion_IO() != 0)
	{
		log_error(logger_kernel, "No se pudo iniciar la comunicacion con dispositivos de IO.");
		// manejar el error para que no siga con la ejecucion normal del planificador?
	}
	if((lanzar_manejador_mensajes_IO()) != 0)
    {
        log_error(logger_kernel, "No se pudo lanzar el hilo manejador de mensajes de IO.");
        // manejar el error para que no siga con la ejecucion normal del planificador?
    }

	pthread_create(&thr_server_kernel_dispatch, 0, comenzar_servidor_kernel_dispatch, NULL);
	pthread_create(&thr_server_kernel_interrupt, 0, comenzar_servidor_kernel_interrupt, NULL);

	// -------------------------------------------------------
	// Inicio de Planificadores
	// -------------------------------------------------------

	sem_init(&sem_nuevo_proceso_o_finalizado, 0, 0);
	sem_init(&sem_nuevo_proceso_en_ready, 0, 0);
	sem_init(&sem_nuevo_proceso_bloqueado, 0, 0);
	sem_init(&sem_cpu_disponible, 0, 0);

    cola_new = list_create();
	cola_ready = list_create();
	cola_susp_ready = list_create();
	cola_blocked = list_create();
	cola_susp_blocked = list_create();
    procesos_existentes_en_sistema = list_create();

	lista_hilos_ejecucion = list_create();

	struct_parametros_planificador_largo_plazo* p_largo_parametros = malloc(sizeof(struct_parametros_planificador_largo_plazo));
	p_largo_parametros->algoritmo = strdup(algoritmo_ingreso_a_ready);
	p_largo_parametros->logger = logger_kernel;

	char* p_mediano_parametro = strdup(algoritmo_ingreso_a_ready); // por ahora, creo que es lo unico que necesita.

	struct_parametros_planificador_corto_plazo* p_corto_parametros = malloc(sizeof(struct_parametros_planificador_corto_plazo));
	p_corto_parametros->algoritmo = strdup(algoritmo_corto_plazo);
	p_corto_parametros->logger = logger_kernel;

	//Primer proceso se crea con el 2do y 3er parametro de consola
	crear_pcb(nombre_pseudocodigo_inicial, tamanio_pseudocodigo_inicial, logger_kernel);
	//crear_pcb("procesoSecreto", 5, logger_kernel);
	//crear_pcb_desde_susp_ready("procesoSusp1", 512, logger_kernel);
	//crear_pcb_desde_susp_ready("procesoSusp2", 512, logger_kernel);
	//El resto de los demas procesos se crean a partir de este proceso, a traves de las instruciones privilegiadas syscall INIT_PROC

	presionar_enter(logger_kernel);

	// iniciar_planificadores()
		log_trace(logger_kernel, "Inicio de planificador de largo plazo.");
		pthread_create(&thr_largo_plazo, 0, ejecutar_planificador_largo_plazo, (void*)p_largo_parametros);

		log_trace(logger_kernel, "Inicio de planificador de mediano plazo.");
		inicializar_variables_globales_mediano_plazo();
		pthread_create(&thr_mediano_plazo, 0, ejecutar_planificador_mediano_plazo, (void*)p_mediano_parametro);

		log_trace(logger_kernel, "Inicio de planificador de corto plazo.");
		pthread_create(&thr_corto_plazo, 0, ejecutar_planificador_corto_plazo, (void*)p_corto_parametros);

	// finalizar_planificadores()
		pthread_join(thr_largo_plazo, NULL);
		pthread_join(thr_mediano_plazo, NULL);
		destruir_variables_globales_mediano_plazo();
		list_iterate(lista_hilos_ejecucion, detach_hilo_ejecucion);
		pthread_join(thr_corto_plazo, NULL);

		free(p_corto_parametros->algoritmo);
		free(p_corto_parametros);
		free(p_mediano_parametro);
		free(p_largo_parametros->algoritmo);
		free(p_largo_parametros);

	finalizar_comunicacion_IO(); // manejar valor de retorno.
	finalizar_programa();
}

void* comenzar_servidor_kernel_dispatch(){

	log_trace(logger_kernel, "Inicio de comunicacion con CPU para Dispatch.");

    server_kernel_dispatch = iniciar_servidor(puerto_escucha_dispatch, logger_kernel); 
    if (server_kernel_dispatch == -1){
        pthread_exit(0);
    }

	lista_cpus = list_create();

	//Como puede haber muchas CPUs, hago While.
    while(1){
		log_info(logger_kernel, "Esperando solicitudes de dispatch de CPUs...");
		t_client_connection* connection_info_dispatch = NULL;
		connection_info_dispatch = malloc(sizeof(t_client_connection));
        connection_info_dispatch->socket = esperar_cliente(server_kernel_dispatch, logger_kernel);

        if (connection_info_dispatch->socket != -1){
            //Handshake. Soy Servidor y me dice quien es el cliente.
            connection_info_dispatch->HS_module = hs_server_to_module_get_type(connection_info_dispatch->socket, HSKERNEL, logger_kernel);
			
			/*--- Logica para ir almacenando cada cpu conectada a Kernel (Dispatch) ---*/
			t_package* paquete_id_cpu = recibir_paquete(connection_info_dispatch->socket);
			t_list* lista_id_cpu = deserealizar_paquete(paquete_id_cpu);

			t_cpu_conexion* cpu = malloc(sizeof(t_cpu_conexion));
			char* id_temp_cpu = ((char*)list_get(lista_id_cpu, 0));
			cpu->id = strdup(id_temp_cpu);
			cpu->socket = connection_info_dispatch->socket;

			pthread_mutex_lock(&mutex_cpu_disponible);
			list_add(lista_cpus, cpu);
			pthread_mutex_unlock(&mutex_cpu_disponible);

			sem_post(&sem_cpu_disponible);
			log_info(logger_kernel, "Se conecto una CPU llamada %s en el socket %d por puerto DISPATCH.",cpu->id, cpu->socket);

			eliminar_paquete(paquete_id_cpu);
			//destroy_list(lista_id_cpu)

			//Check reservas
			//Puedo quitar el struct t_client_connection* connection_info_dispatch.


			/*//Old
			if(connection_info_dispatch->HS_module == HSCPU){
            //Por cada CPU, utilizo un hilo para mantener la conexion en paralelo
            pthread_create(&thr_cpu_dispatch, 0, atender_dispatch_cpu, (void*)connection_info_dispatch);
			} else{
				free(connection_info_dispatch);
			}
			*/
        }
        else{
            free(connection_info_dispatch);
        }
    }
    pthread_exit(0);
}

/*//Old
void* atender_dispatch_cpu(void* connection_info){
	log_info(logger_kernel, "Se conecto una CPU por puerto DISPATCH.");
	return NULL;
}
*/

void* comenzar_servidor_kernel_interrupt(){

	log_trace(logger_kernel, "Inicio de comunicacion con CPU para Interrupciones.");

    server_kernel_interrupt = iniciar_servidor(puerto_escucha_interrupt, logger_kernel); 
    if (server_kernel_interrupt == -1){
        pthread_exit(0); //funcionamiento ?
    }

	//Como puede haber muchas CPUs, hago While.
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
    pthread_exit(0);
}

void* atender_interrupt_cpu(){
	log_info(logger_kernel, "Se conecto una CPU por puerto Interrupt.");
	return NULL;
}

/*
pthread_create(&thr_ejecucion_por_cpu, 0, ejecutar_proceso, (void*)parametros_ejecutar_proceso);

//Se guarda una copia del pthread_t (por valor) en el heap y se castea a void*:
pthread_t* hilo_ptr = malloc(sizeof(pthread_t));
*hilo_ptr = thr_ejecucion_por_cpu;
list_add(lista_hilos_ejecucion, hilo_ptr);
*/
void detach_hilo_ejecucion(void* elemento){
    pthread_t* hilo = (pthread_t*)elemento;
    pthread_detach(*hilo);
    //free(hilo);
}
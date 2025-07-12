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

pthread_t thr_server_kernel_interrupt;
pthread_t thr_interrupciones;

pthread_t thr_largo_plazo;
//pthread_t thr_mediano_plazo;
pthread_t thr_corto_plazo;

void* comenzar_servidor_kernel_dispatch();
t_cpu_conexion_interrupt* encontrar_cpu_por_nombre(char* nombre_buscado);
void* comenzar_servidor_kernel_interrupt();
t_cpu_conexion* encontrar_cpu_por_pid(int);
void enviar_interrupcion(int, int);
void* manejar_interrupciones_por_srt();
void detach_hilo_ejecucion(void*);

int main(int argc, char* argv[])
{
	iniciar_programa();

	char* nombre_pseudocodigo_inicial = argv[1]; //strdup
	char* tamanio_pseudocodigo_inicial_string = argv[2];
	int tamanio_pseudocodigo_inicial = atoi(tamanio_pseudocodigo_inicial_string);

	log_trace(logger_kernel, "Iniciando comunicacion con dispositivos de IO.");
	if(iniciar_comunicacion_IO() != 0)
	{
		log_error(logger_kernel, "No se pudo iniciar la comunicacion con dispositivos de IO.");
		exit(EXIT_FAILURE);
	}

	pthread_create(&thr_server_kernel_dispatch, 0, comenzar_servidor_kernel_dispatch, NULL);
	pthread_create(&thr_server_kernel_interrupt, 0, comenzar_servidor_kernel_interrupt, NULL);
	pthread_create(&thr_interrupciones, 0, manejar_interrupciones_por_srt, NULL); //if(strcmp(algoritmo_corto_plazo, "SRT") == 0){}

	// -------------------------------------------------------
	// Inicio de Planificadores
	// -------------------------------------------------------

	sem_init(&sem_nuevo_proceso_o_finalizado, 0, 0);
	sem_init(&sem_nuevo_proceso_en_ready, 0, 0);
	sem_init(&sem_nuevo_proceso_bloqueado, 0, 0);
	sem_init(&sem_cpu_disponible, 0, 0);
	if(strcmp(algoritmo_corto_plazo, "SRT") == 0){ sem_init(&sem_check_srt, 0, 0); }

    cola_new = list_create();
	cola_susp_ready = list_create();
	cola_ready = list_create();
	cola_blocked = list_create();
	cola_susp_blocked = list_create();
	cola_exec = list_create();
    procesos_existentes_en_sistema = list_create();

	lista_hilos_ejecucion = list_create();

	struct_parametros_planificador_largo_plazo* p_largo_parametros = malloc(sizeof(struct_parametros_planificador_largo_plazo));
	p_largo_parametros->algoritmo = strdup(algoritmo_ingreso_a_ready);
	p_largo_parametros->logger = logger_kernel;

	char* algoritmo_mediano_plazo = strdup(algoritmo_ingreso_a_ready); // por ahora, creo que es lo unico que necesita.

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
		log_trace(logger_kernel, "Iniciando planificador de largo plazo.");
		pthread_create(&thr_largo_plazo, 0, ejecutar_planificador_largo_plazo, (void*)p_largo_parametros);

		log_trace(logger_kernel, "Iniciando planificador de mediano plazo.");
		if(iniciar_planificador_mediano_plazo(algoritmo_mediano_plazo))
		{
			log_error(logger_kernel, "No se pudo iniciar el planificador de mediano plazo.");
			exit(EXIT_FAILURE);
		}
		log_trace(logger_kernel, "Iniciando planificador de corto plazo.");
		pthread_create(&thr_corto_plazo, 0, ejecutar_planificador_corto_plazo, (void*)p_corto_parametros);

	// finalizar_planificadores()
		pthread_join(thr_largo_plazo, NULL);
		if(finalizar_planificador_mediano_plazo())
		{
			log_error(logger_kernel, "No se pudo finalizar correctamente el planificador de mediano plazo.");
			exit(EXIT_FAILURE);
		}
		list_iterate(lista_hilos_ejecucion, detach_hilo_ejecucion);
		pthread_join(thr_corto_plazo, NULL);
		pthread_join(thr_interrupciones, NULL);

		free(p_corto_parametros->algoritmo);
		free(p_corto_parametros);
		free(algoritmo_mediano_plazo);
		free(p_largo_parametros->algoritmo);
		free(p_largo_parametros);
		//tab

	finalizar_comunicacion_IO(); // manejar valor de retorno.
	finalizar_programa();
}

void* comenzar_servidor_kernel_dispatch(){

	log_trace(logger_kernel, "Iniciando comunicacion con CPU para Dispatch.");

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
			t_package* paquete_id_cpu_dispatch = recibir_paquete(connection_info_dispatch->socket);
			t_list* lista_id_cpu = deserealizar_paquete(paquete_id_cpu_dispatch);
			char* id_temp_cpu = ((char*)list_get(lista_id_cpu, 0));

			t_cpu_conexion* cpu = malloc(sizeof(t_cpu_conexion));
			cpu->id = strdup(id_temp_cpu);
			cpu->socket = connection_info_dispatch->socket; //socket que corresponde a dispatch
			cpu->pid_proceso_ejecutando = -1;

			pthread_mutex_lock(&mutex_cpu_disponible);
			list_add(lista_cpus, cpu);
			pthread_mutex_unlock(&mutex_cpu_disponible);

			sem_post(&sem_cpu_disponible);
			log_info(logger_kernel, "Se conecto una CPU llamada %s en el socket %d por puerto DISPATCH.", cpu->id, cpu->socket);

			eliminar_paquete(paquete_id_cpu_dispatch);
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

//Funcion para buscar cpus en sistema por nombre
t_cpu_conexion_interrupt* encontrar_cpu_por_nombre(char* nombre_buscado){
    t_cpu_conexion_interrupt* cpu_buscado = NULL;
    for (int i = 0; i < list_size(lista_cpus_interrupt); i++){
        cpu_buscado = (t_cpu_conexion_interrupt*)list_get(lista_cpus_interrupt, i);
        if(cpu_buscado != NULL && strcmp(cpu_buscado->id, nombre_buscado) == 0){
            return cpu_buscado;
        }
    }
    return NULL;
}


void* comenzar_servidor_kernel_interrupt(){
 
	log_trace(logger_kernel, "Iniciando comunicacion con CPU para Interrupciones.");

    server_kernel_interrupt = iniciar_servidor(puerto_escucha_interrupt, logger_kernel); 
    if (server_kernel_interrupt == -1){
        pthread_exit(0); //funcionamiento ?
    }

	lista_cpus_interrupt = list_create();

	//Como puede haber muchas CPUs, hago While.
    while(1){
		log_info(logger_kernel, "Esperando solicitudes de interrupcion de CPUs...");
		t_client_connection *connection_info_interrupt = NULL;
		connection_info_interrupt = malloc(sizeof(t_client_connection));
        connection_info_interrupt->socket = esperar_cliente(server_kernel_interrupt, logger_kernel);

        if (connection_info_interrupt->socket != -1){
            //Handshake. Soy Servidor y me dice quien es el cliente.
            connection_info_interrupt->HS_module = hs_server_to_module_get_type(connection_info_interrupt->socket, HSKERNEL, logger_kernel);
			/*--- Logica para guardar el socket de interrupt para cada cpu conectada ---*/

			t_package* paquete_id_cpu_interrupt = recibir_paquete(connection_info_interrupt->socket);
			t_list* lista_id_cpu = deserealizar_paquete(paquete_id_cpu_interrupt);
			char* id_temp_cpu = ((char*)list_get(lista_id_cpu, 0));

			t_cpu_conexion_interrupt* cpu_interrupt = malloc(sizeof(t_cpu_conexion_interrupt));
			cpu_interrupt->id = strdup(id_temp_cpu);
			cpu_interrupt->socket_interrupt = connection_info_interrupt->socket;

			pthread_mutex_lock(&mutex_cpus_interrupt);
			list_add(lista_cpus_interrupt, cpu_interrupt);
			pthread_mutex_unlock(&mutex_cpus_interrupt);

			log_info(logger_kernel, "Se conecto una CPU llamada %s en el socket %d por puerto INTERRUPT", cpu_interrupt->id, cpu_interrupt->socket_interrupt);
			eliminar_paquete(paquete_id_cpu_interrupt);
			//destroy_list(lista_id_cpu)

			//}
			/*
			if(connection_info_interrupt->HS_module == HSCPUINTERRUPTION){
            //Por cada CPU, utilizo un hilo para mantener la conexion en paralelo
            pthread_create(&thr_cpu_interrupt, 0, atender_interrupt_cpu, (void*)connection_info_interrupt);
			} else{
				free(connection_info_interrupt);
			}
			*/
        }
        else{
            free(connection_info_interrupt);
        }
    }
    pthread_exit(0);
}


t_cpu_conexion* encontrar_cpu_por_pid(int pid_buscado){
    t_cpu_conexion* cpu_buscado = NULL;
    for (int i = 0; i < list_size(lista_cpus); i++){
        cpu_buscado = (t_cpu_conexion*)list_get(lista_cpus, i);
        if (cpu_buscado != NULL && cpu_buscado->pid_proceso_ejecutando == pid_buscado){
            return cpu_buscado;
        }
    }
    return NULL;
}

void enviar_interrupcion(int proceso_a_desalojar_pid, int nuevo_proceso_pid){ // esta función debería encontrar la CPU y mandar mensaje
	t_cpu_conexion* cpu_dispatch = encontrar_cpu_por_pid(proceso_a_desalojar_pid);
	t_cpu_conexion_interrupt* cpu_a_interrumpir =  encontrar_cpu_por_nombre(cpu_dispatch->id);
	t_package* notificacion_interrupcion = crear_paquete(RECIBIR_INTERRUPCION, buffer_vacio());
	agregar_a_paquete(notificacion_interrupcion, &nuevo_proceso_pid, sizeof(int));
    enviar_paquete(notificacion_interrupcion, cpu_a_interrumpir->socket_interrupt);
    eliminar_paquete(notificacion_interrupcion);
}

void* manejar_interrupciones_por_srt(){
	while(1){
		sem_wait(&sem_check_srt);

		//Pregunto si hay cpus libres
		pthread_mutex_lock(&mutex_cpu_disponible);
		bool hay_cpu_libre = !list_is_empty(lista_cpus);
		pthread_mutex_unlock(&mutex_cpu_disponible);

		if(hay_cpu_libre){ continue; }

		//Nota: Por que estaria vacia la lista?
		pthread_mutex_lock(&mutex_ready);
		if(list_is_empty(cola_ready)){
			pthread_mutex_unlock(&mutex_ready);
			continue;
		}
		t_pcb* ultimo_proceso = list_get(cola_ready, list_size(cola_ready) - 1);
		pthread_mutex_unlock(&mutex_ready);
		
		//- Obtengo de la lista exec el proceso con mayor tiempo de rafaga y luego comparo si el ultimo proceso tiene menor tiempo a ese
		pthread_mutex_lock(&mutex_exec);
		t_pcb* candidato_desalojo = NULL;
		double mayor_tiempo_restante = -1;

		for(int i = 0; i < list_size(cola_exec); i++){
			t_pcb* proceso_ejecutando = list_get(cola_exec, i);

			double tiempo_ejecutado = temporal_gettime(proceso_ejecutando->temporizador_exec_sjf);
			double restante = proceso_ejecutando->estimacion_actual - tiempo_ejecutado;

			if(restante > mayor_tiempo_restante){
				mayor_tiempo_restante = restante;
				candidato_desalojo = proceso_ejecutando;
			}
		}
		pthread_mutex_unlock(&mutex_exec);

		/*
		if(candidato_desalojo == NULL){
			continue;
		}
		*/

		if (ultimo_proceso->estimacion_actual < mayor_tiempo_restante && candidato_desalojo != NULL){
			//log_info(logger_kernel, "Interrumpiendo a PID %d (estimación restante %.2f) para planificar PID %d (estimación %.2f)", candidato_desalojo->pid, mayor_tiempo_restante, nuevo->pid, nuevo->estimacion_actual);
			enviar_interrupcion(candidato_desalojo->pid, ultimo_proceso->pid); //envio proceso a desalojar para buscar esa cpu y le envio el pid del nuevo proceso (se supone que es el ultimo de la lista)
		}
	}
}

/*Orden:
-Ingresa proceso en cola ready Y no hay cpus libres
-Se procede a evaluar si ese proceso tiene rafaga mas corta que los que se encuentran ejecutando

-Caso afirmativo:
busco cpu con proceso con MAYOR TIEMPO RESTANTE
desalojo su proceso
planifica el nuevo proceso
*/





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


//TODO: Quitar todos pthread_exit()
//change ok_memoria
//list iterate detach hilo
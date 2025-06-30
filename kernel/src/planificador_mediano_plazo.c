#include "planificador_mediano_plazo.h"
#include "comunicacion_con_io.h"

t_list* suspendidos_que_finalizaron_IO = NULL;
pthread_mutex_t mutex_suspendidos_que_finalizaron_IO;
sem_t hay_suspendido_que_finalizo_IO;
sem_t nuevo_proceso_en_susp_ready;
pthread_t planificador_mediano_plazo; // OJO: usar o este, o el del kernel.

/*
1) iniciar_planificador_mediano_plazo()

	1.1) inicializar_variables_globales_mediano_plazo()

	1.2) crear_hilo_planificador_mediano_plazo() --> ejecutar_planificador_mediano_plazo()
        
            1.2.1) lanzar_manejador_suspendidos_que_finalizaron_IO() --> atender_suspendidos_que_finalizaron_IO()

            1.2.2) planificar_segun_algoritmo()

2) finalizar_planificador_mediano_plazo()

    2.1) cerrar_hilo_planificador_mediano_plazo()

    2.2) destruir_variables_globales_mediano_plazo()
*/

// 1)

int iniciar_planificador_mediano_plazo(char* algoritmo)
{
    if(inicializar_variables_globales_mediano_plazo())
    {
        log_error(logger_kernel, "No se pudieron inicializar las variables globales.");
        return -1;
    }
    if(crear_hilo_planificador_mediano_plazo(algoritmo))
    {
        log_error(logger_kernel, "No se pudo crear el hilo principal.");
        return -1;
    }
    return 0;
}

// 1.1)

int inicializar_variables_globales_mediano_plazo()
{
    if((suspendidos_que_finalizaron_IO = list_create()) == NULL)
	{
		log_error(logger_kernel, "No se pudo inicializar la lista de suspendidos que finalizaron IO.");
		return -1;
	}
    int res_pthread_mutex_init = pthread_mutex_init(&mutex_suspendidos_que_finalizaron_IO, NULL);
    if(res_pthread_mutex_init)
    {
        log_error(logger_kernel, "Error de pthread_mutex_init() (%s).", strerror(res_pthread_mutex_init));
        return -1;
    }
    if(sem_init(&hay_suspendido_que_finalizo_IO, 0, 0))
    {
        log_error(logger_kernel, "Error de sem_init() (%s).", strerror(errno));
        return -1;
    }
    if(sem_init(&nuevo_proceso_en_susp_ready, 0, 0))
    {
        log_error(logger_kernel, "Error de sem_init() (%s).", strerror(errno));
        return -1;
    }
    return 0;
}

// 1.2)

int crear_hilo_planificador_mediano_plazo(char* algoritmo)
{
    int res_pthread_create = pthread_create(&planificador_mediano_plazo, NULL, ejecutar_planificador_mediano_plazo, (void*)algoritmo);
	if(res_pthread_create)
	{
		log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_pthread_create));
		return -1;
	}
    return 0;
}

// Precondicion: las variables globales necesarias (listas, semaforos, mutexes) fueron debidamente inicializadas.
void* ejecutar_planificador_mediano_plazo(void* arg)
{
    char* algoritmo = (char*)arg; // se libera desde la funcion invocadora principal (el main() del kernel).
    if(!algoritmo)
    {
        log_error(logger_kernel, "No se pudo ejecutar el planificador (el algoritmo recibido es NULL).");
        return NULL;
    }
    if(lanzar_manejador_suspendidos_que_finalizaron_IO())
    {
        log_error(logger_kernel, "No se pudo ejecutar el planificador (error al crear el hilo manejador de suspendidos en fin de IO).");
        return NULL;
    }
    log_debug(logger_kernel, "Ejecutando planificador de mediano plazo. Algoritmo: %s.", algoritmo);
    while(true)
    {
        sem_wait(&nuevo_proceso_en_susp_ready);
        log_debug(logger_kernel, "Hay un nuevo proceso en SUSP READY.");

        // TODO: planificar segun algoritmo.
    }
    return NULL;
}

// 1.2.1)

int lanzar_manejador_suspendidos_que_finalizaron_IO()
{
    pthread_t manejador_suspendidos_que_finalizaron_IO;
	int res_pthread_create = pthread_create(&manejador_suspendidos_que_finalizaron_IO, NULL, atender_suspendidos_que_finalizaron_IO, NULL);
	if(res_pthread_create)
	{
		log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_pthread_create));
		return -1;
	}
	int res_pthread_detach = pthread_detach(manejador_suspendidos_que_finalizaron_IO);
	if(res_pthread_detach)
	{
		log_error(logger_kernel, "Error de pthread_detach() (%s).", strerror(res_pthread_detach));
		return -1;
	}
    return 0;
}

void* atender_suspendidos_que_finalizaron_IO(void* arg)
{
    log_debug(logger_kernel, "Escuchando mensajes de FIN DE IO de procesos en SUSP BLOCKED.");
    while(true)
    {
        sem_wait(&hay_suspendido_que_finalizo_IO);
        t_pcb* proceso = traer_suspendido_que_finalizo_IO();
        if(!proceso)
        {
            log_error(logger_kernel, "El proceso traido de la lista de suspendidos que finalizaron IO es NULL.");
            continue;
        }
        log_info(logger_kernel, "## (%d) finalizó IO y pasa a SUSP_READY.", proceso->pid);
        desencolar_de_donde_este(proceso);
        encolar_en_susp_ready(proceso);
        imprimir_proceso(proceso); // para debug.
        
        sem_post(&nuevo_proceso_en_susp_ready);
    }
}
// Nota: solo necesito el proceso. El resto de acciones sobre el mensaje, la peticion, el disp, etc. las hace el plani de corto.

// 1.2.2)

void planificar_segun_algoritmo(char* algoritmo)
{
    // TODO
    return;
}

// 2)

int finalizar_planificador_mediano_plazo()
{
	if(cerrar_hilo_planificador_mediano_plazo())
	{
		log_error(logger_kernel, "No se pudo cerrar el hilo principal.");
		return -1;
	}
    if(destruir_variables_globales_mediano_plazo())
    {
        log_error(logger_kernel, "No se pudieron destruir las variables globales.");
        return -1;
    }
    return 0;
}

// 2.1)

int cerrar_hilo_planificador_mediano_plazo()
{
    int res_pthread_join = pthread_join(planificador_mediano_plazo, NULL); // guardar valor de retorno?
	if(res_pthread_join)
	{
		log_error(logger_kernel, "Error de pthread_join() (%s).", strerror(res_pthread_join));
		return -1;
	}
    return 0;
}

// 2.2)

int destruir_variables_globales_mediano_plazo()
{
    if(sem_destroy(&nuevo_proceso_en_susp_ready))
    {
        log_error(logger_kernel, "Error de sem_destroy() (%s).", strerror(errno));
        return -1;
    }
    if(sem_destroy(&hay_suspendido_que_finalizo_IO))
    {
        log_error(logger_kernel, "Error de sem_destroy() (%s).", strerror(errno));
        return -1;
    }
    int res_pthread_mutex_destroy = pthread_mutex_destroy(&mutex_suspendidos_que_finalizaron_IO);
    if(res_pthread_mutex_destroy)
    {
        log_error(logger_kernel, "Error de pthread_mutex_destroy() (%s).", strerror(res_pthread_mutex_destroy));
        return -1;
    }
    list_destroy(suspendidos_que_finalizaron_IO); // destruyo la lista pero no los procesos. TODO: LIBERARLOS AL ELIMINARLOS DEL SISTEMA.
    return 0;
}

// Auxiliares

void cargar_suspendido_que_finalizo_IO(t_pcb* proceso)
{
	if(!proceso)
	{
		log_error(logger_kernel, "No se pudo cargar el proceso en la lista de suspendidos que finalizaron IO (el proceso no existe).");
		return;
	}
	pthread_mutex_lock(&mutex_suspendidos_que_finalizaron_IO);
	list_add(suspendidos_que_finalizaron_IO, proceso);
	pthread_mutex_unlock(&mutex_suspendidos_que_finalizaron_IO);
}

t_pcb* traer_suspendido_que_finalizo_IO()
{
    if(list_is_empty(suspendidos_que_finalizaron_IO))
	{
		log_error(logger_kernel, "No se pudo traer el proceso de la lista de suspendidos que finalizaron IO (la lista esta vacia).");
		return NULL;
	}
	pthread_mutex_lock(&mutex_suspendidos_que_finalizaron_IO);
	t_pcb* proceso = list_remove(suspendidos_que_finalizaron_IO, list_size(suspendidos_que_finalizaron_IO)-1);
	pthread_mutex_unlock(&mutex_suspendidos_que_finalizaron_IO);
    return proceso;
}
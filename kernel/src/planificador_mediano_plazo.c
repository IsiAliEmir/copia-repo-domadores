#include "planificador_mediano_plazo.h"
#include "comunicacion_con_io.h"

t_list* suspendidos_que_finalizaron_IO = NULL;
pthread_mutex_t mutex_suspendidos_que_finalizaron_IO;
sem_t hay_suspendido_que_finalizo_IO;


void inicializar_variables_globales_mediano_plazo()
{
    if((suspendidos_que_finalizaron_IO = list_create()) == NULL)
	{
		log_error(logger_kernel, "No se pudo inicializar la lista de suspendidos que finalizaron IO.");
		return;
	}
    int res_pthread_mutex_init = pthread_mutex_init(&mutex_suspendidos_que_finalizaron_IO, NULL);
    if(res_pthread_mutex_init != 0)
    {
        log_error(logger_kernel, "Error de pthread_mutex_init() (%s).", strerror(res_pthread_mutex_init));
        return;
    }
    if(sem_init(&hay_suspendido_que_finalizo_IO, 0, 0) != 0)
    {
        log_error(logger_kernel, "Error de sem_init() (%s).", strerror(errno));
        return;
    }
}

void finalizar_variables_globales_mediano_plazo()
{
    
    return;
}

void* ejecutar_planificador_mediano_plazo(void* args)
{
    
    return NULL;
}

void atender_suspendidos_que_finalizaron_IO()
{
    /*
    sem_wait(&hay_suspendido_que_finalizo_IO);

    pthread_mutex_lock(&mutex_mensajes_IO);
    t_mensaje_IO* mensaje = (t_mensaje_IO*)list_get(mensajes_IO, list_size(mensajes_IO)-1);
    pthread_mutex_unlock(&mutex_mensajes_IO);

    t_dispositivo_IO* disp = buscar_dispositivo_por_ID(mensaje->ID_dispositivo);
    t_pcb* proceso = buscar_proceso_por_pid(disp->PID_ejecutando);

    log_info(logger_kernel, "## (%d) finalizó IO y pasa a SUSP_READY.", proceso->pid);
    desencolar_de_susp_blocked(proceso);
    encolar_en_susp_ready(proceso);
    imprimir_proceso(proceso); // debug.

    sem_post(&nuevo_proceso_en_susp_ready);
    */
}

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
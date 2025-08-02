#include "planificador_mediano_plazo.h"
#include "comunicacion_con_io.h"

pthread_t manejador_bloqueados;
sem_t nuevo_proceso_en_blocked;
int tiempo_de_suspension = -1; // en ms.

pthread_t manejador_suspendidos;
sem_t nuevo_proceso_en_susp_ready;
char* algoritmo_planificacion = NULL;

/* RESUMEN

1) iniciar_planificador_mediano_plazo()

	1.1) inicializar_variables_mediano_plazo()

	1.2) iniciar_manejador_bloqueados() --> planificar_bloqueados()

        1.2.1) lanzar_temporizador() --> temporizar_suspension()
    
    1.3) iniciar_manejador_suspendidos() --> planificar_suspendidos()

2) finalizar_planificador_mediano_plazo()

    2.1) cerrar_manejador_suspendidos()
    
    2.2) cerrar_manejador_bloqueados()

    2.3) destruir_variables_mediano_plazo()
*/

// 1)

// Precondicion: recibe el algoritmo de planificacion y tiempo de suspension como parámetros del Kernel.
int iniciar_planificador_mediano_plazo(int tiempo_susp, char* algo_plani)
{
    if(inicializar_variables_mediano_plazo(tiempo_susp, algo_plani))
    {
        log_error(logger_kernel, "No se pudieron inicializar las variables globales.");
        return -1;
    }
    if(iniciar_manejador_bloqueados())
    {
        log_error(logger_kernel, "No se pudo crear el hilo manejador de bloqueados.");
        return -1;
    }
    if(iniciar_manejador_suspendidos())
    {
        log_error(logger_kernel, "No se pudo crear el hilo manejador de suspendidos.");
        return -1;
    }
    return 0;
}
// Nota: no dettacheo los hilos principales para poder finalizarlos con join de forma controlada desde el kernel.

// 1.1)

int inicializar_variables_mediano_plazo(int tiempo_susp, char* algo_plani)
{
    if(sem_init(&nuevo_proceso_en_blocked, 0, 0))
    {
        log_error(logger_kernel, "Error de sem_init() (%s).", strerror(errno));
        return -1;
    }
    if(sem_init(&nuevo_proceso_en_susp_ready, 0, 0))
    {
        log_error(logger_kernel, "Error de sem_init() (%s).", strerror(errno));
        return -1;
    }
    tiempo_de_suspension = tiempo_susp; // lo guardo en una variable global para facilitar su uso.
    if(tiempo_de_suspension < 0)
    {
        log_error(logger_kernel, "El tiempo de suspension es invalido.");
        return -1;
    }
    algoritmo_planificacion = strdup(algo_plani); // lo guardo en una variable global para facilitar su uso.
    if(algoritmo_planificacion == NULL)
    {
        log_error(logger_kernel, "El algoritmo de planificacion es invalido.");
        return -1;
    }
    return 0;
}

// 1.2)

// Hilo manejador de bloqueados, general para todos los procesos del sistema que entren a BLOCKED.
int iniciar_manejador_bloqueados()
{
	int res_pthread_create = pthread_create(&manejador_bloqueados, NULL, planificar_bloqueados, NULL);
	if(res_pthread_create != 0)
	{
		log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_pthread_create));
		return -1;
	}
	return 0;
}

// Cada vez que recibe un aviso de nuevo proceso en BLOCKED, lanza un hilo temporizador para ese proceso y vuelve a escuchar.
void* planificar_bloqueados(void* arg)
{
    log_debug(logger_kernel, "Esperando nuevos procesos en BLOCKED. Tiempo de suspension: %d ms.", tiempo_de_suspension);
	while(true)
	{
		sem_wait(&nuevo_proceso_en_blocked);

        pthread_mutex_lock(&mutex_blocked);
        t_pcb* proceso = (t_pcb*)list_get(cola_blocked, list_size(cola_blocked)-1); // toma el último en entrar a BLOCKED.
        pthread_mutex_unlock(&mutex_blocked);

        lanzar_temporizador(proceso);
	}
	return NULL;
}

// 1.2.1)

// Hilo temporizador, particular para cada proceso que entre a BLOCKED. 
int lanzar_temporizador(t_pcb* proceso)
{
    pthread_t temporizador;
	int res_pthread_create = pthread_create(&temporizador, NULL, temporizar_suspension, (void*)proceso);
	if(res_pthread_create != 0)
	{
		log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_pthread_create));
		return -1;
	}
	int res_pthread_detach = pthread_detach(temporizador);
	if(res_pthread_detach != 0)
	{
		log_error(logger_kernel, "Error de pthread_detach() (%s).", strerror(res_pthread_detach));
		return -1;
	}
	return 0;

}
// Espera un tiempo de suspension (recibido y cargado del kernel), pasado el cual suspende el proceso y termina.
void* temporizar_suspension(void* arg)
{
    t_pcb* proceso = (t_pcb*)arg;
    int veces_en_blocked_al_iniciar = proceso->metrica_veces_en_blocked;
    if(tiempo_de_suspension >= 10000)
    {
        int segundos = tiempo_de_suspension * 0.001;
        log_debug(logger_kernel, "Timer iniciado para el proceso (%d): contando %d segundos hasta suspension.", proceso->pid, segundos);
        sleep(10);
        if(!existe_y_sigue_bloqueado(proceso, veces_en_blocked_al_iniciar))
        {
            //log_debug(logger_kernel, "El proceso finalizo o fue desbloqueado en algun momento. Finalizando temporizador sin suspender.");
            return NULL;
        }
        sleep(segundos-10); // termina de esperar lo que queda.
    }
    else if(tiempo_de_suspension >= 1000)
    {
        int segundos = tiempo_de_suspension * 0.001;
        log_debug(logger_kernel, "Timer iniciado para el proceso (%d): contando %d segundos hasta suspension.", proceso->pid, segundos);
        sleep(segundos);
    }
    else
    {
        int microsegundos = tiempo_de_suspension * 1000;
        log_debug(logger_kernel, "Timer iniciado para el proceso (%d): contando %d microsegundos hasta suspension.", proceso->pid, microsegundos);
        usleep(microsegundos);
    }
    if(!existe_y_sigue_bloqueado(proceso, veces_en_blocked_al_iniciar))
    {
        //log_debug(logger_kernel, "El proceso finalizo o fue desbloqueado en algun momento. Finalizando temporizador sin suspender.");
        return NULL;
    }
    log_warning(logger_kernel, "Se cumplio el tiempo de suspension para el proceso (%d). Enviando a SUSP_BLOCKED.", proceso->pid);
    encolar_en_susp_blocked_con_metricas(proceso); // y queda ahi hasta que se desbloquee (por fin de IO, etc.).
    
    if(pedir_swapear(proceso) == 0)
    {
        sem_post(&sem_nuevo_proceso_o_finalizado); // le avisa al plani de largo plazo para que replanifique.
        return NULL;
    }
    log_error(logger_kernel, "No se pudo enviar el proceso a swap.");
    return NULL;
}

// 1.3)

// Hilo manejador de suspendidos, general para todos los procesos del sistema que entren a SUSP_READY.
int iniciar_manejador_suspendidos()
{
    int res_pthread_create = pthread_create(&manejador_suspendidos, NULL, planificar_suspendidos, NULL);
	if(res_pthread_create)
	{
		log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_pthread_create));
		return -1;
	}
    return 0;
}

// Cada vez que recibe un aviso de nuevo proceso en SUSP_READY, planifica (reordena la cola y manda a READY) según algoritmo.
void* planificar_suspendidos(void* arg)
{
    log_debug(logger_kernel, "Esperando nuevos procesos en SUSP_READY. Algoritmo de planificacion: %s.", algoritmo_planificacion);
    while(true)
    {
        sem_wait(&nuevo_proceso_en_susp_ready);
        log_debug(logger_kernel, "Hay un nuevo proceso en SUSP_READY. Avisando al plani de largo plazo.");
        sem_post(&sem_nuevo_proceso_o_finalizado); // le avisa al plani de largo plazo (él es el que planifica NEW y SUSP_READY).
    }
    return NULL;
}
// NOTA: en realidad este hilo es un pasamanos. Podria quitarse y dejar solo el sem_post(&sem_nuevo_proceso_o_finalizado) donde corresponda,
// pues ya tenemos la lógica implementada en el plani de largo. Pero lo dejo para darle un poco más de sentido al plani de mediano y que "planifique".

// 2)

int finalizar_planificador_mediano_plazo()
{
	if(cerrar_manejador_suspendidos())
    {
        log_error(logger_kernel, "No se pudo cerrar el hilo manejador de suspendidos.");
		return -1;
    }
    if(cerrar_manejador_bloqueados())
	{
		log_error(logger_kernel, "No se pudo cerrar el hilo manejador de bloqueados.");
		return -1;
	}
    if(destruir_variables_mediano_plazo())
    {
        log_error(logger_kernel, "No se pudieron destruir las variables globales.");
        return -1;
    }
    return 0;
}

// 2.1)

int cerrar_manejador_suspendidos()
{
    int res_pthread_join = pthread_join(manejador_suspendidos, NULL);
	if(res_pthread_join)
	{
		log_error(logger_kernel, "Error de pthread_join() (%s).", strerror(res_pthread_join));
		return -1;
	}
    return 0;
}

// 2.2)

int cerrar_manejador_bloqueados()
{
    int res_pthread_join = pthread_join(manejador_bloqueados, NULL);
	if(res_pthread_join)
	{
		log_error(logger_kernel, "Error de pthread_join() (%s).", strerror(res_pthread_join));
		return -1;
	}
    return 0;
}

// 2.3)

int destruir_variables_mediano_plazo()
{
    free(algoritmo_planificacion);
    if(sem_destroy(&nuevo_proceso_en_blocked))
    {
        log_error(logger_kernel, "Error de sem_destroy() (%s).", strerror(errno));
        return -1;
    }
    if(sem_destroy(&nuevo_proceso_en_susp_ready))
    {
        log_error(logger_kernel, "Error de sem_destroy() (%s).", strerror(errno));
        return -1;
    }
    return 0;
}

// =====================================================================================================================================

// Auxiliares

void encolar_en_susp_blocked_con_metricas(t_pcb* proceso)
{
    if(!proceso)
    {
        log_error(logger_kernel, "El proceso no existe o es NULL.");
        return;
    }
    pthread_mutex_lock(&mutex_blocked);
    bool removido = list_remove_element(cola_blocked, proceso);
    pthread_mutex_unlock(&mutex_blocked);

    if(!removido)
    {
        log_debug(logger_kernel, "El proceso (%d) ya no está más en BLOCKED. No se suspende.", proceso->pid);
        return;
    }
    desencolar_de_donde_este(proceso);
    temporal_stop(proceso->temporizador_blocked);
    proceso->metrica_tiempo_en_blocked += temporal_gettime(proceso->temporizador_blocked);
    temporal_destroy(proceso->temporizador_blocked);
    
    encolar_en_susp_blocked(proceso);
    proceso->temporizador_susp_blocked = temporal_create();
    proceso->metrica_veces_en_susp_blocked++;
}

bool existe_y_sigue_bloqueado(t_pcb* proceso, int veces_en_blocked_al_iniciar)
{
    if(proceso && proceso->estado == BLOCKED && proceso->metrica_veces_en_blocked == veces_en_blocked_al_iniciar)
        return true;
    return false;
}

int pedir_swapear(t_pcb* proceso)
{
    log_trace(logger_kernel, "Conectando con Memoria para swapear proceso (%d).", proceso->pid);
    int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_kernel);
    if(fd_conexion_memoria == -1)
    {
        log_error(logger_kernel, "No se pudo conectar con Memoria.");
        return -1;
    }
    hs_client_to_module_valid(fd_conexion_memoria, HSKERNEL, HSMEMORIA, logger_kernel);

    t_package* paquete_peticion = crear_paquete(SWAPEAR_PROCESO, buffer_vacio());
    agregar_a_paquete(paquete_peticion, &proceso->pid, sizeof(uint32_t));
    enviar_paquete(paquete_peticion, fd_conexion_memoria);
    eliminar_paquete(paquete_peticion);

    t_package* paquete_respuesta = recibir_paquete(fd_conexion_memoria); //opcode SUCCESS
    eliminar_paquete(paquete_respuesta);

    cerrar_socket(fd_conexion_memoria, logger_kernel);
    return 0;
}
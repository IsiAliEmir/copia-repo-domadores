#include "planificador_mediano_plazo.h"
#include "planificador_corto_plazo.h"
#include "comunicacion_con_io.h"

pthread_t thr_ejecucion_por_cpu;
t_list* lista_hilos_ejecucion = NULL;

pthread_mutex_t mutex_hay_interrupt_srt_pendiente;
bool hay_interrupt_srt_pendiente = false;

pthread_mutex_t mutex_hubo_syscall_previa;
bool hubo_syscall_previa = false;

// =============================================================================================================

int iniciar_planificador_corto_plazo(char* algoritmo_CP)
{
    if(strcmp(algoritmo_CP, "FIFO") == 0) 
    {
        int res_pthread_create = pthread_create(&thr_corto_plazo, 0, iniciar_plani_CP_FIFO, (void*)algoritmo_CP);
        if(res_pthread_create != 0)
        {
            log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_pthread_create));
            return -1;
        }
        return 0;
    } 
    if(strcmp(algoritmo_CP, "SJF") == 0) 
    {
        int res_pthread_create = pthread_create(&thr_corto_plazo, 0, iniciar_plani_CP_SJF, (void*)algoritmo_CP);
        if(res_pthread_create != 0)
        {
            log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_pthread_create));
            return -1;
        }
        return 0;
    } 
    if(strcmp(algoritmo_CP, "SRT") == 0) 
    {
        int res_pthread_create = pthread_create(&thr_corto_plazo, 0, iniciar_plani_CP_SRT, (void*)algoritmo_CP);
        if(res_pthread_create != 0)
        {
            log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_pthread_create));
            return -1;
        }
        return 0;
    }
    log_error(logger_kernel, "Algoritmo de planificacion de corto plazo invalido.");
    return -1;
}

void* iniciar_plani_CP_FIFO(void* arg)
{
    char* algoritmo_CP = (char*)arg;
    log_debug(logger_kernel, "Esperando nuevos procesos en READY. Algoritmo de planificacion: %s.", algoritmo_CP);
    while(1)
    {
        sem_wait(&sem_nuevo_proceso_en_ready); // AHORA ES UN NUEVO SOLO SEMAFORO: HAY NUEVO PROCESO EN READY O SE LIBERÓ UNA CPU.
        log_debug(logger_kernel, "Ejecutando planificador de corto plazo.");

        //Pregunto si hay cpus libres
		pthread_mutex_lock(&mutex_cpu_disponible);
		bool hay_cpu_libre = !list_is_empty(lista_cpus);
		pthread_mutex_unlock(&mutex_cpu_disponible);

		if(hay_cpu_libre)
		{
			log_debug(logger_kernel, "Hay una CPU libre. Buscando procesos en READY.");
            
            // busco la CPU libre.
            pthread_mutex_lock(&mutex_cpu_disponible);
            t_cpu_conexion* cpu = list_get(lista_cpus, 0); // OJO, PODRIAS ARMAR UNA FUNCION PARA BUSCAR LA QUE EFECTIVAMENTE ESTÉ LIBRE.
            pthread_mutex_unlock(&mutex_cpu_disponible);
            t_cpu_conexion_interrupt* cpu_interrupt = encontrar_cpu_por_nombre(cpu->id);

            // planifico la cola de READY.
            t_pcb* proceso = planificar_READY_con_FIFO();
            if(!proceso) continue;

            // actualizo metricas de READY (ya fue desencolado).
            temporal_stop(proceso->temporizador_ready);
            proceso->metrica_tiempo_en_ready += temporal_gettime(proceso->temporizador_ready);
            temporal_destroy(proceso->temporizador_ready);

            // actualizo metricas de EXEC y lo encolo.
            proceso->temporizador_exec = temporal_create();
            encolar_en_exec(proceso, logger_kernel); //necesito que sea una lista para poder comparar todos aquellos procesos ejecutando en el algortimo srt
            proceso->metrica_veces_en_exec++;
            
            // seteo parametros para ejecutar.
            struct_parametros_ejecutar_proceso* parametros_ejecutar_proceso = malloc(sizeof(struct_parametros_ejecutar_proceso));
            parametros_ejecutar_proceso->cpu = cpu;
            parametros_ejecutar_proceso->cpu_interrupt = cpu_interrupt;
            parametros_ejecutar_proceso->proceso = proceso;
            parametros_ejecutar_proceso->logger = logger_kernel;

            // actualizo CPU (la quito de disponibles).
            pthread_mutex_lock(&mutex_cpu_disponible);
            list_remove_element(lista_cpus, cpu);
            pthread_mutex_unlock(&mutex_cpu_disponible);

            // lo mando a ejecutar en un hilo detach.
            pthread_create(&thr_ejecucion_por_cpu, 0, ejecutar_proceso, (void*)parametros_ejecutar_proceso);
            list_add(lista_hilos_ejecucion, (void*)thr_ejecucion_por_cpu); //cuidado, nota
		}
        else
        {
            log_debug(logger_kernel, "No hay CPUs libres. No se planifica.");
            continue;
        }
    }
    return NULL;
}

void* iniciar_plani_CP_SJF(void* arg)
{
    char* algoritmo_CP = (char*)arg;
    log_debug(logger_kernel, "Esperando nuevos procesos en READY. Algoritmo de planificacion: %s.", algoritmo_CP);
    while(1)
    {
        sem_wait(&sem_nuevo_proceso_en_ready); // AHORA ES UN NUEVO SOLO SEMAFORO: HAY NUEVO PROCESO EN READY O SE LIBERÓ UNA CPU.
        log_debug(logger_kernel, "Ejecutando planificador de corto plazo.");

        //Pregunto si hay cpus libres
		pthread_mutex_lock(&mutex_cpu_disponible);
		bool hay_cpu_libre = !list_is_empty(lista_cpus);
		pthread_mutex_unlock(&mutex_cpu_disponible);

		if(hay_cpu_libre)
		{
			log_debug(logger_kernel, "Hay una CPU libre. Buscando procesos en READY.");
            
            // busco la CPU libre.
            pthread_mutex_lock(&mutex_cpu_disponible);
            t_cpu_conexion* cpu = list_get(lista_cpus, 0); // OJO, PODRIAS ARMAR UNA FUNCION PARA BUSCAR LA QUE EFECTIVAMENTE ESTÉ LIBRE.
            pthread_mutex_unlock(&mutex_cpu_disponible);
            t_cpu_conexion_interrupt* cpu_interrupt = encontrar_cpu_por_nombre(cpu->id);

            // planifico la cola de READY.
            t_pcb* proceso = planificar_READY_con_SJF();
            if(!proceso) continue;

            // actualizo metricas de READY (ya fue desencolado).
            temporal_stop(proceso->temporizador_ready);
            proceso->metrica_tiempo_en_ready += temporal_gettime(proceso->temporizador_ready);
            temporal_destroy(proceso->temporizador_ready);

            // actualizo metricas de EXEC y lo encolo.
            proceso->temporizador_exec = temporal_create();
            encolar_en_exec(proceso, logger_kernel); //necesito que sea una lista para poder comparar todos aquellos procesos ejecutando en el algortimo srt
            proceso->metrica_veces_en_exec++;
            
            // seteo parametros para ejecutar.
            struct_parametros_ejecutar_proceso* parametros_ejecutar_proceso = malloc(sizeof(struct_parametros_ejecutar_proceso));
            parametros_ejecutar_proceso->cpu = cpu;
            parametros_ejecutar_proceso->cpu_interrupt = cpu_interrupt;
            parametros_ejecutar_proceso->proceso = proceso;
            parametros_ejecutar_proceso->logger = logger_kernel;

            // actualizo CPU (la quito de disponibles).
            pthread_mutex_lock(&mutex_cpu_disponible);
            list_remove_element(lista_cpus, cpu);
            pthread_mutex_unlock(&mutex_cpu_disponible);

            // lo mando a ejecutar en un hilo detach.
            pthread_create(&thr_ejecucion_por_cpu, 0, ejecutar_proceso, (void*)parametros_ejecutar_proceso);
            list_add(lista_hilos_ejecucion, (void*)thr_ejecucion_por_cpu); //cuidado, nota
		}
        else
        {
            log_debug(logger_kernel, "No hay CPUs libres. No se planifica.");
            continue;
        }
    }
    return NULL;
}

void* iniciar_plani_CP_SRT(void* arg)
{
    char* algoritmo_CP = (char*)arg;
    log_debug(logger_kernel, "Esperando nuevos procesos en READY. Algoritmo de planificacion: %s.", algoritmo_CP);
    pthread_mutex_init(&mutex_hay_interrupt_srt_pendiente, 0);
    while(1)
    {
        sem_wait(&sem_nuevo_proceso_en_ready); // AHORA ES UN NUEVO SOLO SEMAFORO: HAY NUEVO PROCESO EN READY O SE LIBERÓ UNA CPU.
        log_debug(logger_kernel, "Ejecutando planificador de corto plazo.");

        //Pregunto si hay cpus libres
		pthread_mutex_lock(&mutex_cpu_disponible);
		bool hay_cpu_libre = !list_is_empty(lista_cpus);
		pthread_mutex_unlock(&mutex_cpu_disponible);

		if(hay_cpu_libre)
		{
			log_debug(logger_kernel, "Hay una CPU libre. Buscando procesos en READY.");
            
            // busco la CPU libre.
            pthread_mutex_lock(&mutex_cpu_disponible);
            t_cpu_conexion* cpu = list_get(lista_cpus, 0); // OJO, PODRIAS ARMAR UNA FUNCION PARA BUSCAR LA QUE EFECTIVAMENTE ESTÉ LIBRE.
            pthread_mutex_unlock(&mutex_cpu_disponible);
            t_cpu_conexion_interrupt* cpu_interrupt = encontrar_cpu_por_nombre(cpu->id);

            // planifico la cola de READY.
            t_pcb* proceso = planificar_READY_con_SJF();
            if(!proceso) continue;

            // actualizo metricas de READY (ya fue desencolado).
            temporal_stop(proceso->temporizador_ready);
            proceso->metrica_tiempo_en_ready += temporal_gettime(proceso->temporizador_ready);
            temporal_destroy(proceso->temporizador_ready);

            // actualizo metricas de EXEC y lo encolo.
            proceso->temporizador_exec = temporal_create();
            encolar_en_exec(proceso, logger_kernel); //necesito que sea una lista para poder comparar todos aquellos procesos ejecutando en el algortimo srt
            proceso->metrica_veces_en_exec++;
            
            // seteo parametros para ejecutar.
            struct_parametros_ejecutar_proceso* parametros_ejecutar_proceso = malloc(sizeof(struct_parametros_ejecutar_proceso));
            parametros_ejecutar_proceso->cpu = cpu;
            parametros_ejecutar_proceso->cpu_interrupt = cpu_interrupt;
            parametros_ejecutar_proceso->proceso = proceso;
            parametros_ejecutar_proceso->logger = logger_kernel;

            // actualizo CPU (la quito de disponibles).
            pthread_mutex_lock(&mutex_cpu_disponible);
            list_remove_element(lista_cpus, cpu);
            pthread_mutex_unlock(&mutex_cpu_disponible);

            // lo mando a ejecutar en un hilo detach.
            pthread_create(&thr_ejecucion_por_cpu, 0, ejecutar_proceso, (void*)parametros_ejecutar_proceso);
            list_add(lista_hilos_ejecucion, (void*)thr_ejecucion_por_cpu); //cuidado, nota
		}
        else
        {
            log_debug(logger_kernel, "No hay CPUs libres. Buscando procesos en READY para posible desalojo.");

            // planifico la cola de READY.
            t_pcb* proceso = planificar_READY_con_SRT();
            if(!proceso)
            {
                log_debug(logger_kernel, "No hay procesos en READY. Saliendo.");
                continue;
            }
            // obtengo el candidato a desalojo (el proceso en ejecucion con mayor rafaga restante).
            pthread_mutex_lock(&mutex_exec);
            mostrar_cola_exec();
            t_pcb* candidato_desalojo = NULL;
            long mayor_tiempo_restante = -99999;
            long tiempo_ejecutado = -1;
            long restante = -1;
            for(int i = 0; i < list_size(cola_exec); i++)
            {
            	t_pcb* proceso_ejecutando = list_get(cola_exec, i);

                if(proceso_ejecutando->temporizador_exec_sjf != NULL)
            	    tiempo_ejecutado = temporal_gettime(proceso_ejecutando->temporizador_exec_sjf);
                else
                    tiempo_ejecutado = 0;

            	restante = proceso_ejecutando->estimacion_actual - tiempo_ejecutado;
            	if(restante > mayor_tiempo_restante)
            	{
            		mayor_tiempo_restante = restante;
            		candidato_desalojo = proceso_ejecutando;
            	}
            }
            pthread_mutex_unlock(&mutex_exec);

            // valido y logeo sus metricas.
            if(candidato_desalojo == NULL)
            {
            	log_error(logger_kernel, "El candidato a desalojo es NULL (no hay ninguno en ejecucion (DEBERIA PUES POR ALGO NO HAY CPUS LIBRES)).");
            	continue;
            }
            log_debug(logger_kernel, "El candidato a desalojo es el (%d).", candidato_desalojo->pid);
            log_trace(logger_kernel, "- tiempo ejecutado: %ld ms.", tiempo_ejecutado);
            log_trace(logger_kernel, "- tiempo restante estimado: %ld ms.", restante);

            // si no corresponde desalojar.
            if(proceso->estimacion_actual >= mayor_tiempo_restante)
            {
                log_debug(logger_kernel, "El estimado de (%d) es mayor o igual que el restante de (%d).", proceso->pid, candidato_desalojo->pid);
                log_debug(logger_kernel, "No corresponde desalojar por SRT. Saliendo.");
                continue;
            }

            // si corresponde desalojar.
            log_warning(logger_kernel, "El estimado de (%d) es MENOR que el restante de (%d). Enviando interrupción por SRT.", proceso->pid, candidato_desalojo->pid);
            enviar_interrupcion(candidato_desalojo->pid);

            pthread_mutex_lock(&mutex_hay_interrupt_srt_pendiente);
            hay_interrupt_srt_pendiente = true;
            pthread_mutex_unlock(&mutex_hay_interrupt_srt_pendiente);

            // espero confirmacion de que la CPU recibió la interrupción.
            log_warning(logger_kernel, "Se envio la interrupción. Esperando confirmacion de CPU para continuar...");
            sem_wait(&sem_cpu_disponible);

            // reviso si corresponde desalojar y enviar otro a ejecutar, o no (porque hubo syscall previa).
            pthread_mutex_lock(&mutex_hubo_syscall_previa);
            if(hubo_syscall_previa)
            {
                log_warning(logger_kernel, "El proceso (%d) fue interrumpido PERO POR SYSCALL PREVIA.", candidato_desalojo->pid);
                log_debug(logger_kernel, "No corresponde desalojar por SRT. Saliendo.");

                // actualizo flag de interrupción SRT pendiente (no correspondía atenderla).
                pthread_mutex_lock(&mutex_hay_interrupt_srt_pendiente);
                hay_interrupt_srt_pendiente = false;
                pthread_mutex_unlock(&mutex_hay_interrupt_srt_pendiente);

                hubo_syscall_previa = false; // lo reseteo.

                pthread_mutex_unlock(&mutex_hubo_syscall_previa);
                continue;
            }
            log_warning(logger_kernel, "El proceso fue interrumpido y DESALOJADO. CPU LISTA PARA EJECUTAR OTRO PROCESO (%d).", proceso->pid);
            pthread_mutex_unlock(&mutex_hubo_syscall_previa);

            // si hubo desalojo, busco la CPU libre.
            log_debug(logger_kernel, "Buscando la CPU (conexion) que se acaba de liberar.");

            pthread_mutex_lock(&mutex_cpu_disponible);
            if(list_is_empty(lista_cpus))
            {
                log_warning(logger_kernel, "La lista de CPUs disponibles está vacía. Saliendo.");
                continue;
            }
            t_cpu_conexion* cpu = list_get(lista_cpus, 0); // OJO, PODRIAS ARMAR UNA FUNCION PARA BUSCAR LA QUE EFECTIVAMENTE ESTÉ LIBRE.
            pthread_mutex_unlock(&mutex_cpu_disponible);

            log_trace(logger_kernel, "- id: %s", cpu->id);
            log_trace(logger_kernel, "- socket: %d", cpu->socket);
            log_trace(logger_kernel, "- pid_proceso_ejecutando: %d", cpu->pid_proceso_ejecutando);

            log_debug(logger_kernel, "Buscando la CPU (interrupt) por nombre.");
            t_cpu_conexion_interrupt* cpu_interrupt = encontrar_cpu_por_nombre(cpu->id);

            log_trace(logger_kernel, "- id: %s", cpu_interrupt->id);
            log_trace(logger_kernel, "- socket: %d", cpu_interrupt->socket_interrupt);
            log_trace(logger_kernel, "- pid_proceso_ejecutando: %d", cpu_interrupt->pid_proceso_ejecutando);

            log_debug(logger_kernel, "Desencolando proceso de READY.");
            desencolar_de_donde_este(proceso);
            // actualizo metricas de READY (ya fue desencolado).
            temporal_stop(proceso->temporizador_ready);
            proceso->metrica_tiempo_en_ready += temporal_gettime(proceso->temporizador_ready);
            temporal_destroy(proceso->temporizador_ready);

            // actualizo metricas de EXEC y lo encolo.
            proceso->temporizador_exec = temporal_create();
            encolar_en_exec(proceso, logger_kernel); //necesito que sea una lista para poder comparar todos aquellos procesos ejecutando en el algortimo srt
            proceso->metrica_veces_en_exec++;
            
            // seteo parametros para ejecutar.
            struct_parametros_ejecutar_proceso* parametros_ejecutar_proceso = malloc(sizeof(struct_parametros_ejecutar_proceso));
            parametros_ejecutar_proceso->cpu = cpu;
            parametros_ejecutar_proceso->cpu_interrupt = cpu_interrupt;
            parametros_ejecutar_proceso->proceso = proceso;
            parametros_ejecutar_proceso->logger = logger_kernel;

            // actualizo CPU (la quito de disponibles).
            pthread_mutex_lock(&mutex_cpu_disponible);
            list_remove_element(lista_cpus, cpu);
            pthread_mutex_unlock(&mutex_cpu_disponible);

            // lo mando a ejecutar en un hilo detach.
            pthread_create(&thr_ejecucion_por_cpu, 0, ejecutar_proceso, (void*)parametros_ejecutar_proceso);
            list_add(lista_hilos_ejecucion, (void*)thr_ejecucion_por_cpu); //cuidado, nota

            // actualizo flag de interrupción SRT pendiente (ya fue atendida).
            pthread_mutex_lock(&mutex_hay_interrupt_srt_pendiente);
            hay_interrupt_srt_pendiente = false;
            pthread_mutex_unlock(&mutex_hay_interrupt_srt_pendiente);
        }
    }
    return NULL;
}
//Nota: Castear thr_ejecucion_por_cpu a void* puede tener comportamiento indefinido, depende del sistema.
//pthread_t no es necesariamente un tipo que entre correctamente en un void*.
//Puede que pthread_t es un entero y void* tiene el mismo tamaño, pero es comportamiento indefinido en general, y no portable
//Solucion usar malloc t_pthread y recien aniadir a lista

t_pcb* planificar_READY_con_FIFO()
{
    if(list_is_empty(cola_ready))
    {
        log_debug(logger_kernel, "No hay procesos en cola de READY.");
        return NULL;
    }
    else if(list_size(cola_ready) == 1)
    {
        pthread_mutex_lock(&mutex_ready);
        t_pcb* proceso = list_remove(cola_ready, 0);
        pthread_mutex_unlock(&mutex_ready);

        log_debug(logger_kernel, "Hay un unico proceso en cola de READY (%d). Enviando a EXEC.", proceso->pid);
        return proceso;
    }
    else if(list_size(cola_ready) > 1)
    {
        log_debug(logger_kernel, "Hay mas de un proceso en cola de READY. Planificando con FIFO...");
        mostrar_cola_ready_FIFO();

        pthread_mutex_lock(&mutex_ready);
        t_pcb* proceso = (t_pcb*)list_remove(cola_ready, 0); // devuelve el primero en ingresar.
        pthread_mutex_unlock(&mutex_ready);

        log_debug(logger_kernel, "Se selecciono el proceso (%d). Enviando a EXEC.", proceso->pid);
        return proceso;
    }
    log_error(logger_kernel, "La cola de READY no existe (porque no fue inicializada) o es inválida.");
    return NULL;
}

t_pcb* planificar_READY_con_SJF()
{
    if(list_is_empty(cola_ready))
    {
        log_debug(logger_kernel, "No hay procesos en cola de READY.");
        return NULL;
    }
    else if(list_size(cola_ready) == 1)
    {
        pthread_mutex_lock(&mutex_ready);
        t_pcb* proceso = list_remove(cola_ready, 0);
        pthread_mutex_unlock(&mutex_ready);

        log_debug(logger_kernel, "Hay un unico proceso en cola de READY (%d). Enviando a EXEC.", proceso->pid);
        return proceso;
    }
    else if(list_size(cola_ready) > 1)
    {
        log_debug(logger_kernel, "Hay mas de un proceso en cola de READY. Planificando con SJF...");
        //mostrar_cola_ready();

        pthread_mutex_lock(&mutex_ready);
        t_pcb* proceso = list_get_minimum(cola_ready, (void*)comparar_estimacion); // devuelve el de menor rafaga estimada.
        list_remove_element(cola_ready, proceso);
        pthread_mutex_unlock(&mutex_ready);

        log_debug(logger_kernel, "Se selecciono el proceso (%d). Enviando a EXEC.", proceso->pid);
        return proceso;
    }
    log_error(logger_kernel, "La cola de READY no existe (porque no fue inicializada) o es inválida.");
    return NULL;
}

t_pcb* comparar_estimacion(t_pcb* a, t_pcb* b)
{
    t_pcb* proceso1 = (t_pcb*) a;
    t_pcb* proceso2 = (t_pcb*) b;
    return proceso1->estimacion_actual <= proceso2->estimacion_actual ? proceso1 : proceso2;
}

t_pcb* planificar_READY_con_SRT()
{
    if(list_is_empty(cola_ready))
    {
        log_debug(logger_kernel, "No hay procesos en cola de READY.");
        return NULL;
    }
    else if(list_size(cola_ready) == 1)
    {
        pthread_mutex_lock(&mutex_ready);
        t_pcb* proceso = list_get(cola_ready, 0);
        pthread_mutex_unlock(&mutex_ready);

        log_debug(logger_kernel, "Hay un unico proceso en cola de READY (%d).", proceso->pid);
        log_trace(logger_kernel, "- tiempo estimado de proxima rafaga %ld ms.", proceso->estimacion_actual);
        return proceso;
    }
    else if(list_size(cola_ready) > 1)
    {
        log_debug(logger_kernel, "Hay mas de un proceso en cola de READY. Planificando con SRT...");
        //mostrar_cola_ready();

        pthread_mutex_lock(&mutex_ready);
        t_pcb* proceso = list_get_minimum(cola_ready, (void*)comparar_estimacion); // devuelve el de menor rafaga estimada.
        pthread_mutex_unlock(&mutex_ready);

        log_debug(logger_kernel, "Se selecciono el proceso (%d).", proceso->pid);
        return proceso;
    }
    log_error(logger_kernel, "La cola de READY no existe (porque no fue inicializada) o es inválida.");
    return NULL;
}

// esta función encuentra la CPU con el PID ejecutando y le dice que desaloje
void enviar_interrupcion(int proceso_a_desalojar_pid)
{ 
	t_cpu_conexion_interrupt* cpu_a_interrumpir  = encontrar_cpu_por_pid(proceso_a_desalojar_pid);
	t_package* notificacion_interrupcion = crear_paquete(RECIBIR_INTERRUPCION, buffer_vacio());
    enviar_paquete(notificacion_interrupcion, cpu_a_interrumpir->socket_interrupt);
    eliminar_paquete(notificacion_interrupcion);
}

void* ejecutar_proceso(void* parametros_a_castear){
//t_cpu_conexion* cpu, t_pcb* proceso, t_log* logger

    struct_parametros_ejecutar_proceso* parametros = (struct_parametros_ejecutar_proceso*)parametros_a_castear;

    if(parametros->proceso->temporizador_exec_sjf == NULL){
        parametros->proceso->temporizador_exec_sjf = temporal_create();
    }
    long tiempo_ejecutado = 0;

    log_debug(parametros->logger, "Ejecutando proceso (%d).", parametros->proceso->pid);
    enviar_proceso_a_cpu(parametros->cpu, parametros->cpu_interrupt, parametros->proceso);

    t_package* paquete = recibir_paquete(parametros->cpu->socket);
    if (paquete->codigo_operacion != MOTIVO_DESALOJO){
        log_error(parametros->logger, "Error en la respuesta de la CPU - PID: %d", parametros->proceso->pid);
        log_error(parametros->logger, "OP CODE RECIBIDO: %d", paquete->codigo_operacion);
        //process_exit();
        return NULL;
    }

    t_list* datos = deserealizar_paquete(paquete);
    uint32_t pid = *((uint32_t*)list_get(datos, 0));
    uint32_t pc = *((uint32_t*)list_get(datos, 1));
    t_motivo_desalojo motivo_desalojo = *((t_motivo_desalojo*)list_get(datos, 2));
    int hubo_interrupcion_srt = *((int*)list_get(datos, 3));

    if(pid != parametros->proceso->pid){
        log_error(parametros->logger, "Recibido un proceso (PID: %d) que no es el que se estaba ejecutando (PID: %d).", pid, parametros->proceso->pid);
        return NULL;
    }

    parametros->proceso->pc = pc;

    char* nombre_io = NULL;
    char* nombre_archivo = NULL;
    uint32_t tamanio_archivo = 0;
    int tiempo_uso;

    switch (motivo_desalojo)
    {
        case M_IO:
            log_info(parametros->logger, "## (%d) - Solicitó syscall: %s", parametros->proceso->pid, syscall_enum_to_string(motivo_desalojo));
            nombre_io = (char*)list_get(datos, 4);
            tiempo_uso = atoi((char*)list_get(datos, 5)); // en ms.

            pthread_mutex_lock(&mutex_hay_interrupt_srt_pendiente);
            if(hay_interrupt_srt_pendiente)
            {
                log_warning(logger_kernel, "Hay interrupt SRT pendiente. Avisando que habia syscall previa.");
                pthread_mutex_lock(&mutex_hubo_syscall_previa);
                hubo_syscall_previa = true;
                pthread_mutex_unlock(&mutex_hubo_syscall_previa);

                sem_post(&sem_cpu_disponible); // le aviso para que se desbloquee pero no haga nada.
            }
            pthread_mutex_unlock(&mutex_hay_interrupt_srt_pendiente);

            atender_syscall_IO(nombre_io, tiempo_uso, parametros->proceso->pid);
            cargar_cpu_disponible(parametros->cpu);
            sem_post(&sem_nuevo_proceso_en_ready);
            break;

        case M_INIT_PROC:
            log_info(parametros->logger, "## (%d) - Solicitó syscall: %s", parametros->proceso->pid, syscall_enum_to_string(motivo_desalojo));
            nombre_archivo = (char*)list_get(datos, 4);
            tamanio_archivo = atoi((char*)list_get(datos, 5));
            crear_pcb(nombre_archivo, tamanio_archivo, parametros->logger);

            //Para devolver el control a la CPU y seguir las instrucciones restantes
            if(hubo_interrupcion_srt == 0){ 
                struct_parametros_ejecutar_proceso* parametros_recursion = malloc(sizeof(struct_parametros_ejecutar_proceso));
                //parametros_recursion = parametros; NO. Cuidado: Se pierde la referencia a la memoria reservada (memory leak) y ambos apuntan al mismo bloque de memoria. Posibilidad de doble free() y explotar
                memcpy(parametros_recursion, parametros, sizeof(struct_parametros_ejecutar_proceso));
                ejecutar_proceso(parametros_recursion);
            }

            //Si bien INIT_PROC no desaloja, en este caso hubo una interrupcion
            pthread_mutex_lock(&mutex_hay_interrupt_srt_pendiente);
            if(hay_interrupt_srt_pendiente || hubo_interrupcion_srt == 1)
            {
                log_info(parametros->logger, "## (%d) - Desalojado por algoritmo SJF/SRT", parametros->proceso->pid);
                //Calcular proxima estimacion a usar
                temporal_stop(parametros->proceso->temporizador_exec_sjf);
                tiempo_ejecutado = temporal_gettime(parametros->proceso->temporizador_exec_sjf); //rafaga real = lo que realmente ejecuto la rafaga anterior
                //Asigno tiempo restante de ejecucion
                parametros->proceso->estimacion_actual = parametros->proceso->estimacion_actual - tiempo_ejecutado;
                temporal_destroy(parametros->proceso->temporizador_exec_sjf);
                parametros->proceso->temporizador_exec_sjf = NULL;

                desalojar(parametros->logger, parametros->proceso->pid);
                cargar_cpu_disponible(parametros->cpu);
                sem_post(&sem_cpu_disponible);
            }
            pthread_mutex_unlock(&mutex_hay_interrupt_srt_pendiente);
            break;
            /*
            if(hubo_interrupcion_srt == 1){
                //Calcular proxima estimacion a usar
                temporal_stop(parametros->proceso->temporizador_exec_sjf);
                tiempo_ejecutado = temporal_gettime(parametros->proceso->temporizador_exec_sjf); //rafaga real = lo que realmente ejecuto la rafaga anterior
                //Asigno tiempo restante de ejecucion
                parametros->proceso->estimacion_actual = parametros->proceso->estimacion_actual - tiempo_ejecutado;
                temporal_destroy(parametros->proceso->temporizador_exec_sjf);
                parametros->proceso->temporizador_exec_sjf = NULL;

                desalojar(parametros->logger, parametros->proceso->pid);
                cargar_cpu_disponible(parametros->cpu);
                sem_post(&sem_nuevo_proceso_en_ready); // ojo que esto no sé si anda...
            }
            break;
            */

        case M_INTERRUPT:
            log_info(parametros->logger, "## (%d) - Desalojado por algoritmo SJF/SRT", parametros->proceso->pid);
            //Calcular proxima estimacion a usar
            temporal_stop(parametros->proceso->temporizador_exec_sjf);
            tiempo_ejecutado = temporal_gettime(parametros->proceso->temporizador_exec_sjf); //rafaga real = lo que realmente ejecuto la rafaga anterior
            //Asigno tiempo restante de ejecucion
            parametros->proceso->estimacion_actual = parametros->proceso->estimacion_actual - tiempo_ejecutado;
            temporal_destroy(parametros->proceso->temporizador_exec_sjf);
            parametros->proceso->temporizador_exec_sjf = NULL;

            desalojar(parametros->logger, parametros->proceso->pid);
            cargar_cpu_disponible(parametros->cpu);
            sem_post(&sem_cpu_disponible);
            break;

        case M_DUMP_MEMORY:
            log_info(parametros->logger, "## (%d) - Solicitó syscall: %s", parametros->proceso->pid, syscall_enum_to_string(motivo_desalojo));
            //Calcular proxima estimacion a usar
            temporal_stop(parametros->proceso->temporizador_exec_sjf);
            tiempo_ejecutado = temporal_gettime(parametros->proceso->temporizador_exec_sjf); //rafaga real = lo que realmente ejecuto la rafaga anterior
            parametros->proceso->estimacion_actual = alfa * tiempo_ejecutado + (1 - alfa) * parametros->proceso->estimacion_actual;
            temporal_destroy(parametros->proceso->temporizador_exec_sjf);
            parametros->proceso->temporizador_exec_sjf = NULL;

            //desencolar proceso actual (de exec)
            desencolar_de_donde_este(parametros->proceso);
            temporal_stop(parametros->proceso->temporizador_exec);
            parametros->proceso->metrica_tiempo_en_exec += temporal_gettime(parametros->proceso->temporizador_exec);
            temporal_destroy(parametros->proceso->temporizador_exec);

            //encolar en blocked
            encolar_en_blocked(parametros->proceso, parametros->logger, M_DUMP_MEMORY);
            parametros->proceso->temporizador_blocked = temporal_create();
            parametros->proceso->metrica_veces_en_blocked++;
            //
            //
            //
            cargar_cpu_disponible(parametros->cpu);
            sem_post(&sem_nuevo_proceso_en_ready);
            dump_memory(parametros->logger, parametros->proceso->pid);
            break;

        case M_EXIT:
            log_info(parametros->logger, "## (%d) - Solicitó syscall: %s", parametros->proceso->pid, syscall_enum_to_string(motivo_desalojo));
            finalizar_proceso(parametros->logger, parametros->proceso->pid);
            cargar_cpu_disponible(parametros->cpu);
            sem_post(&sem_nuevo_proceso_en_ready);
            break;

        default:
            log_error(parametros->logger, "El motivo de desalojo no es valido: %d", motivo_desalojo);
            finalizar_proceso(parametros->logger, parametros->proceso->pid);
            break;
    }

    list_destroy_and_destroy_elements(datos, free);
    eliminar_paquete(paquete);
    free(parametros);

    return NULL;
}

void atender_syscall_IO(char* ID_dispositivo, int tiempo_de_uso, int pid)
{
    log_trace(logger_kernel, "- ID disp: %s", ID_dispositivo);
	log_trace(logger_kernel, "- tiempo de uso: %d ms", tiempo_de_uso);

    t_pcb* proceso = buscar_proceso_por_pid(pid);
    t_dispositivo_IO* disp = buscar_disp_optimo(ID_dispositivo);
    if(!disp)
    {
        log_debug(logger_kernel, "El dispositivo solicitado no existe. Finalizando proceso.");
        finalizar_proceso(logger_kernel, proceso->pid);
        return;
    }
    detener_timer_y_actualizar_estimacion(proceso);
    t_peticion_IO* peticion = crear_peticion_IO(disp->ID, disp->fd_conexion, tiempo_de_uso, pid);
    switch(disp->estado)
    {
        case LIBRE:
            log_debug(logger_kernel, "El dispositivo solicitado existe y esta LIBRE. Cargando peticion.");
            cargar_peticion_IO(peticion);
            bloquear_por_IO(proceso, disp);
            sem_post(&nuevo_proceso_en_blocked); // avisa al plani de mediano plazo.
            poner_a_ejecutar_IO(disp, proceso->pid);
            sem_post(&hay_peticion_IO);
            break;

        case OCUPADO:
            log_debug(logger_kernel, "El dispositivo solicitado existe pero esta OCUPADO. Cargando peticion pendiente.");
            cargar_peticion_pendiente(peticion);
            bloquear_por_IO(proceso, disp);
            sem_post(&nuevo_proceso_en_blocked); // avisa al plani de mediano plazo.
            poner_en_cola_de_espera(disp, proceso->pid);
            break;

        default:
            log_error(logger_kernel, "El dispositivo solicitado existe pero su estado actual es desconocido.");
            break;
    }
}
// Poscondicion: segun disponibilidad del disp solicitado, el proceso pasa a EXIT o BLOCKED y se carga una nueva peticion (actual o en pendientes).
// Refactor 22-07: ahora se elige el mejor disp entre varios con el mismo ID (el libre o de menor cola de espera), y se asocia siempre por socket.


void finalizar_proceso(t_log* logger, int pid)
{
    t_pcb* proceso = buscar_proceso_por_pid(pid);
    if(!proceso)
    {
        log_error(logger, "No se encontro ningun proceso en el sistema con ese PID.");
        return;
    }
    log_trace(logger_kernel, "Conectando con Memoria para finalizar proceso (%d).", proceso->pid);
	int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger);
    hs_client_to_module_valid(fd_conexion_memoria, HSKERNEL, HSMEMORIA, logger);

    t_package* paquete_peticion = crear_paquete(FINALIZAR_PROCESO, buffer_vacio());
    agregar_a_paquete(paquete_peticion, &pid, sizeof(uint32_t));
    enviar_paquete(paquete_peticion, fd_conexion_memoria);
    eliminar_paquete(paquete_peticion);

    t_package* paquete_respuesta = recibir_paquete(fd_conexion_memoria);
    if(paquete_respuesta->codigo_operacion == OK_MEMORIA)
    {
        log_info(logger, "## (%d) Pasa del estado %s al estado EXIT", proceso->pid, obtener_estado_proceso(proceso->estado));
        desencolar_de_donde_este(proceso);
        
        if(proceso->estado == EXEC){
            temporal_stop(proceso->temporizador_exec);
            proceso->metrica_tiempo_en_exec += temporal_gettime(proceso->temporizador_exec);
            temporal_destroy(proceso->temporizador_exec);
        }

        if(proceso->estado == BLOCKED){
            temporal_stop(proceso->temporizador_blocked);
            proceso->metrica_tiempo_en_blocked += temporal_gettime(proceso->temporizador_blocked);
            temporal_destroy(proceso->temporizador_blocked);
        }

        if(proceso->estado == SUSP_BLOCKED){
            temporal_stop(proceso->temporizador_susp_blocked);
            proceso->metrica_tiempo_en_susp_blocked += temporal_gettime(proceso->temporizador_susp_blocked);
            temporal_destroy(proceso->temporizador_susp_blocked);
        }
        if(proceso->temporizador_exec_sjf != NULL)
            temporal_destroy(proceso->temporizador_exec_sjf);

        proceso->estado = EXIT; // por ahora es trivial.
        proceso->metrica_veces_en_exit++;
        
        log_info(logger, "## (%d) - Finaliza el proceso", proceso->pid);
        log_info(logger, "## (%d) - Métricas de estado: NEW (%d) (%ld), READY (%d) (%ld), EXEC (%d) (%ld), BLOCKED (%d) (%ld), SUSP. BLOCKED (%d) (%ld), SUSP. READY (%d) (%ld), EXIT (%d) (0)", proceso->pid, proceso->metrica_veces_en_new, proceso->metrica_tiempo_en_new, proceso->metrica_veces_en_ready, proceso->metrica_tiempo_en_ready, proceso->metrica_veces_en_exec, proceso->metrica_tiempo_en_exec, proceso->metrica_veces_en_blocked, proceso->metrica_tiempo_en_blocked, proceso->metrica_veces_en_susp_blocked, proceso->metrica_tiempo_en_susp_blocked, proceso->metrica_veces_en_susp_ready, proceso->metrica_tiempo_en_susp_ready, proceso->metrica_veces_en_exit);
        destruir_peticion_pendiente(proceso->pid);
        quitar_de_existentes_en_sistema(proceso);
        mostrar_existentes_en_sistema();
        free(proceso->archivo);
        free(proceso);
        sem_post(&sem_nuevo_proceso_o_finalizado);
    }
    eliminar_paquete(paquete_respuesta);
    cerrar_socket(fd_conexion_memoria, logger);
}

// Ali: tal vez esta deberia ir en comunicacion_con_cpu.c
void cargar_cpu_disponible(t_cpu_conexion* cpu)
{
    if(!cpu)
    {
        log_error(logger_kernel, "No se pudo cargar la CPU en disponibles (no existe).");
        return;
    }
    pthread_mutex_lock(&mutex_cpu_disponible);
    list_add(lista_cpus, cpu);
    pthread_mutex_unlock(&mutex_cpu_disponible);
}


void dump_memory(t_log* logger, int pid){
    t_pcb* proceso = buscar_proceso_por_pid(pid);

    struct_parametros_dumpear_proceso* parametros_dumpear_proceso = malloc(sizeof(struct_parametros_dumpear_proceso));
    parametros_dumpear_proceso->proceso = proceso;
    parametros_dumpear_proceso->logger = logger;

    pthread_t thr_dump_memory;
    pthread_create(&thr_dump_memory, NULL, atender_syscall_dump, (void*)parametros_dumpear_proceso);
    pthread_detach(thr_dump_memory);
}


void* atender_syscall_dump(void* parametros_a_castear)
{
    struct_parametros_dumpear_proceso* parametros = (struct_parametros_dumpear_proceso*)parametros_a_castear;

    log_trace(parametros->logger, "Conectando con Memoria para dumpear proceso (%d).", parametros->proceso->pid);
	int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, parametros->logger);
    hs_client_to_module_valid(fd_conexion_memoria, HSKERNEL, HSMEMORIA, parametros->logger);

    t_package* paquete_peticion = crear_paquete(DUMPEAR_PROCESO, buffer_vacio());
    agregar_a_paquete(paquete_peticion, &parametros->proceso->pid, sizeof(uint32_t));
    enviar_paquete(paquete_peticion, fd_conexion_memoria);
    eliminar_paquete(paquete_peticion);

    t_package* paquete_respuesta = recibir_paquete(fd_conexion_memoria);
    op_code respuesta = paquete_respuesta->codigo_operacion;
    eliminar_paquete(paquete_respuesta);
    cerrar_socket(fd_conexion_memoria, parametros->logger);

    //proceso se mantiene bloqueado hasta que memoria confirme la finalizacion de la operacion. se desbloquea y pasa a ready
    if(respuesta == OK_MEMORIA){
        desencolar_de_donde_este(parametros->proceso); //Desencolo de cola_blocked
        temporal_stop(parametros->proceso->temporizador_blocked);
        parametros->proceso->metrica_tiempo_en_blocked += temporal_gettime(parametros->proceso->temporizador_blocked);
        temporal_destroy(parametros->proceso->temporizador_blocked);

        log_info(parametros->logger, "## (%d) Pasa del estado %s al estado READY", parametros->proceso->pid, obtener_estado_proceso(parametros->proceso->estado));
        parametros->proceso->estado = READY;

        pthread_mutex_lock(&mutex_ready);
        list_add(cola_ready, parametros->proceso);
        pthread_mutex_unlock(&mutex_ready);

        parametros->proceso->temporizador_ready = temporal_create();
        parametros->proceso->metrica_veces_en_ready++;

        sem_post(&sem_nuevo_proceso_en_ready);
    }
    else{ //en caso de error, proceso pasa a exit
        log_info(parametros->logger,"CODIGO DE OPERACION DEL PAQUETE: %d",respuesta);
        log_info(parametros->logger, "Error al realizar el dump de memoria del proceso con PID: %d", parametros->proceso->pid);
        finalizar_proceso(parametros->logger, parametros->proceso->pid);
    }

    free(parametros);
    return NULL;
}

void desalojar(t_log* logger, int pid)
{
    log_debug(logger_kernel, "Buscando proceso por PID y desencolando de donde esté.");
    t_pcb* proceso = buscar_proceso_por_pid(pid);
    desencolar_de_donde_este(proceso); //Igual a desencolar de exec

    temporal_stop(proceso->temporizador_exec);
    proceso->metrica_tiempo_en_exec += temporal_gettime(proceso->temporizador_exec);
    temporal_destroy(proceso->temporizador_exec);

    log_debug(logger_kernel, "Encolando en READY con temporals y metricas.");
    log_info(logger, "## (%d) Pasa del estado %s al estado READY", proceso->pid, obtener_estado_proceso(proceso->estado));
    proceso->estado = READY;
    proceso->temporizador_ready = temporal_create();
    proceso->metrica_veces_en_ready++;

    pthread_mutex_lock(&mutex_ready);
    list_add(cola_ready, proceso);
    pthread_mutex_unlock(&mutex_ready);
}

void detener_timer_y_actualizar_estimacion(t_pcb* proceso)
{
    temporal_stop(proceso->temporizador_exec_sjf);
    long rafaga_real = temporal_gettime(proceso->temporizador_exec_sjf);
    log_warning(logger_kernel, "Se cortó la ejecución del proceso (%d).", proceso->pid);
    if(strcmp(algoritmo_corto_plazo, "SJF") == 0 || strcmp(algoritmo_corto_plazo, "SRT") == 0)
    {
        log_trace(logger_kernel, "- tiempo estimado de ultima rafaga: %ld ms.", proceso->estimacion_actual);
        log_trace(logger_kernel, "- tiempo real de ultima rafaga: %ld ms.", rafaga_real);
    }
    proceso->estimacion_actual = alfa * rafaga_real + (1 - alfa) * proceso->estimacion_actual;
    temporal_destroy(proceso->temporizador_exec_sjf);
    proceso->temporizador_exec_sjf = NULL;
}

void bloquear_por_IO(t_pcb* proceso, t_dispositivo_IO* disp)
{
    if(!proceso || !disp)
    {
        log_error(logger_kernel, "El proceso o el dispositivo de IO asociado no existen o son NULL.");
        return;
    }
    desencolar_de_donde_este(proceso);
    temporal_stop(proceso->temporizador_exec);
    proceso->metrica_tiempo_en_exec += temporal_gettime(proceso->temporizador_exec);
    temporal_destroy(proceso->temporizador_exec);
    log_info(logger_kernel, "## (%d) - Bloqueado por IO: %s", proceso->pid, disp->ID);
    encolar_en_blocked(proceso, logger_kernel, M_IO);
    proceso->temporizador_blocked = temporal_create();
    proceso->metrica_veces_en_blocked++;
}

void desbloquear_por_fin_de_IO(t_pcb* proceso)
{
    if(!proceso)
    {
        log_error(logger_kernel, "El proceso no existe o es NULL.");
        return;
    }
    if(proceso->estado == SUSP_BLOCKED)
    {
        desencolar_de_donde_este(proceso);
        temporal_stop(proceso->temporizador_susp_blocked);
        proceso->metrica_tiempo_en_susp_blocked += temporal_gettime(proceso->temporizador_susp_blocked);
        temporal_destroy(proceso->temporizador_susp_blocked);
        encolar_en_susp_ready(proceso);
        proceso->temporizador_susp_ready = temporal_create();
        proceso->metrica_veces_en_susp_ready++;
    }
    else if(proceso->estado == BLOCKED)
    {
        desencolar_de_donde_este(proceso);
        temporal_stop(proceso->temporizador_blocked);
        proceso->metrica_tiempo_en_blocked += temporal_gettime(proceso->temporizador_blocked);
        temporal_destroy(proceso->temporizador_blocked);
        encolar_en_ready(proceso);
        proceso->temporizador_ready = temporal_create();
        proceso->metrica_veces_en_ready++;
    }
    else
        log_error(logger_kernel, "El proceso no estaba ni en SUSP_BLOCKED ni en BLOCKED.");
}
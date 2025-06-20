#include "planificador_corto_plazo.h"
#include "comunicacion_con_io.h"

pthread_t thr_corto_plazo;
pthread_t thr_ejecucion_por_cpu;
t_list* lista_hilos_ejecucion = NULL;
t_list* lista_cpus = NULL;

void* ejecutar_planificador_corto_plazo(void* parametros_a_castear){
struct_parametros_planificador_corto_plazo* parametros = (struct_parametros_planificador_corto_plazo*)parametros_a_castear;
   while(1){

    sem_wait(&sem_nuevo_proceso_en_ready);
    sem_wait(&sem_cpu_disponible);

    pthread_mutex_lock(&mutex_cpu_disponible);
    t_cpu_conexion* cpu = list_remove(lista_cpus, 0);
    pthread_mutex_unlock(&mutex_cpu_disponible);

    t_pcb* proceso = planificar_corto_plazo_segun_algoritmo(parametros->algoritmo);
    proceso->estado = EXEC;
    log_info(parametros->logger,"## (%d) Pasa del estado READY al estado %s", proceso->pid, obtener_estado_proceso(proceso->estado)); //READY
    
    struct_parametros_ejecutar_proceso* parametros_ejecutar_proceso = malloc(sizeof(struct_parametros_ejecutar_proceso));
    parametros_ejecutar_proceso->cpu = cpu; //Checkear si no habria que hacer malloc tanto de cpu y proceso. Son punteros a structs
    parametros_ejecutar_proceso->proceso = proceso;
    parametros_ejecutar_proceso->logger = parametros->logger;

    //Para que las cpus puedan recibir procesos sin esperar a que la otra finalize ejecutar_proceso, utilizo hilos para la ejecucion del proceso en cada una de ellas. Detach con Iterate en Main
    pthread_create(&thr_ejecucion_por_cpu, 0, ejecutar_proceso, (void*)parametros_ejecutar_proceso);
    list_add(lista_hilos_ejecucion, (void*)thr_ejecucion_por_cpu); //cuidado, nota

    //Nota: Castear thr_ejecucion_por_cpu a void* puede tener comportamiento indefinido, depende del sistema.
    //pthread_t no es necesariamente un tipo que entre correctamente en un void*.
    //Puede que pthread_t es un entero y void* tiene el mismo tamaño, pero es comportamiento indefinido en general, y no portable
    //Solucion usar malloc t_pthread y recien aniadir a lista
    }

    return NULL;
}

t_pcb* planificar_corto_plazo_segun_algoritmo(char* algoritmo){
    if(strcmp(algoritmo, "FIFO") == 0) {
        return planificar_corto_plazo_con_fifo();
    } else if(strcmp(algoritmo, "SJF") == 0) {
        return planificar_corto_plazo_con_sjf();
    } else if(strcmp(algoritmo, "SRT") == 0) {
        return planificar_corto_plazo_con_srt();
    } else return NULL;
}

t_pcb* planificar_corto_plazo_con_fifo(){
    pthread_mutex_lock(&mutex_ready);
    t_pcb* proceso = (t_pcb*)list_remove(cola_ready, 0);
    pthread_mutex_unlock(&mutex_ready);

    return proceso;
}


t_pcb* comparar_estimacion(t_pcb* a, t_pcb* b){
    t_pcb* proceso1 = (t_pcb*) a;
    t_pcb* proceso2 = (t_pcb*) b;
    return proceso1->estimacion_actual <= proceso2->estimacion_actual ? proceso1 : proceso2;
}

//SJF sin desalojo
//Shortest Job First - Trabajo más corto primero
t_pcb* planificar_corto_plazo_con_sjf(){

    pthread_mutex_lock(&mutex_ready);
    t_pcb* proceso = list_get_minimum(cola_ready, comparar_estimacion);

    //Se busca el indice de ese proceso en la lista
    t_list_iterator* iterador = list_iterator_create(cola_ready);
    int indice = -1;

    while (list_iterator_has_next(iterador)){
        void* elem = list_iterator_next(iterador);
        if (elem == proceso){
            indice = list_iterator_index(iterador);
            break;
        }
    }

    list_iterator_destroy(iterador);

    //Se remueve el proceso de la lista
    if(indice != -1){
        list_remove(cola_ready, indice);
    }
    pthread_mutex_unlock(&mutex_ready);

    return proceso;
}

//Notas:
//dentro de comparar estimacion
//caso de que hayan dos procesos ingresados al mismo tiempo con igual rafaga
//elijo el fifo
//esto esta dado por la naturaleza de insertar en lista

//SJF con desalojo
//SRT (Shortest Remaining Time) - Tiempo restante más corto

t_pcb* planificar_corto_plazo_con_srt(){
    return NULL;
}

void* ejecutar_proceso(void* parametros_a_castear){
//t_cpu_conexion* cpu, t_pcb* proceso, t_log* logger

    struct_parametros_ejecutar_proceso* parametros = (struct_parametros_ejecutar_proceso*)parametros_a_castear;

    log_debug(parametros->logger, "Ejecutando proceso <PID>: %d", parametros->proceso->pid);
    enviar_proceso_a_cpu(parametros->cpu, parametros->proceso);

    //if(motivo_desalojo != M_INIT_PROC){ Este es el que va. Por ahora comentado hasta haber implementado dump memory y quitar su recursividad
    //if(motivo_desalojo != M_INIT_PROC && motivo_desalojo == M_DUMP_MEMORY){
    if(parametros->proceso->bandera_init_proc == false){
        parametros->proceso->temporizador_exec_sjf = temporal_create();
    }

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

    if(pid != parametros->proceso->pid){
        log_error(parametros->logger, "Recibido un proceso (PID: %d) que no es el que se estaba ejecutando (PID: %d).", pid, parametros->proceso->pid);
        return NULL;
    }

    parametros->proceso->pc = pc;

    char* nombre_io = NULL;
    char* nombre_archivo = NULL;
    uint32_t tamanio_archivo = 0;
    int tiempo_uso;

    if (motivo_desalojo != SEGFAULT && motivo_desalojo != CONTINUE){
        log_info(parametros->logger, "## (%d) - Solicitó syscall: %s", parametros->proceso->pid, syscall_enum_to_string(motivo_desalojo));
    }

    switch (motivo_desalojo){
        case M_IO:
            nombre_io = (char*)list_get(datos, 3);
            tiempo_uso = atoi((char*)list_get(datos, 4));
            atender_peticion_IO(nombre_io, tiempo_uso, parametros);

            temporal_stop (parametros->proceso->temporizador_exec_sjf);
            double rafaga_real = temporal_gettime(parametros->proceso->temporizador_exec_sjf);
            //Calculo para la siguiente estimacion
            parametros->proceso->estimacion_actual = alfa * rafaga_real + (1 - alfa) * parametros->proceso->estimacion_actual;
            break;
        case M_INIT_PROC:
            nombre_archivo = (char*)list_get(datos, 3);
            tamanio_archivo = atoi((char*)list_get(datos, 4));
            crear_pcb(nombre_archivo, tamanio_archivo, parametros->logger);
            parametros->proceso->bandera_init_proc = true;
            //Para devolver el control a la CPU y seguir las instrucciones restantes
            ejecutar_proceso(parametros);
            break;
        case M_DUMP_MEMORY:
            encolar_en_blocked(parametros->proceso, parametros->logger, M_DUMP_MEMORY);
            //dump_memory(); //le paso el pid

            //cuando memoria finalice el bloqueo:
            //- caso exitoso, se manda a ready
            //- caso error, se manda a exit

            //Para recibir la respuesta se creara una conexion efimera a memoria e inic
            //pthread_t thread_dump;
            //pthread_create(&thread_dump, NULL, esperar_rta_thread_dump, (void*)parametros_thread_dump);
            //pthread_detach(thread_dump);

            //Hasta haber implementado la parte de memoria y creacion de archivo de dump, no creo desalojo y devuelvo control a cpu

            parametros->proceso->bandera_init_proc = true; //momentaneamente. quitar este y ejecutar_proceso dspues de implementar dump
            ejecutar_proceso(parametros);
            break;
        case M_EXIT:
            finalizar_proceso(parametros->logger, parametros->proceso->pid, parametros->cpu->socket);
            
            pthread_mutex_lock(&mutex_cpu_disponible);
            list_add(lista_cpus, parametros->cpu);
            pthread_mutex_unlock(&mutex_cpu_disponible);

            sem_post(&sem_cpu_disponible);

            break;
        default:
            log_error(parametros->logger, "El motivo de desalojo no es valido: %d", motivo_desalojo);
            finalizar_proceso(parametros->logger, parametros->proceso->pid, parametros->cpu->socket);
            break;
    }
    parametros->proceso->bandera_init_proc = false;

    list_destroy_and_destroy_elements(datos, free);
    eliminar_paquete(paquete);

    //free(parametros) //campos
    return NULL;
}

void atender_peticion_IO(char* ID_dispositivo, int tiempo_de_uso, struct_parametros_ejecutar_proceso* parametros)
{
    log_debug(logger_kernel, "- ID del dispositivo solicitado: %s", ID_dispositivo);
    log_debug(logger_kernel, "- Tiempo de uso solicitado: %d ms", tiempo_de_uso/1000);
    log_debug(logger_kernel, "- PID del proceso solicitante: %d", parametros->proceso->pid);

    t_peticion_IO* peticion = crear_peticion_IO(ID_dispositivo, tiempo_de_uso, parametros->proceso);
    t_dispositivo_IO* disp = buscar_dispositivo_por_ID(ID_dispositivo);

    if(disp == NULL)
    {
        log_warning(logger_kernel, "El dispositivo solicitado no existe.");
        finalizar_proceso(logger_kernel, parametros->proceso->pid, parametros->cpu->socket); // actualizo el proceso: lo mando a EXIT.
    }
    else if(disp->estado == OCUPADO)
    {
        log_info(logger_kernel, "El dispositivo solicitado existe pero esta OCUPADO.");
        encolar_en_blocked(parametros->proceso, logger_kernel, M_IO); // actualizo el proceso: lo mando a BLOCKED.
        list_add(disp->procesos_esperando, parametros->proceso); // actualizo el disp: agrego el proceso a su lista de procesos en espera.
    }
    else if(disp->estado == LIBRE)
    {
        log_info(logger_kernel, "El dispositivo solicitado existe y esta LIBRE.");
        encolar_en_blocked(parametros->proceso, logger_kernel, M_IO); // actualizo el proceso: lo mando a BLOCKED.
        disp->proceso_ejecutando = peticion->proceso_solicitante; // actualizo el disp: le apunto al proceso su 'proceso en ejecucion'.

        pthread_mutex_lock(&mutex_peticiones_IO);
	    list_add(peticiones_IO, peticion);
	    pthread_mutex_unlock(&mutex_peticiones_IO);

        sem_post(&hay_peticion_IO);
    } 
}
// Al recibir la señal de NUEVA PETICION, el manejador de peticiones deberia buscar la ultima peticion de la lista (y hacer lo que corresponda).

// -------------------------------------------------------------------------------------------------------------------------------------
// ---------------------- Recepcion de mensajes de NUEVA CONEXION, FIN DE IO y DESCONEXION de dispositivos de IO -----------------------
// -------------------------------------------------------------------------------------------------------------------------------------

int lanzar_manejador_mensajes_IO()
{
    pthread_t manejador_mensajes_IO;
	int res_create = pthread_create(&manejador_mensajes_IO, NULL, atender_mensajes_IO, NULL);
	if(res_create != 0)
	{
		log_error(logger_kernel, "Error de pthread_create() (%s).", strerror(res_create));
		return -1;
	}
	int res_detach = pthread_detach(manejador_mensajes_IO);
	if(res_detach != 0)
	{
		log_error(logger_kernel, "Error de pthread_detach() (%s).", strerror(res_detach));
		return -1;
	}
	return 0;
}

void* atender_mensajes_IO(void* arg)
{
	while(true)
	{
		sem_wait(&hay_mensaje_IO);

        pthread_mutex_lock(&mutex_mensajes_IO);
		t_mensaje_IO* mensaje = list_remove(mensajes_IO, list_size(mensajes_IO)-1); // creo una copia local al ultimo mensaje y lo quito de la lista.
		pthread_mutex_unlock(&mutex_mensajes_IO);

        log_debug(logger_kernel, "Encontre un mensaje pendiente:");
        log_debug(logger_kernel, "- mensaje: %p", mensaje);
        log_debug(logger_kernel, "- mensaje->codigo: %d", mensaje->codigo_mensaje);
        log_debug(logger_kernel, "- mensaje->ID_disp: %s\n", mensaje->ID_dispositivo);

        t_dispositivo_IO* disp = buscar_dispositivo_por_ID(mensaje->ID_dispositivo); // creo una copia local al disp remitente (NO LIBERAR).

        log_debug(logger_kernel, "Recupere el dispositivo remitente:");
        log_debug(logger_kernel, "- disp: %p", disp);
        log_debug(logger_kernel, "- disp->ID: %s", disp->ID);
        log_debug(logger_kernel, "- disp->fd_conex: %d", disp->fd_conexion);

        switch(mensaje->codigo_mensaje)
        {
            case FIN_DE_IO:
                // actualizar proceso: pasarlo a READY y continuar con su ejecucion.
                log_info(logger_kernel, "## (%d) finalizó IO y pasa a READY.", disp->proceso_ejecutando->pid);
                // actualizar dispositivo: si su cola de procesos esperando no esta vacia, quitar el primero y mandarlo a proceso en ejecucion.

                break;

            case DESCONEXION:
                // actualizar proceso: si el disp tiene un proceso en ejecucion, pasarlo a EXIT y finalizarlo.
                // revisar si hay otras instancias del mismo disp y transferirles la cola de procesos en espera, si la hubiera.

                pthread_mutex_lock(&mutex_dispositivos_IO);
                list_remove_element(dispositivos_IO, disp); // quito el disp remitente de la lista de dispositivos (pero sigo teniendo la copia).
                pthread_mutex_unlock(&mutex_dispositivos_IO);
                
                // libero todos sus campos menos el del proceso (para no perder los datos):

                // cerrar_socket(disp->fd_conexion, logger_kernel);
                // list_destroy(disp->procesos_esperando);
                // free(disp->ID);
                // free(disp);

                mostrar_dispositivos();
                break;
                
            case NUEVA_CONEXION:
                // revisar si hay otra instancia del mismo disp y transferirle el primero de la cola de procesos en espera, si la hubiera.
                mostrar_dispositivos();
                break;

            default:
                log_error(logger_kernel, "El mensaje contiene un codigo desconocido.");
                break;
        }
	}
	return NULL;
}
// Poscondicion:

void dump_memory(){}

void finalizar_proceso(t_log* logger, int pid, int socket_cpu){

    log_trace(logger_kernel, "Inicio de comunicacion con Memoria.");
	int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_kernel);
    hs_client_to_module_valid(fd_conexion_memoria, HSKERNEL, HSMEMORIA, logger_kernel);

    t_package* paquete_peticion = crear_paquete(FINALIZAR_PROCESO, buffer_vacio());
    agregar_a_paquete(paquete_peticion, &pid, sizeof(uint32_t));
    enviar_paquete(paquete_peticion, fd_conexion_memoria);

    eliminar_paquete(paquete_peticion);

    t_package* paquete_respuesta = recibir_paquete(fd_conexion_memoria);
    op_code code_respuesta = paquete_respuesta->codigo_operacion;

    if(code_respuesta == OK_MEMORIA){
        t_pcb* proceso_a_finalizar = buscar_proceso_por_pid(pid);
        //Loguear cambio de estado
        //proceso_a_finalizar->estado = EXIT; Si bien esto es medio redundante porque a continuacion lo libero, seria lo correcto
        //aniadir proceso a cola_exit ?Necesario?

        log_info(logger, "## (%d) - Finaliza el proceso", proceso_a_finalizar->pid);

        //Desencolar proceso de todas las colas
        desencolar_proceso_de_donde_este(proceso_a_finalizar);
        //liberar pcb
        free(proceso_a_finalizar->archivo);
        free(proceso_a_finalizar);

        sem_post(&sem_nuevo_proceso_o_finalizado);
    }

    eliminar_paquete(paquete_respuesta);
    close(fd_conexion_memoria);

}
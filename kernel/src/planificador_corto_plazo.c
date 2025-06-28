#include "planificador_mediano_plazo.h"
#include "planificador_corto_plazo.h"
#include "comunicacion_con_io.h"

pthread_t thr_ejecucion_por_cpu;
t_list* lista_hilos_ejecucion = NULL;
t_list* lista_cpus = NULL;

void* ejecutar_planificador_corto_plazo(void* parametros_a_castear){
struct_parametros_planificador_corto_plazo* parametros = (struct_parametros_planificador_corto_plazo*)parametros_a_castear;
   while(1){

    sem_wait(&sem_nuevo_proceso_en_ready);
    sem_wait(&sem_cpu_disponible);

    //log_warning(logger_kernel, "Hola encontre un proceso en READY.");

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

    log_debug(parametros->logger, "Ejecutando proceso %d.", parametros->proceso->pid);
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
            tiempo_uso = atoi((char*)list_get(datos, 4)); // en milisegundos.
            atender_peticion_IO(nombre_io, tiempo_uso, parametros->proceso->pid);
            cargar_cpu_disponible(parametros->cpu);
            sem_post(&sem_cpu_disponible);
            //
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
            finalizar_proceso_modificado(parametros->logger, parametros->proceso->pid);
            cargar_cpu_disponible(parametros->cpu);
            sem_post(&sem_cpu_disponible);
            break;
        default:
            log_error(parametros->logger, "El motivo de desalojo no es valido: %d", motivo_desalojo);
            finalizar_proceso_modificado(parametros->logger, parametros->proceso->pid);
            break;
    }
    parametros->proceso->bandera_init_proc = false;

    list_destroy_and_destroy_elements(datos, free);
    eliminar_paquete(paquete);

    //free(parametros) //campos
    return NULL;
}

void atender_peticion_IO(char* ID_dispositivo, int tiempo_de_uso, int pid)
{
    t_pcb* proceso = buscar_proceso_por_pid(pid);
    t_dispositivo_IO* disp = buscar_dispositivo_por_ID(ID_dispositivo);
    if(!disp)
    {
        log_debug(logger_kernel, "El dispositivo solicitado no existe. Finalizando proceso.");
        finalizar_proceso_modificado(logger_kernel, proceso->pid);
        return;
    }
    t_peticion_IO* peticion = crear_peticion_IO(ID_dispositivo, tiempo_de_uso, pid);
    switch(disp->estado)
    {
        case LIBRE:
            log_debug(logger_kernel, "El dispositivo solicitado existe y esta LIBRE. Cargando peticion.");

            cargar_peticion_IO(peticion);
            imprimir_peticion(peticion); // debug.

            encolar_en_blocked(proceso, logger_kernel, M_IO);
            imprimir_proceso(proceso); // debug.

            poner_a_ejecutar(disp, proceso->pid);
            imprimir_dispositivo(disp); // debug.

            sem_post(&hay_peticion_IO);
            break;

        case OCUPADO:
            log_debug(logger_kernel, "El dispositivo solicitado existe pero esta OCUPADO. Cargando peticion pendiente.");

            cargar_peticion_pendiente(peticion);
            imprimir_peticion(peticion); // debug.
            
            encolar_en_blocked(proceso, logger_kernel, M_IO);
            imprimir_proceso(proceso); // debug.

            poner_en_cola_de_espera(disp, proceso->pid);
            imprimir_dispositivo(disp); // debug.
            break;

        default:
            log_error(logger_kernel, "El dispositivo solicitado existe pero su estado actual es desconocido.");
            break;
    }
}
// Poscondicion: segun disponibilidad del disp solicitado, el proceso pasa a EXIT o BLOCKED y se carga una nueva peticion (actual o en pendientes).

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
		t_mensaje_IO* mensaje = list_remove(mensajes_IO, list_size(mensajes_IO)-1);
		pthread_mutex_unlock(&mutex_mensajes_IO);

        t_dispositivo_IO* disp = buscar_dispositivo_por_ID(mensaje->ID_dispositivo);
        
        switch(mensaje->codigo_mensaje)
        {
            case FIN_DE_IO:
                log_debug(logger_kernel, "Atendiendo mensaje de FIN DE IO.");

                t_pcb* proceso = buscar_proceso_por_pid(disp->PID_ejecutando);
                if(!proceso)
                {
                    log_error(logger_kernel, "El proceso asociado (%d) no existe en el sistema.", disp->PID_ejecutando);
                    break;
                }
                if(proceso->estado == SUSP_BLOCKED)
                {
                    log_debug(logger_kernel, "El proceso estaba en SUSP_BLOCKED. Avisando al plani de mediano plazo.");
                    cargar_suspendido_que_finalizo_IO(proceso);
                    sem_post(&hay_suspendido_que_finalizo_IO);
                }
                else
                {
                    log_info(logger_kernel, "## (%d) finalizó IO y pasa a READY.", proceso->pid);
                    desencolar_proceso_de_donde_este(proceso);
                    encolar_en_ready(proceso);
                    imprimir_proceso(proceso); // debug.

                    sem_post(&sem_nuevo_proceso_en_ready); // si la cpu está disponible, va a seguir ejecutando.
                }
                if(list_is_empty(disp->PIDs_esperando))
                {
                    disp->PID_ejecutando = -1;
                    disp->estado = LIBRE;
                    imprimir_dispositivo(disp); // debug.
                }
                else
                {
                    log_debug(logger_kernel, "El disp tenia otros procesos esperando. Enviando a ejecutar el primero en cola.");
                    int primero_en_cola = (*(int*)(list_remove(disp->PIDs_esperando, 0)));
	                poner_a_ejecutar(disp, primero_en_cola);
                    atender_peticion_pendiente(disp->PID_ejecutando);

                    imprimir_proceso(buscar_proceso_por_pid(disp->PID_ejecutando)); // debug.
                    imprimir_dispositivo(disp); // debug.
                }
                destruir_mensaje_IO(mensaje);
                break;

            case NUEVA_CONEXION:
                log_debug(logger_kernel, "Atendiendo mensaje de NUEVA CONEXION.");

                t_dispositivo_IO* instancia_anterior = buscar_otra_instancia(disp);
                if(instancia_anterior != NULL && !list_is_empty(instancia_anterior->PIDs_esperando))
                {
                    log_debug(logger_kernel, "Hay una instancia anterior con procesos esperando. Transfiriendo el primero en cola.");

                    int primero_en_cola = *(int*)(list_remove(instancia_anterior->PIDs_esperando, 0));
	                poner_a_ejecutar(disp, primero_en_cola);
                    atender_peticion_pendiente(disp->PID_ejecutando);
                }
                mostrar_dispositivos(); // debug.
                destruir_mensaje_IO(mensaje);
                break;

            case DESCONEXION:
                log_debug(logger_kernel, "Atendiendo mensaje de DESCONEXION.");

                if((buscar_proceso_por_pid(disp->PID_ejecutando)) != NULL)
                {
                    log_debug(logger_kernel, "El disp tenia un proceso ejecutando. Finalizando proceso.");
                    finalizar_proceso_modificado(logger_kernel, disp->PID_ejecutando);
                }
                if(!list_is_empty(disp->PIDs_esperando))
                {
                    log_debug(logger_kernel, "El disp tenia procesos en espera.");
                    t_dispositivo_IO* otra_instancia = buscar_otra_instancia(disp);
                    if(otra_instancia)
                    {
                        log_debug(logger_kernel, "Hay otra instancia del mismo disp. Transfiriendo procesos en cola de espera.");
                        transferir_procesos_en_espera(disp, otra_instancia);
                    }
                    else
                    {
                        log_debug(logger_kernel, "No hay otras instancias del mismo disp. Finalizando procesos en cola de espera.");
                        finalizar_procesos_en_espera(disp);
                    }
                }
                quitar_dispositivo(disp);
                destruir_dispositivo(disp);
                mostrar_dispositivos(); // debug.
                destruir_mensaje_IO(mensaje);
                break;

            default:
                log_error(logger_kernel, "Codigo de mensaje desconocido.");
                destruir_mensaje_IO(mensaje);
                break;
        }
	}
	return NULL;
}

void atender_peticion_pendiente(int pid)
{
    t_peticion_IO* peticion = buscar_peticion_pendiente(pid);
    if(!peticion)
    {
        log_error(logger_kernel, "No se pudo atender la peticion pendiente asociada al PID ingresado (la peticion no existe).");
        return;
    }
    quitar_peticion_pendiente(peticion);
    cargar_peticion_IO(peticion);
    sem_post(&hay_peticion_IO);
}

// Ali: agrego esta version temporalmente para no quitar la anterior.
void finalizar_proceso_modificado(t_log* logger, int pid)
{
    t_pcb* proceso = buscar_proceso_por_pid(pid);
    if(!proceso)
    {
        log_error(logger, "No se encontro ningun proceso en el sistema con ese PID.");
        return;
    }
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
        desencolar_proceso_de_donde_este(proceso);
        proceso->estado = EXIT; // por ahora es trivial.
        
        log_info(logger, "## (%d) - Finaliza el proceso", proceso->pid);
        destruir_peticion_pendiente(proceso->pid);
        quitar_de_existentes_en_sistema(proceso);
        mostrar_existentes_en_sistema(); // para debug.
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


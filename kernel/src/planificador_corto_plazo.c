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

//SJF con desalojo
//Shortest Job First - Trabajo más corto primero
t_pcb* planificar_corto_plazo_con_sjf(){
    return NULL;
}

//SJF sin desalojo
//SRT (Shortest Remaining Time) - Tiempo restante más corto
t_pcb* planificar_corto_plazo_con_srt(){
    return NULL;
}

void* ejecutar_proceso(void* parametros_a_castear){
//t_cpu_conexion* cpu, t_pcb* proceso, t_log* logger

    struct_parametros_ejecutar_proceso* parametros = (struct_parametros_ejecutar_proceso*)parametros_a_castear;

    log_debug(parametros->logger, "Ejecutando proceso <PID>: %d", parametros->proceso->pid);
    enviar_proceso_a_cpu(parametros->cpu, parametros->proceso);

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
            peticion_IO(nombre_io, tiempo_uso);
            //Para devolver el control a la CPU y seguir las instrucciones restantes
            ejecutar_proceso(parametros);
            break;
        case M_INIT_PROC:
            nombre_archivo = (char*)list_get(datos, 3);
            tamanio_archivo = atoi((char*)list_get(datos, 4));
            crear_pcb(nombre_archivo, tamanio_archivo, parametros->logger);
            //Para devolver el control a la CPU y seguir las instrucciones restantes
            ejecutar_proceso(parametros);
            break;
        case M_DUMP_MEMORY:
            encolar_en_blocked(parametros->proceso, parametros->logger, M_DUMP_MEMORY);
            //dump_memory(); //le paso el pid

            //cuando memoria finalize el bloqueo:
            //- caso exitoso, se manda a ready
            //- caso error, se manda a exit

            //Para recibir la respuesta se creara una conexion efimera a memoria e inic
            //pthread_t thread_dump;
            //pthread_create(&thread_dump, NULL, esperar_rta_thread_dump, (void*)parametros_thread_dump);
            //pthread_detach(thread_dump);

            //Hasta haber implementado la parte de memoria y creacion de archivo de dump, no creo desalojo y devuelvo control a cpu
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

    list_destroy_and_destroy_elements(datos, free);
    eliminar_paquete(paquete);

    //free(parametros) //campos
    return NULL;
}

void peticion_IO(char* nombre_dispositivo, int tiempo_uso)
{
    printf("\nSe solicito usar el dispositivo '%s'.\n", nombre_dispositivo);
    t_dispositivo_IO* dispositivo = buscar_dispositivo_por_ID(nombre_dispositivo);

    printf("\nLista de dispositivos de IO conectados:\n");
	list_iterate(dispositivos_IO, imprimir_dispositivo);

    if(dispositivo == NULL){
        //finalizar_proceso(parametros->logger, parametros->proceso->pid, parametros->cpu->socket);
        printf("\nEntre por 'no existe el dispositivo'.\n\n");
    }
    else if(dispositivo->estado == OCUPADO)
    {
        //encolar_en_blocked(parametros->proceso, parametros->logger, M_IO);
        //list_add(dispositivo->procesos_esperando, parametros->proceso);
        printf("\nEntre por 'existe y esta ocupado'.\n\n");
    }
    else if(dispositivo->estado == LIBRE)
    {
        //encolar_en_blocked(parametros->proceso, parametros->logger, M_IO);
        printf("\nEntre por 'existe y esta libre'.\n\n");
        //enviar_peticion_io_al_manejador(nombre_dispositivo, tiempo_uso, fd_socket);
    }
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

t_dispositivo_IO* buscar_dispositivo_por_ID(char* id_buscado)
{
    t_dispositivo_IO* dispositivo_buscado = NULL;
    for (int i = 0; i < list_size(dispositivos_IO); i++)
    {
        dispositivo_buscado = (t_dispositivo_IO*)list_get(dispositivos_IO, i);
        if (dispositivo_buscado != NULL && !strcmp(dispositivo_buscado->ID,id_buscado))
            return dispositivo_buscado;
    }
    return NULL;
}
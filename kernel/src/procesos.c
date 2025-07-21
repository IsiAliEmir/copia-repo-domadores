#include "procesos.h"

int pid_counter = 0; //Funcion crear_pcb modifica la variable global con cada nuevo pcb?

t_list* cola_new = NULL;
t_list* cola_susp_ready = NULL;
t_list* cola_ready = NULL;
t_list* cola_blocked = NULL;
t_list* cola_susp_blocked = NULL;
t_list* cola_exec = NULL; //me sirve para algoritmo srt, saber que procesos estan ejecutando y podria desalojar
t_list* procesos_existentes_en_sistema = NULL;


//Semaforos para mutua exclusion al compartir las listas (recurso comapartido)
pthread_mutex_t mutex_new;
pthread_mutex_t mutex_susp_ready;
pthread_mutex_t mutex_ready;
pthread_mutex_t mutex_blocked;
pthread_mutex_t mutex_susp_blocked;
pthread_mutex_t mutex_exec;
pthread_mutex_t mutex_cpu_disponible;
pthread_mutex_t mutex_cpus_interrupt;

//Semaforos para indicar coordinar tareas. Si hay o no en las listas. Nota: inicializar en 0 al usarlos en main
sem_t sem_nuevo_proceso_o_finalizado;
sem_t sem_nuevo_proceso_en_ready;
sem_t sem_nuevo_proceso_bloqueado;
sem_t sem_cpu_disponible;
sem_t sem_check_srt; //cada vez que ingresa un proceso a la cola ready y a la vez no hay cpus libres, se evalua si se desaloja o no de cpu

//Cada proceso (pcb) debe ser un nodo ya que es lo que se aniade con list_add en cada lista
t_pcb* crear_pcb(char* archivo, int tamanio, t_log* logger){
    t_pcb *pcb = malloc(sizeof(t_pcb));
    pcb->pid = pid_counter;
    pcb->pc = 0;
    pcb->archivo = string_duplicate(archivo);
    pcb->tamanio = tamanio;
    pcb->estado = NEW;
    pcb->motivo_bloqueo = NONE;

    pcb->temporizador_new = temporal_create();
    pcb->metrica_veces_en_new = 1;
    pcb->metrica_tiempo_en_new = 0;
    encolar_en_new(pcb, logger);
    list_add(procesos_existentes_en_sistema, pcb); //Lista auxiliar de todos los procesos en sistema

    pcb->temporizador_ready = NULL;
    pcb->metrica_tiempo_en_ready = 0;
    pcb->metrica_veces_en_ready = 0;

    pcb->temporizador_exec = NULL; // sirve diferenciar del srt?
    pcb->metrica_tiempo_en_exec = 0;
    pcb->metrica_veces_en_exec = 0;

    pcb->temporizador_blocked = NULL;
    pcb->metrica_tiempo_en_blocked = 0;
    pcb->metrica_veces_en_blocked = 0;

    pcb->temporizador_susp_blocked = NULL;
    pcb->metrica_tiempo_en_susp_blocked = 0;
    pcb->metrica_veces_en_susp_blocked = 0;

    pcb->temporizador_susp_ready = NULL;
    pcb->metrica_tiempo_en_susp_ready = 0;
    pcb->metrica_veces_en_susp_ready = 0;

    pcb->metrica_veces_en_exit = 0;

    pcb->temporizador_exec_sjf = NULL;
    pcb->estimacion_actual = alfa * 0 + (1 - alfa) * estimacion_inicial;
    pcb->bandera_init_proc = false;

    pid_counter++;
    mostrar_existentes_en_sistema(); // lo agrego para debug.
    return pcb;
}

void liberar_pcb(t_pcb* proceso){
    if (proceso == NULL) return;

    if (proceso->archivo != NULL) {
        free(proceso->archivo);
    }

    /* check
    if (proceso->temporal != NULL) {
        free(pcb->temporal);
    }*/

    free(proceso);
}

//Buscar pcb en lista procesos_existentes_en_sistema
t_pcb* buscar_proceso_por_pid(uint32_t pid){
    t_pcb* proceso_buscado = NULL;
    for (int i = 0; i < list_size(procesos_existentes_en_sistema); i++){
        proceso_buscado = (t_pcb*)list_get(procesos_existentes_en_sistema, i); //casteo a pcb porque devuelve un void*. Uno a uno obtengo con list_get. Aquel que su pid coincida con el pid buscado, lo retorno
        if (proceso_buscado != NULL && proceso_buscado->pid == pid){
            return proceso_buscado;
        }
    }
    return NULL;
}

//Envio un proceso serializado con pid, ruta de archivo y tamanio a memoria. Memoria me responde en el return si puede crear el proceso o no
op_code pedir_crear_proceso_en_memoria(t_pcb* proceso_a_crear){
    
    log_trace(logger_kernel, "Inicio de comunicacion con Memoria.");
	int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_kernel);
    hs_client_to_module_valid(fd_conexion_memoria, HSKERNEL, HSMEMORIA, logger_kernel);

    //t_pcb* proceso = buscar_proceso_por_pid(proceso_a_crear->pid);
    //comente esta linea de arriba por la funcion buscar_proceso_por_id() estaba rompiendo momentaneamente
    //reemplaze proceso por proceso_a_crear

    //t_package* paquete_envio = crear_paquete(CREAR_PROCESO, buffer_vacio());
    t_package* paquete_envio = crear_paquete(CREAR_PROCESO, buffer_vacio()); //Memoria sabra que hacer con el codigo de operacion HSKERNEL. Esto le permite distinguir una solicitud de kernel y de cpu

    agregar_a_paquete(paquete_envio, &(proceso_a_crear->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete_envio, &(proceso_a_crear->tamanio), sizeof(uint32_t));
    agregar_a_paquete(paquete_envio, proceso_a_crear->archivo, string_length(proceso_a_crear->archivo) + 1);
    enviar_paquete(paquete_envio, fd_conexion_memoria);

    eliminar_paquete(paquete_envio);

    t_package* paquete_respuesta = recibir_paquete(fd_conexion_memoria);
    op_code codigo_operacion = paquete_respuesta->codigo_operacion;

    eliminar_paquete(paquete_respuesta);
    close(fd_conexion_memoria);
    return codigo_operacion;
}
//Kernel envia en un send()
//-TAMANIO PID
//-PID
//-TAMANIO RUTA
//-RUTA DEL ARCHIVO
//-TAMANIO DE TAMANIO
//-TAMANIO

char* obtener_estado_proceso(t_estado estado){
    char *estado_str; //Chequear liberacion memoria. Supuestamente al ser una funcion, el espacio asignado se destruye solo al final
    switch (estado){
        case NEW:
            estado_str = "NEW";
            break;
        case READY:
            estado_str = "READY";
            break;
        case EXEC:
            estado_str = "EXEC";
            break;
        case BLOCKED:
            estado_str = "BLOCKED";
            break;
        case SUSP_BLOCKED:
            estado_str = "SUSP_BLOCKED";
            break;
        case SUSP_READY:
            estado_str = "SUSP_READY";
            break;
        case EXIT:
            estado_str = "EXIT";
            break;
    }
    return estado_str;
}

//Funcion para logs. Devuelve un string a partir del codigo de operacion
char* obtener_codigo_operacion_en_string(op_code codigo_operacion){
    char *cod_op;
    switch (codigo_operacion){
        case CREAR_PROCESO:
            cod_op = "CREAR_PROCESO";
            break;
        //case FIN_PROCESO:
        //    cod_op = "FIN_PROCESO";
        //    break;
        default:
            break;
    }
    return cod_op;
}

//encolar_en_ready implementado directamente sobre el algoritmo de corto plazo
//Ali agrego uno abajo

void encolar_en_new(t_pcb* proceso, t_log* logger){
    proceso->estado = NEW;
    //proceso->temporal = temporal_create(); //Validar si es NULL
    pthread_mutex_lock(&mutex_new);
    list_add(cola_new, proceso);
    pthread_mutex_unlock(&mutex_new);
    //log_info(logger, "Proceso de PID: %d - Estado: %s", proceso->pid, obtener_estado_proceso(proceso->estado));
    log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", proceso->pid);
    sem_post(&sem_nuevo_proceso_o_finalizado);
}

void encolar_en_ready(t_pcb* proceso)
{
    if(!proceso)
    {
        log_error(logger_kernel, "No se pudo encolar en READY (el proceso no existe).");
        return;
    }
    proceso->estado = READY;
    pthread_mutex_lock(&mutex_ready);
    list_add(cola_ready, proceso);
    pthread_mutex_unlock(&mutex_ready);
}
//Log desacoplado
// Nota: dejo el sem_post(&sem_nuevo_proceso_en_ready) desacoplado para mayor flexibilidad.
//TODO
//Cuidado, hacer tambien if(strcmp(algoritmo_corto_plazo, "SRT") == 0){ sem_post(&sem_check_srt); }

void encolar_en_susp_ready(t_pcb* proceso)
{
    if(!proceso)
    {
        log_error(logger_kernel, "No se pudo encolar en SUSP_READY (el proceso no existe).");
        return;
    }
    proceso->estado = SUSP_READY;
    pthread_mutex_lock(&mutex_susp_ready);
    list_add(cola_susp_ready, proceso);
    pthread_mutex_unlock(&mutex_susp_ready);
}
// Nota: dejo el sem_post(&nuevo_proceso_en_susp_ready) desacoplado para mayor flexibilidad.

// DEPRECADO
// void encolar_en_susp_ready_test(t_pcb* proceso){
//     proceso->estado = SUSP_READY;
//     //proceso->temporal = temporal_create(); //Validar si es NULL
//     pthread_mutex_lock(&mutex_susp_ready);
//     list_add(cola_susp_ready, proceso);
//     pthread_mutex_unlock(&mutex_susp_ready);
//     //log_info(logger_kernel, "Proceso de PID: %d - Estado: %s", proceso->pid, obtener_estado_proceso(proceso->estado));
//     //solo mantengo este log de abajo x ahora para los tests
//     log_info(logger_kernel, "## (%d) Se crea el proceso - Estado: SUSP_READY", proceso->pid);
//     sem_post(&sem_nuevo_proceso_o_finalizado);
// }

void encolar_en_blocked(t_pcb* proceso, t_log* logger, t_motivo_desalojo motivo_bloqueo)
{
    if(!proceso)
    {
        log_error(logger_kernel, "No se pudo encolar en BLOCKED (el proceso no existe).");
        return;
    }
    log_info(logger,"## (%d) Pasa del estado %s al estado BLOCKED", proceso->pid, obtener_estado_proceso(proceso->estado));
    proceso->estado = BLOCKED;
    proceso->motivo_bloqueo = motivo_bloqueo;
    pthread_mutex_lock(&mutex_blocked);
    list_add(cola_blocked, proceso);
    pthread_mutex_unlock(&mutex_blocked);
}
// Nota: dejo el sem_post(&nuevo_proceso_en_blocked) desacoplado para mayor flexibilidad.

void encolar_en_susp_blocked(t_pcb* proceso)
{
    if(!proceso)
    {
        log_error(logger_kernel, "No se pudo encolar en SUSP_BLOCKED (el proceso no existe).");
        return;
    }
    proceso->estado = SUSP_BLOCKED;
    pthread_mutex_lock(&mutex_susp_blocked);
    list_add(cola_susp_blocked, proceso);
    pthread_mutex_unlock(&mutex_susp_blocked);
}

//me sirve que exec sea una lista para el algoritmo srt, saber que procesos estan ejecutando y podria desalojar
void encolar_en_exec(t_pcb* proceso, t_log* logger){
    log_info(logger,"## (%d) Pasa del estado %s al estado EXEC", proceso->pid, obtener_estado_proceso(proceso->estado)); //BLOCKED
    proceso->estado = EXEC;
    pthread_mutex_lock(&mutex_exec);
    list_add(cola_exec, proceso);
    pthread_mutex_unlock(&mutex_exec);
}

//La funcion finalizar_proceso() no se utiliza solamente en M_EXIT. Por ej tmb se usa en M_IO en un caso,
//por lo que se desencolara al proceso en diferentes estados
void desencolar_de_donde_este(t_pcb* proceso){
    switch (proceso->estado){
        case NEW:
            pthread_mutex_lock(&mutex_new);
            list_remove_element(cola_new, proceso);
            pthread_mutex_unlock(&mutex_new);
        case READY:
            pthread_mutex_lock(&mutex_ready);
            list_remove_element(cola_ready, proceso);
            pthread_mutex_unlock(&mutex_ready);
            break;
        case SUSP_READY:
            pthread_mutex_lock(&mutex_susp_ready);
            list_remove_element(cola_susp_ready, proceso);
            pthread_mutex_unlock(&mutex_susp_ready);
            break;
        case BLOCKED:
            pthread_mutex_lock(&mutex_blocked);
            list_remove_element(cola_blocked, proceso);
            pthread_mutex_unlock(&mutex_blocked);
            break;
        case SUSP_BLOCKED:
            pthread_mutex_lock(&mutex_susp_blocked);
            list_remove_element(cola_susp_blocked, proceso);
            pthread_mutex_unlock(&mutex_susp_blocked);
            break;
        case EXEC:
            pthread_mutex_lock(&mutex_exec);
            list_remove_element(cola_exec, proceso);
            pthread_mutex_unlock(&mutex_exec);
            break;
        case EXIT:
            break;
        default:
            break;
    }
}

void quitar_de_existentes_en_sistema(t_pcb* proceso)
{
    if(!proceso)
    {
        log_error(logger_kernel, "No se pudo quitar el proceso del sistema (no existe).");
        return;
    }
    bool removido = list_remove_element(procesos_existentes_en_sistema, proceso);
    if(!removido) log_error(logger_kernel, "El proceso no estaba en la lista de existentes en sistema."); // para debug.
}
// TODO: liberar los PCBs al eliminarlos del sistema?

// Solo para testear
// t_pcb* crear_pcb_desde_susp_ready(char* archivo, int tamanio, t_log* logger){
//     t_pcb* pcb = malloc(sizeof(t_pcb));
//     pcb->pid = pid_counter;
//     pcb->pc = 0;
//     pcb->archivo = string_duplicate(archivo);
//     pcb->tamanio = tamanio;
//     pcb->estado = SUSP_READY;
//     //pcb->temporal = NULL;
//     pcb->motivo_bloqueo = NONE;

//     pid_counter++;
//     encolar_en_susp_ready_test(pcb);
//     list_add(procesos_existentes_en_sistema, pcb); //Lista auxiliar de todos los procesos en sistema
//     return pcb;
// }

void mostrar_cola_ready()
{
	if(list_is_empty(cola_ready))
	{
		log_debug(logger_kernel, "No hay procesos en READY.");
		return;
	}
	log_debug(logger_kernel, "Procesos en READY:");
	list_iterate(cola_ready, imprimir_proceso);
}

void mostrar_cola_blocked()
{
	if(list_is_empty(cola_blocked))
	{
		log_debug(logger_kernel, "No hay procesos en BLOCKED.");
		return;
	}
	log_debug(logger_kernel, "Procesos en BLOCKED:");
	list_iterate(cola_blocked, imprimir_proceso);
}

void mostrar_existentes_en_sistema()
{
	if(list_is_empty(procesos_existentes_en_sistema))
	{
		log_debug(logger_kernel, "No hay procesos en el sistema.");
		return;
	}
	log_debug(logger_kernel, "Procesos en el sistema:");
	list_iterate(procesos_existentes_en_sistema, imprimir_proceso);
}

void imprimir_proceso(void* ptr)
{
	t_pcb* proceso = (t_pcb*)ptr;
    if(!proceso)
    {
        log_error(logger_kernel, "El proceso no existe.");
        return;
    }
	//log_debug(logger_kernel, "- proceso: %p", proceso);
	log_debug(logger_kernel, "- PID: %d", proceso->pid);
    log_debug(logger_kernel, "- estado: %s", obtener_estado_proceso(proceso->estado));
	log_debug(logger_kernel, "----------------------------");
}
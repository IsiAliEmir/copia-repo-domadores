#include <utils/utils.h>
#include <utils/structsHS.h>
#include <utils/serializar_mensajes.h>
#include "proceso_en_memoria.h"

#include <sys/types.h>
//tiene ssize_t

//#include "../../utils/src/utils/serializar_mensajes.h"
//PASAR TODOS ESTOS INCLUDE, PROTOTIPOS Y VARIABLES A MAIN.H

// -------------------------------------------------------
// Variables globales y prototipos de funciones (memoria_utils.h)
// -------------------------------------------------------

t_log* logger_memoria;
t_config* config_memoria;
char* puerto_escucha;
int tam_memoria; //LO NECESITO COMO INT PARA COMPARAR
char* tam_pagina;
char* cantidad_niveles;
char* retardo_memoria;
char* path_swapfile;
char* retard_swap;
char* log_level;
char* dump_path;
char* path_instrucciones;

void crear_logger_memoria(void);
void crear_config_memoria(void);
void extraer_parametros_memoria(void);
void esperar_saludo(int, t_log*); 

/*------------------------Mauri------------------------*/

int server_socket = -1; // Socket del servidor
bool aceptar_clientes = true;

pthread_t thr_server; // Hilo principal del servidor. Ncesario ya que en el main de memoria se hacen otras cosas ademas de solo escuchar.
pthread_t thr_server_conn; // Hilo para manejar conexiones individuales de clientes
t_client_connection *connection_info = NULL;

int hs_server_to_module_get_type(int, hs_code, t_log*);
void* comenzar_servidor_escucha();
void* procesar_cliente(void*);

void procesar_peticion_kernel(int);
void peticion_para_crear_proceso(t_package*, int);
op_code verificar_espacio_para_el_proceso(int, t_log*);

/*------------------------Mauri------------------------*/

int main(){
	crear_logger_memoria();
    crear_config_memoria();
    extraer_parametros_memoria();

	log_info(logger_memoria, "Inicio de Memoria.");

    pthread_create(&thr_server, 0, comenzar_servidor_escucha, NULL);

    //pthread_join(thr_server_conn, NULL); Hago detach en el hilo individual del cpu/kernel?
    pthread_join(thr_server, NULL);

    /*
	close(fd_escucha); // cierro socket de escucha.

	log_info(logger_memoria, "Fin de Memoria.");
    log_destroy(logger_memoria);
    config_destroy(config_memoria);*/
	return EXIT_SUCCESS;
}


// -------------------------------------------------------
// Cuerpo de funciones auxiliares (memoria_utils.c)
// -------------------------------------------------------

void crear_logger_memoria(){
    if((logger_memoria = log_create("memoria.log", "MEMORIA", true, LOG_LEVEL_TRACE)) == NULL){
        printf("Error. No se pudo crear el logger.");
        abort();
    }
}

void crear_config_memoria(){
    if((config_memoria = config_create("./memoria.config")) == NULL){ // ejecutar desde /src.
        log_error(logger_memoria, "Error. No se pudo crear el config.");
        abort();
    }
}

void extraer_parametros_memoria(){
    puerto_escucha = config_get_string_value(config_memoria, "PUERTO_ESCUCHA");
    tam_memoria = config_get_int_value(config_memoria, "TAM_MEMORIA");
    tam_pagina = config_get_string_value(config_memoria, "ENTRADAS_POR_TABLA");
    cantidad_niveles = config_get_string_value(config_memoria, "CANTIDAD_NIVELES");
    retardo_memoria = config_get_string_value(config_memoria, "RETARDO_MEMORIA");
    path_swapfile = config_get_string_value(config_memoria, "PATH_SWAPFILE");
    retard_swap = config_get_string_value(config_memoria, "RETARDO_SWAP");
    log_level = config_get_string_value(config_memoria, "LOG_LEVEL");
    dump_path = config_get_string_value(config_memoria, "DUMP_PATH");
    path_instrucciones = config_get_string_value(config_memoria, "PATH_INSTRUCCIONES");
}

/*------------------------Mauri------------------------*/

//Handshake de Servidor a Cliente. Permite saber a traves del hs_code quien es el Cliente, si una CPU o Kernel
int hs_server_to_module_get_type(int socket_client, hs_code hs_module_origin, t_log *logger){
    int HS_Recv_A = -1;
    int HS_Recv_B = -1;
    int HS_Origin = hs_module_origin;

    // Recibo conexion
    recv(socket_client, &HS_Recv_A, sizeof(int), MSG_WAITALL);

    // Mando quien soy
    send(socket_client, &HS_Origin, sizeof(int), 0);

    // Espero confirmacion
    recv(socket_client, &HS_Recv_B, sizeof(int), MSG_WAITALL);

    // Chequeo si es el modulo se desconecta
    if (HS_Recv_B == HSOK){
        log_info(logger, "Handshake valido - Conexion aceptada");
        return HS_Recv_A;
    }
    else{
        log_warning(logger, "Handshake invalido - Conexion rechazada");
        return -1;
    }
}


void* comenzar_servidor_escucha(){
    server_socket = iniciar_servidor(puerto_escucha, logger_memoria); 
    if (server_socket == -1){
        aceptar_clientes = false;
        //flag_fin_programa = true;
        pthread_exit(0); //funcionamiento ?
    }

    while (aceptar_clientes){
        connection_info = malloc(sizeof(t_client_connection));
        connection_info->socket = esperar_cliente(server_socket, logger_memoria);

        if (connection_info->socket != -1){
            //Handshake. Soy Servidor y me dice quien es el cliente, si Kernel o una CPU
            connection_info->HS_module = hs_server_to_module_get_type(connection_info->socket, HSMEMORIA, logger_memoria);

            //Crea el hilo para procesar esa conexion
            pthread_create(&thr_server_conn, 0, procesar_cliente, (void *)connection_info); // Casteo a void* porque el tercer parametro de pthread_create es asi
            //Permite tener multiples conex para el mismo servidor, proceso a los clientes en paralelo, cada uno tiene su hilo
        }
        else{
            free(connection_info);
        }
    }
    
    pthread_exit(0); //funcionamiento ?
}


void* procesar_cliente(void* ptr){ //void* porque el 2do parametro de pthread_create es void * (*)(t_client_connection *)
    t_client_connection* conn = (t_client_connection*)ptr; // Casteo a t_client_connection*

    switch(conn->HS_module){
        case HSKERNEL:
            log_info(logger_memoria, "Se conecto el Kernel. FD del socket: %d", conn->socket);
            procesar_peticion_kernel(conn->socket);
            log_info(logger_memoria, "Se desconectara el modulo Kernel");
            //Cerrar socket aca?
            break;
        case HSCPU:
            log_info(logger_memoria, "Se conecto una CPU. FD del socket: %d", conn->socket);
            //procesar_peticion_cpu(conn->socket);
            log_info(logger_memoria, "Se desconectara el modulo CPU");
            break;
        default:
            log_warning(logger_memoria, "Cliente desconocido");
            break;
    }

    close(conn->socket); //socket_destroy(conn->socket);
    free(conn);
    pthread_exit(0);
}

//Funcion hay espacio en memoria? (La utiliza Kernel para poder inicializar procesos en la cola NEW.)

//Checkpoint 2. Devolver lista de instrucciones

/*------------------------Mauri------------------------*/


void procesar_peticion_kernel(int socket){
    //printf("Esperando mensaje de kernel\n");
    while(1){
    t_package* paquete = recibir_paquete(socket);
    //printf("Paquete recibido de kernel\n");
    switch (paquete->codigo_operacion){
        case CREAR_PROCESO:
            peticion_para_crear_proceso(paquete, socket);
            break;
        //case FIN_PROCESO:
        //    finalizacion_de_proceso(paquete, socket_cliente);
        //    break;
        default:
            break;
        }
    eliminar_paquete(paquete);
    }
}


void peticion_para_crear_proceso(t_package* paquete, int socket){
    //Des-serializar el paquete del proceso
    //codigo de operacion HSKERNEL, tamanio pid, pid, tamanio ruta, ruta de archivo, tamanio tamanio, tamanio a memoria.

    t_list* lista_de_elementos_del_paquete = NULL;
    lista_de_elementos_del_paquete = list_create();
    lista_de_elementos_del_paquete = deserealizar_paquete(paquete);

    int pid = *(int*)list_get(lista_de_elementos_del_paquete, 0);
    int tamanio = *(int*)list_get(lista_de_elementos_del_paquete, 1);
    char *archivo = (char*)list_get(lista_de_elementos_del_paquete, 2); //Nombre del archivo
    char* ruta_archivo = string_new();
    string_append(&ruta_archivo, path_instrucciones);
    string_append(&ruta_archivo, archivo);
    //No olvidar liberar char* archivo
    //No olvidar liberar char* ruta_archivo

    //Explicacion de los * en los casteos (para los int)
    //-list_get(lista, 0) devuelve un void*
    //-Lo casteás a int* porque sabés que apunta a un int
    //-El * te da el valor al que apunta ese puntero

    //Funcion comparar tamanio memoria disponible con el del proceso ingresado. Retornar un op_code de exitoso o error
    op_code respuesta_del_espacio = verificar_espacio_para_el_proceso(tamanio, logger_memoria);
    
    if(respuesta_del_espacio == SUCCESS){

        //Creo un t_proceso en memoria con los datos de arriba
        t_proceso* proceso = crear_proceso_en_memoria(pid, tamanio, ruta_archivo);

        t_list* lista_de_instrucciones = NULL;
        lista_de_instrucciones = list_create();

        FILE* file_instrucciones = fopen(proceso->archivo, "r");
        if(file_instrucciones == NULL){
            list_destroy_and_destroy_elements(lista_de_instrucciones, free);
            log_error(logger_memoria, "No se pudo leer el archivo");

            //Mensaje de error a kernel. Motivo PATH ERROR
            //t_package* respuesta = crear_paquete(PATH_ERROR, buffer_vacio());
            //enviar_paquete(respuesta, socket);
            //eliminar_paquete(respuesta);

            //free de cada debido campo de t_proceso* proceso 
            free(proceso); // borramos memoria
            return;
        }

        /* Funcion ssize_t getline(char **line, size_t *len, FILE *archivo; */
        // Primer parametro **line: Puntero a buffer donde se almacena la línea leída. Si es NULL, la función lo asignará dinámicamente (usa malloc).
        // Segundo parametro *len: Puntero a longitud del buffer. Si *lineptr es NULL, getline lo usará para asignar memoria.
        // Tercer parametro archivo: El flujo de entrada (archivo).
        
        size_t len = 0;    //tamanio de la linea leida
        char* line = NULL; //linea leida

        ssize_t read; //cant de caracteres leido
        
        while((read = getline(&line, &len, file_instrucciones)) != -1){
            char *token_sin_salto_de_linea = strtok(line, "\n");
            char* instruccion = string_duplicate(token_sin_salto_de_linea);
            list_add(lista_de_instrucciones, instruccion);
        }
        free(line);
        fclose(file_instrucciones);

        proceso->instrucciones = lista_de_instrucciones;

        //A modo de verificacion, printeo en consola las instrucciones de este proceso
        list_iterate(lista_de_instrucciones, mostrar_instruccion);

        //DEBERIA TENER UNA LISTA DE PROCESOS EN MEMORIA? Cada nodo es un proceso con su pid y sus instrucciones
        //list_add(list_procesos_activos_en_memoria, proceso);

        //Nota: No olvidar eliminar lista de instrucciones cuando finalize el proceso. (En Alg. Corto Plazo)
        //list_destroy_and_destroy_elements(lista_de_instrucciones, free);
    }
    
    list_destroy_and_destroy_elements(lista_de_elementos_del_paquete, free);
    t_package* respuesta_a_kernel = crear_paquete(respuesta_del_espacio, buffer_vacio());
    enviar_paquete(respuesta_a_kernel, socket);
    eliminar_paquete(respuesta_a_kernel);
}

op_code verificar_espacio_para_el_proceso(int tamanio_del_proceso, t_log* logger){
    if(tam_memoria >= tamanio_del_proceso){
         tam_memoria = tam_memoria - tamanio_del_proceso;
         log_info(logger_memoria, "Nuevo tamanio de memoria: %d", tam_memoria);
         //printf("Nuevo tamanio de memoria: %d", tam_memoria); 
        return SUCCESS;
    } else{
        //log_info(logger_memoria, "No hay suficiente espacio disponible en Memoria");
        //log_info(logger_memoria, "Tamanio disponible en memoria: %d", tam_memoria);
        //log_info(logger_memoria, "Tamanio del proceso a ser inicializado: %d", tamanio_del_proceso);
        return MAX_SIZE_ERROR;
    }
}
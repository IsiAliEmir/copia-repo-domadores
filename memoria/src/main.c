#include <utils/utils.h>
#include <utils/structs_hs.h>
#include <utils/serializar_mensajes.h>
#include <sys/types.h> //tiene ssize_t

#include "utils_memoria.h"
#include "esquema_paginacion_multinivel.h"
#include <math.h> //ceil

// -------------------------------------------------------
// prototipos de funciones
// -------------------------------------------------------

void crear_config_memoria(void);
void extraer_parametros_memoria(void);
void crear_logger_memoria(void);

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
t_proceso* buscar_proceso_en_memoria(uint32_t);
void peticion_para_finalizar_proceso(t_package*, int);
void peticion_para_dumpear_proceso(t_package*, int);
void iniciar_swap();
void peticion_para_swapear_proceso(t_package*, int);
t_entrada_swap* buscar_entrada_en_swap(int);
void compactar_swap(int);
void peticion_para_des_swapear_proceso(t_package*, int);

void enviar_info_esquema_memoria(int);
void procesar_peticion_cpu(int);
void obtener_instruccion(t_log*, t_package*, int, t_list*);
void read_mem(t_package*, int);
void write_mem(t_package*, int);
void enviar_contenido_frame(t_package*, int);
void actualizar_contenido_frame(t_package*, int);

//void detach_hilo_ejecucion(void*);

// -------------------------------------------------------
// Funcion principal
// -------------------------------------------------------

int main()
{
    crear_config_memoria();
    extraer_parametros_memoria();
    crear_logger_memoria();

	log_info(logger_memoria, "Inicio de Memoria.");
    lista_de_pids = list_create();

/*-- New: Paginacion Jerarquica Multi-nivel --*/
    memoria_fisica = calloc(tam_memoria, 1);
    //contador_frame_global = -1; //Sirve para que cuando se inicialize un proceso, la tabla final que apunte a memoria fisica pueda apuntar a frames numerados numerados

    cantidad_frames = (tam_memoria + tam_pagina - 1) / tam_pagina; //variable fija global
    cantidad_frames_libres = cantidad_frames; //variable que se ira modificando a medida que se carguen y quiten procesos en memoria
    log_info(logger_memoria, "Cantidad de frames libres (inicial): %d", cantidad_frames_libres);

    //Para declarar el bitarray, necesito el espacio en bytes. Cada bit representa un frame
    cantidad_bytes_bitarray = ceil(cantidad_frames / 8.0);

    buffer_bitmap = calloc(cantidad_bytes_bitarray, sizeof(char));
    bitmap = bitarray_create_with_mode(buffer_bitmap, cantidad_bytes_bitarray, LSB_FIRST);
    //bitmap = bitarray_create(buffer_bitmap, cantidad_bytes_bitarray); //deprecated en commons
/*-- New: Paginacion Jerarquica Multi-nivel --*/

    iniciar_swap();
    iniciar_tabla_paginas_invertida();

    pthread_create(&thr_server, 0, comenzar_servidor_escucha, NULL);

    //pthread_join(thr_server_conn, NULL); Hago detach en el hilo individual del cpu/kernel?
    //list_iterate(lista_hilos_conexiones_memoria, detach_hilo_ejecucion);
    pthread_join(thr_server, NULL);

    /*
	close(fd_escucha); // cierro socket de escucha.

	log_info(logger_memoria, "Fin de Memoria.");

    //Este comando indica todos los, Memory still reacheable. Parecen ser todos los que no liberamos porque el hilo nunca termina
    //valgrind --leak-check=full --show-leak-kinds=all --log-file=memcheck2.log ./bin/memoria 

    log_destroy(logger_memoria);
    config_destroy(config_memoria);

    //free(memoria_fisica);
    //free(buffer_bitmap);
    //bitarray_destroy(bitmap);
    //list_destroy_ lista_de_pids
    //swap
    //tabla de paginas invertida
    //hilo procesar peticion cpu nunca se cierra
    //hilo servidor escucha nunca se cierra
    */

	return EXIT_SUCCESS;
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (memoria_utils.c)
// -------------------------------------------------------

void crear_config_memoria(){
    if((config_memoria = config_create("./memoria.config")) == NULL){ // ejecutar desde /src.
        printf("Error. No se pudo crear el config.");
        abort();
    }
}

void extraer_parametros_memoria(){
    puerto_escucha = config_get_string_value(config_memoria, "PUERTO_ESCUCHA");
    tam_memoria = config_get_int_value(config_memoria, "TAM_MEMORIA");
    tam_pagina = config_get_int_value(config_memoria, "TAM_PAGINA");
    entradas_por_tabla = config_get_int_value(config_memoria, "ENTRADAS_POR_TABLA");
    cantidad_niveles = config_get_int_value(config_memoria, "CANTIDAD_NIVELES");
    retardo_memoria = config_get_int_value(config_memoria, "RETARDO_MEMORIA");
    path_swapfile = config_get_string_value(config_memoria, "PATH_SWAPFILE");
    retardo_swap = config_get_int_value(config_memoria, "RETARDO_SWAP");
    log_level = config_get_string_value(config_memoria, "LOG_LEVEL");
    dump_path = config_get_string_value(config_memoria, "DUMP_PATH");
    path_instrucciones = config_get_string_value(config_memoria, "PATH_INSTRUCCIONES");
}

void crear_logger_memoria(){
    if((logger_memoria = log_create("memoria.log", "MEMORIA", true, log_level_from_string(log_level))) == NULL){
        printf("Error. No se pudo crear el logger.");
        abort();
    }
}

/*------------------------Mauri------------------------*/
void* comenzar_servidor_escucha(){
    server_socket = iniciar_servidor(puerto_escucha, logger_memoria); 
    if (server_socket == -1){
        pthread_exit(0);
    }

    while (1){
        connection_info = malloc(sizeof(t_client_connection));
        connection_info->socket = esperar_cliente(server_socket, logger_memoria);

        if (connection_info->socket != -1){
            //Handshake. Soy Servidor y me dice quien es el cliente, si Kernel o una CPU
            connection_info->HS_module = hs_server_to_module_get_type(connection_info->socket, HSMEMORIA, logger_memoria);

            if(connection_info->HS_module == HSCPU){
                enviar_info_esquema_memoria(connection_info->socket);
            }

            //Crea el hilo para procesar esa conexion
            pthread_create(&thr_server_conn, 0, procesar_cliente, (void *)connection_info); // Casteo a void* porque el tercer parametro de pthread_create es asi
            //Permite tener multiples conex para el mismo servidor, proceso a los clientes en paralelo, cada uno tiene su hilo
            //list_add(lista_hilos_conexiones_memoria, (void*)thr_server_conn); //cuidado, nota
            pthread_detach(thr_server_conn);
            //list_add como en corto plazo
        }
        else{
            log_info(logger_memoria,"ENTRE A ERROR ESPERAR CLIENTE");
            free(connection_info);
        }
    }
    
    pthread_exit(0);
}


void* procesar_cliente(void* ptr){ //void* porque el 2do parametro de pthread_create es void * (*)(t_client_connection *)
    t_client_connection* conn = (t_client_connection*)ptr; // Casteo a t_client_connection*

    switch(conn->HS_module){
        case HSKERNEL:
            //log_info(logger_memoria, "Se conecto el Kernel. FD del socket: %d", conn->socket);
            log_info(logger_memoria, "## Kernel Conectado - FD del socket: %d", conn->socket);
            procesar_peticion_kernel(conn->socket);
            log_info(logger_memoria, "Se desconectara el modulo Kernel");
            break;
        case HSCPU:
            log_info(logger_memoria, "## CPU Conectada - FD del socket: %d", conn->socket);
            procesar_peticion_cpu(conn->socket);
            log_info(logger_memoria, "Se desconectara el modulo CPU");
            break;
        default:
            log_warning(logger_memoria, "Cliente desconocido");
            break;
    }

    close(conn->socket); //socket_destroy(conn->socket);
    free(conn);
    pthread_exit(0); //
}


void procesar_peticion_kernel(int socket){
    bool continuar = true;
    while(continuar){
    t_package* paquete = recibir_paquete(socket);

    switch(paquete->codigo_operacion){
        case CREAR_PROCESO:
            peticion_para_crear_proceso(paquete, socket);
            break;
        case FINALIZAR_PROCESO:
            peticion_para_finalizar_proceso(paquete, socket);
            break;
        case DUMPEAR_PROCESO:
            peticion_para_dumpear_proceso(paquete, socket);
            break;
        case SWAPEAR_PROCESO:
            peticion_para_swapear_proceso(paquete, socket);
            break;
        case DES_SWAPEAR_PROCESO:
            peticion_para_des_swapear_proceso(paquete, socket);
            break;
        default:
            continuar = false; 
            break;
    }

    eliminar_paquete(paquete);
    }
}


void peticion_para_crear_proceso(t_package* paquete, int socket){
    //Des-serializar el paquete del proceso
    //codigo de operacion HSKERNEL, tamanio pid, pid, tamanio ruta, ruta de archivo, tamanio tamanio, tamanio a memoria.

    t_list* lista_de_elementos_del_paquete = deserealizar_paquete(paquete);

    int pid = *(int*)list_get(lista_de_elementos_del_paquete, 0);
    int tamanio = *(int*)list_get(lista_de_elementos_del_paquete, 1);
    char *archivo = (char*)list_get(lista_de_elementos_del_paquete, 2); //Nombre del archivo
    char* ruta_archivo = string_new();
    string_append(&ruta_archivo, path_instrucciones);
    string_append(&ruta_archivo, archivo);
    //archivo es solamente un puntero, y su contenido se libera al liberar la lista con list_destroy_and_all

    //Explicacion de los * en los casteos (para los int)
    //-list_get(lista, 0) devuelve un void*
    //-Lo casteás a int* porque sabés que apunta a un int
    //-El * te da el valor al que apunta ese puntero

    //Funcion comparar tamanio memoria disponible con el del proceso ingresado. Retornar un op_code de exitoso o error
    op_code respuesta_del_espacio = verificar_espacio_para_el_proceso(tamanio, logger_memoria);
    
    if(respuesta_del_espacio == SUCCESS){

        //Creo un t_proceso en memoria con los datos de arriba
        t_proceso* proceso = crear_proceso_en_memoria(pid, tamanio, ruta_archivo, logger_memoria);

        t_list* lista_de_instrucciones = list_create();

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
        //list_iterate(lista_de_instrucciones, mostrar_instruccion);

        //DEBERIA TENER UNA LISTA DE PROCESOS EN MEMORIA? Cada nodo es un proceso con su pid y sus instrucciones
        pthread_mutex_lock(&mutex_lista_pids_memoria);
        list_add(lista_de_pids, proceso);
        pthread_mutex_unlock(&mutex_lista_pids_memoria);

        //Nota: No olvidar eliminar lista de instrucciones cuando finalize el proceso. (En Alg. Corto Plazo)
        //list_destroy_and_destroy_elements(lista_de_instrucciones, free);
    }
    
    list_destroy_and_destroy_elements(lista_de_elementos_del_paquete, free);
    t_package* respuesta_a_kernel = crear_paquete(respuesta_del_espacio, buffer_vacio());
    enviar_paquete(respuesta_a_kernel, socket);
    eliminar_paquete(respuesta_a_kernel);
    free(ruta_archivo);
}

op_code verificar_espacio_para_el_proceso(int tamanio_del_proceso, t_log* logger){

    int cant_frames_necesarios_proceso = (tamanio_del_proceso + tam_pagina - 1) / tam_pagina;
    //log_info(logger_memoria, "Verificando espacio: proceso requiere %d frames. Libres antes de descontar: %d", cant_frames_necesarios_proceso, cantidad_frames_libres);

    if(cantidad_frames_libres >= cant_frames_necesarios_proceso){
        cantidad_frames_libres = cantidad_frames_libres - cant_frames_necesarios_proceso;
        log_info(logger_memoria, "Nueva cantidad de frames libres por haber cargado a memoria: %d", cantidad_frames_libres);
        return SUCCESS;
    } else {
        return SIZE_ERROR;
        log_info(logger,"VERIFICAR ESPACIO: ENTRE POR SIZE ERROR");
    }
}

//old
/*op_code verificar_espacio_para_el_proceso(int tamanio_del_proceso, t_log* logger){
    if(tam_memoria >= tamanio_del_proceso){
         tam_memoria = tam_memoria - tamanio_del_proceso;
         log_info(logger_memoria, "Nuevo tamanio de memoria: %d", tam_memoria);
         //printf("Nuevo tamanio de memoria: %d", tam_memoria); 
        return SUCCESS;
    } else{
        //log_info(logger_memoria, "No hay suficiente espacio disponible en Memoria");
        //log_info(logger_memoria, "Tamanio disponible en memoria: %d", tam_memoria);
        //log_info(logger_memoria, "Tamanio del proceso a ser inicializado: %d", tamanio_del_proceso);
        return SIZE_ERROR;
    }
}*/

t_proceso* buscar_proceso_en_memoria(uint32_t pid){
    t_proceso* proceso_buscado = NULL;
    for (int i = 0; i < list_size(lista_de_pids); i++){
        proceso_buscado = (t_proceso*)list_get(lista_de_pids, i); //casteo a pcb porque devuelve un void*. Uno a uno obtengo con list_get. Aquel que su pid coincida con el pid buscado, lo retorno
        if (proceso_buscado != NULL && proceso_buscado->pid == pid){
            return proceso_buscado;
        }
    }
    return NULL;
}

void peticion_para_finalizar_proceso(t_package* paquete, int socket){

    t_list* lista_de_elementos_del_paquete = deserealizar_paquete(paquete);
    int pid = *(int*)list_get(lista_de_elementos_del_paquete, 0);

    t_proceso* proceso_a_finalizar = buscar_proceso_en_memoria(pid);

    log_info(logger_memoria, "## PID: %d - Proceso Destruido - Métricas - Acc.T.Pag: %d; Inst.Sol.: %d; SWAP: %d; Mem.Prin.: %d; Lec.Mem.: %d; Esc.Mem.: %d", proceso_a_finalizar->pid, proceso_a_finalizar->metrica_acceso_a_tabla_de_pagina, proceso_a_finalizar->metrica_instrucciones_solicitadas, proceso_a_finalizar->metrica_bajadas_a_swap, proceso_a_finalizar->metrica_subidas_memoria_fisica, proceso_a_finalizar->metrica_lecturas, proceso_a_finalizar->metrica_escrituras);
    //remuevo elemento de lista_pids
    pthread_mutex_lock(&mutex_lista_pids_memoria);
    list_remove_element(lista_de_pids, proceso_a_finalizar);
    pthread_mutex_unlock(&mutex_lista_pids_memoria);

    for (int i = 0; i < cantidad_frames; i++){
        t_entrada_tabla_paginas_invertida* entrada_tabla_invertida = list_get(lista_entradas_tabla_paginas_invertida, i);
        if(entrada_tabla_invertida->pid_proceso == proceso_a_finalizar->pid && entrada_tabla_invertida->bit_presencia == 1){
            
            //"Libero" espacio utilizado por ese frame
            memset(memoria_fisica + (entrada_tabla_invertida->index_frame * tam_pagina), 0, tam_pagina);
            //Marco entrada de tabla invertida como libre
            entrada_tabla_invertida->bit_presencia = 0;
            //Marco el frames como libre
            bitarray_clean_bit(bitmap, i);
            //Reestablezco la cant de frames libres
            cantidad_frames_libres++;

        } 
    }
    //cantidad_frames_libres = cantidad_frames_libres + proceso_a_finalizar->tamanio_cant_frames;
    log_info(logger_memoria, "Nueva cantidad de frames libres por finalizar proceso: %d", cantidad_frames_libres);

    //libero todas las estructuras internas del struct de proceso_a_finalizar
    free(proceso_a_finalizar->archivo);
    list_destroy_and_destroy_elements(proceso_a_finalizar->instrucciones, free);
    liberar_tabla_paginas(proceso_a_finalizar->tabla_de_paginas_raiz, 0);
    free(proceso_a_finalizar);

    t_package* respuesta = crear_paquete(OK_MEMORIA, buffer_vacio());
    enviar_paquete(respuesta, socket);
    eliminar_paquete(respuesta);

    list_destroy_and_destroy_elements(lista_de_elementos_del_paquete, free);
}

//Para leer el archivo .dmp creado, pararse en /home/utnso/dump_files/ y en consola ejecutar
//COMANDO: hexdump -C <nombre_del_archivo_.dmp>
void peticion_para_dumpear_proceso(t_package* paquete, int socket){

    t_list* lista_de_elementos_del_paquete = deserealizar_paquete(paquete);
    int pid = *(int*)list_get(lista_de_elementos_del_paquete, 0);

    t_proceso* proceso = buscar_pid_en_memoria(pid, lista_de_pids);
    log_info(logger_memoria, "## PID: %d - Memory Dump solicitado", proceso->pid);

    //int numero_de_frame_inicial = obtener_frame_inicial(proceso->tabla_de_paginas_raiz, cantidad_niveles);
    //log_info(logger_memoria,"NUMERO DE FRAME INICIAL: %d", numero_de_frame_inicial);
    void* espacio_dump = calloc(proceso->tamanio, 1);
    int offset = 0;

    for (int i = 0; i < cantidad_frames; i++){
        t_entrada_tabla_paginas_invertida* entrada_tabla_invertida = list_get(lista_entradas_tabla_paginas_invertida, i);

        if(entrada_tabla_invertida->pid_proceso == proceso->pid && entrada_tabla_invertida->bit_presencia == 1){
            memcpy(espacio_dump + offset , memoria_fisica + (entrada_tabla_invertida->index_frame * tam_pagina), tam_pagina);
            offset += tam_pagina;
        } 
    }

    //crear archivo con el tamanio reservado por el proceso
    char* pid_string = string_itoa(pid);
    char* timestamp_string = temporal_get_string_time("%d-%m-%y_%H-%M-%S");
    char* ruta_archivo = string_new();
    string_append(&ruta_archivo, dump_path);
    string_append(&ruta_archivo, pid_string);
    string_append(&ruta_archivo, "-");
    string_append(&ruta_archivo, timestamp_string);
    string_append(&ruta_archivo, ".dmp");

    //escribir en dicho archivo el contenido actual en memoria del mismo
    FILE* archivo_dump = fopen(ruta_archivo, "wb");
    fwrite(espacio_dump, 1, proceso->tamanio, archivo_dump);

    fclose(archivo_dump);
    free(espacio_dump);

    t_package* paquete_respuesta = crear_paquete(OK_MEMORIA, buffer_vacio());
    enviar_paquete(paquete_respuesta, socket);
    eliminar_paquete(paquete_respuesta);

    ///free(ruta_archivo);
    list_destroy_and_destroy_elements(lista_de_elementos_del_paquete, free);
    free(ruta_archivo);
    free(pid_string);
    free(timestamp_string);
}

void iniciar_swap(){
    lista_tabla_swap = list_create();

    //char* ruta_archivo = string_new();
    //string_append(&ruta_archivo, path_swapfile);
    //string_append(&ruta_archivo, "swapfile.bin");
    archivo_swap = fopen(path_swapfile, "wb"); //w+b wb+
    file_descriptor_archivo_swap = fileno(archivo_swap);
    ftruncate(file_descriptor_archivo_swap, 0);
    //fclose(archivo_swap);
    puntero_espacio_swap = 0;
}

//proceso suspendido
void peticion_para_swapear_proceso(t_package* paquete, int socket){

    t_list* lista_de_elementos_del_paquete = deserealizar_paquete(paquete);
    int pid = *(int*)list_get(lista_de_elementos_del_paquete, 0);

    t_proceso* proceso = buscar_pid_en_memoria(pid, lista_de_pids);
    //list_remove_element(lista_de_pids, proceso); //genera mucho lio al querer des-swapear el proceso

    t_entrada_swap* entrada = malloc(sizeof(t_entrada_swap));
    entrada->pid = pid;
    entrada->inicio = puntero_espacio_swap;
    entrada->tamanio = proceso->tamanio;
    //entrada->numero_frame_inicial_memoria_fisica = obtener_frame_inicial(proceso->tabla_de_paginas_raiz, cantidad_niveles);
    //esto serviria si las paginas en memoria fisica estuvieran siempre contiguas, pero no
    list_add(lista_tabla_swap, entrada);

    ftruncate(file_descriptor_archivo_swap, entrada->tamanio);
    fseek(archivo_swap, entrada->inicio, SEEK_SET);
    
    //Si bien no elimino el t_proceso de lista_de_pids porque perderia todas las metricas,
    //al haber liberado espacio de la memoria fisica, debo liberar los frames que el proceso swapeado ocupaba
    //sino seria inconsistente el tamanio libre disponible con el numero de frame asignado
    //marco bitmap de frames libres

    for (int i = 0; i < cantidad_frames; i++){
        t_entrada_tabla_paginas_invertida* entrada_tabla_invertida = list_get(lista_entradas_tabla_paginas_invertida, i);
        if(entrada_tabla_invertida->pid_proceso == entrada->pid && entrada_tabla_invertida->bit_presencia == 1){

            void* contenido_frame_proceso = malloc(tam_pagina);
            memcpy(contenido_frame_proceso, memoria_fisica + (entrada_tabla_invertida->index_frame * tam_pagina), tam_pagina);

            fwrite(contenido_frame_proceso, 1, tam_pagina, archivo_swap);
            //puntero_espacio_swap = tam_pagina + 1; // + 1?
            puntero_espacio_swap += tam_pagina;

             //"Libero" espacio utilizado por ese frame
            memset(memoria_fisica + (entrada_tabla_invertida->index_frame * tam_pagina), 0, tam_pagina);
            //Marco entrada de tabla invertida como libre
            entrada_tabla_invertida->bit_presencia = 0;
            //Marco el frames como libre
            bitarray_clean_bit(bitmap, i);

            free(contenido_frame_proceso);
        } 
    }

    cantidad_frames_libres = cantidad_frames_libres + proceso->tamanio_cant_frames;
    log_info(logger_memoria, "Nueva cantidad de frames libres por haber swapeado proceso: %d", cantidad_frames_libres);
    usleep(retardo_swap * 1000);

    //TODO: DUDA-> En kernel solicito swap, me quedo esperando mensaje de confirmacion? (Seria esperar el tiempo de swap xq aca envio la confirmacion despues de hacer el usleep)
    t_package* paquete_respuesta = crear_paquete(SUCCESS, buffer_vacio());
    enviar_paquete(paquete_respuesta, socket);
    eliminar_paquete(paquete_respuesta);

    proceso->metrica_bajadas_a_swap++;
    list_destroy_and_destroy_elements(lista_de_elementos_del_paquete, free);
}

t_entrada_swap* buscar_entrada_en_swap(int pid_buscado){
    for (int i = 0; i < list_size(lista_tabla_swap); i++){
        t_entrada_swap* entrada = list_get(lista_tabla_swap, i);
        if (entrada->pid == pid_buscado){
            return entrada;
        }
    }
    return NULL;
}

void compactar_swap(int pid_proceso_a_eliminar){

    t_entrada_swap* entrada_a_eliminar = buscar_entrada_en_swap(pid_proceso_a_eliminar);
    int inicio_liberado = entrada_a_eliminar->inicio;
    int tamanio_liberado = entrada_a_eliminar->tamanio;

    //eliminar la entrada de la lista
    //list_remove_by_condition(lista_tabla_swap, (void*)condicion_pid(pid_proceso_a_eliminar));
    list_remove_element(lista_tabla_swap, entrada_a_eliminar);
    free(entrada_a_eliminar);

    //mover procesos posteriores hacia arriba
    for (int i = 0; i < list_size(lista_tabla_swap); i++) {
        t_entrada_swap* entrada = list_get(lista_tabla_swap, i);
        if (entrada->inicio > inicio_liberado){
            //leer contenido
            void* buffer = malloc(entrada->tamanio);
            fseek(archivo_swap, entrada->inicio, SEEK_SET);
            fread(buffer, 1, entrada->tamanio, archivo_swap);

            //escribir en nueva posicion
            entrada->inicio -= tamanio_liberado;
            fseek(archivo_swap, entrada->inicio, SEEK_SET);
            fwrite(buffer, 1, entrada->tamanio, archivo_swap);

            free(buffer);
        }
    }

    if(list_is_empty(lista_tabla_swap)){
        log_info(logger_memoria, "Tabla swap quedó vacía tras la compactación");
        ftruncate(file_descriptor_archivo_swap, 0);
        puntero_espacio_swap = 0;
        return;
    }
    
    //truncar el archivo al nuevo tamanio total. De esta manera corto y elimino lo que quedo debajo
    t_entrada_swap* ultima_entrada = list_get(lista_tabla_swap, list_size(lista_tabla_swap) - 1);
    int nuevo_tamanio = ultima_entrada->inicio + ultima_entrada->tamanio;
    ftruncate(file_descriptor_archivo_swap, nuevo_tamanio);
    puntero_espacio_swap = nuevo_tamanio; // + 1 ?
}

//proceso des-suspendido
void peticion_para_des_swapear_proceso(t_package* paquete, int socket){

    t_list* lista_de_elementos_del_paquete = deserealizar_paquete(paquete);
    int pid = *(int*)list_get(lista_de_elementos_del_paquete, 0);

    t_proceso* proceso = buscar_pid_en_memoria(pid, lista_de_pids);
    t_entrada_swap* entrada = buscar_entrada_en_swap(pid);
    //list_remove_element(lista_tabla_swap, entrada);

    op_code respuesta_del_espacio = verificar_espacio_para_el_proceso(entrada->tamanio, logger_memoria);
    if(respuesta_del_espacio == SUCCESS){
        //tam_memoria = tam_memoria - proceso->tamanio; esta dentro de verificar_espacio_para_el_proceso()

        int cant_paginas_a_leer = (entrada->tamanio + tam_pagina - 1) / tam_pagina;
        //o proceso->tamanio_cant_frames
        int offset_swap = entrada->inicio;

        for(int i = 0; i < cant_paginas_a_leer; i++){
            int numero_frame_libre = obtener_index_frame_libre_memoria_fisica();
            bitarray_set_bit(bitmap, numero_frame_libre);
            t_entrada_tabla_paginas_invertida* entrada_tabla_invertida = list_get(lista_entradas_tabla_paginas_invertida, numero_frame_libre);
            entrada_tabla_invertida->index_frame = numero_frame_libre;
            entrada_tabla_invertida->bit_presencia = 1;
            entrada_tabla_invertida->pid_proceso = pid;

            void* espacio_frame_memoria = memoria_fisica + (numero_frame_libre * tam_pagina);
            fseek(archivo_swap, offset_swap, SEEK_SET);
            fread(espacio_frame_memoria, 1, tam_pagina, archivo_swap);

            offset_swap += tam_pagina;

            //Logica para asignar nuevos frames a cada pagina del proceso
            int numero_pagina = i;
            int entradas[cantidad_niveles];

            for(int i = 1; i <= cantidad_niveles; i++){
                entradas[i - 1] = ((int)floor(numero_pagina / pow(entradas_por_tabla, cantidad_niveles - i))) % entradas_por_tabla;
            }
            
            t_tabla_de_paginas* tabla_actual = proceso->tabla_de_paginas_raiz;

            for(int i = 0; i < cantidad_niveles - 1; i++){
                t_entrada_de_tabla* entrada = list_get(tabla_actual->entradas_de_tabla, entradas[i]);
                if(!entrada){
                    //log_error(logger, "Entrada %d inexistente en tabla de páginas", entradas[i]);
                    return;
                }
                tabla_actual = entrada->siguiente_nivel;
                //Duda: no se si incrementar aca la metrica, se accede a tabla de paginas para asignar a la pagina correspondiente el nuevo frame asignado
                proceso->metrica_acceso_a_tabla_de_pagina++;
            }

            t_entrada_de_tabla* entrada_final = list_get(tabla_actual->entradas_de_tabla, entradas[cantidad_niveles - 1]);
            entrada_final->numero_frame = numero_frame_libre;
            //
        }

        //liberar espacio de swap
        compactar_swap(entrada->pid);

        usleep(retardo_swap * 1000);

        t_package* paquete_respuesta = crear_paquete(SUCCESS, buffer_vacio());
        enviar_paquete(paquete_respuesta, socket);
        eliminar_paquete(paquete_respuesta);

        proceso->metrica_subidas_memoria_fisica++;

    } else{
        t_package* paquete_respuesta = crear_paquete(SIZE_ERROR, buffer_vacio());
        enviar_paquete(paquete_respuesta, socket);
        eliminar_paquete(paquete_respuesta);
    }

    list_destroy_and_destroy_elements(lista_de_elementos_del_paquete, free);
}

/*---- Operaciones Memoria con CPU ----*/

void enviar_info_esquema_memoria(int socket_cliente){
    t_package* paquete = crear_paquete(INFO_ESQUEMA_MEMORIA, buffer_vacio());
    agregar_a_paquete(paquete, &tam_pagina, sizeof(int));
    agregar_a_paquete(paquete, &entradas_por_tabla, sizeof(int));
    agregar_a_paquete(paquete, &cantidad_niveles, sizeof(int));
    enviar_paquete(paquete, socket_cliente);
    eliminar_paquete(paquete);
}

void procesar_peticion_cpu(int socket_cliente){

    // Mantengo conectada la CPU hasta que haya un error o un mensaje desconocido
    bool continuar = true;
    while(continuar){
        log_debug(logger_memoria, "Esperando mensaje de CPU");
        t_package* paquete = recibir_paquete(socket_cliente);
        log_info(logger_memoria, "Paquete con codigo de operacion recibido de CPU");
  
        switch(paquete->codigo_operacion){
            case OBTENER_INSTRUCCION:
                obtener_instruccion(logger_memoria, paquete, socket_cliente, lista_de_pids);
                break;
            case OBTENER_DIRECCION_FISICA: //numero de frame en realidad
                //usleep(retardo_memoria * 1000); x cada nivel de tabla. Esta dentro de obtener_numero_frame
                obtener_numero_frame(logger_memoria, paquete, socket_cliente);
                break;
            case READ_MEM:
                read_mem(paquete, socket_cliente);
                break;
            case WRITE_MEM:
                write_mem(paquete, socket_cliente);
                break;
            case SOLICITAR_CONTENIDO_FRAME:
                enviar_contenido_frame(paquete, socket_cliente);
                break;
            case ACTUALIZAR_FRAME_COMPLETO:
                actualizar_contenido_frame(paquete, socket_cliente);
                break;
            default:
                continuar = false;
                break;
        }
        eliminar_paquete(paquete);
    }
}


void obtener_instruccion(t_log* logger, t_package* paquete, int socket_cliente, t_list* lista_de_pids){

    t_list* lista = deserealizar_paquete(paquete);

    int pid = *((int *)list_get(lista, 0));
    int pc = *((int *)list_get(lista, 1));

    t_proceso* proceso = buscar_pid_en_memoria(pid, lista_de_pids);

    if (proceso == NULL){
        list_destroy_and_destroy_elements(lista, free);
        log_error(logger, "Proceso no encontrado: %d", pid);
        t_package* paquete_respuesta = crear_paquete(PID_NOT_FOUND, buffer_vacio());
        enviar_paquete(paquete_respuesta, socket_cliente);
        eliminar_paquete(paquete_respuesta);
        return;
    }

    //Validacion PC obtenido mayor a la cant de instruciones del proceso
    //Sirve para que la CPU deje de pedir mas instrucciones y finalize la ejecucion del proceso
    if (pc >= list_size(proceso->instrucciones)){
        list_destroy_and_destroy_elements(lista, free);
        log_error(logger, "No existe la instruccion a la que se desea acceder pid: %d. pc: %d", pid, pc);
        t_package* paquete_respuesta = crear_paquete(INSTRUCCION_NOT_FOUND, buffer_vacio());
        enviar_paquete(paquete_respuesta, socket_cliente);
        eliminar_paquete(paquete_respuesta);
        return;
    }
    

    //Obtengo la instruccion de la lista de instrucciones del proceso de acuerdo al PC. 
    //char* instruccion = string_duplicate( (char*)list_get(proceso->instrucciones, pc) );
    char* instruccion = string_duplicate( strtok((char*)list_get(proceso->instrucciones, pc), "\n") );
    //old //log_info(logger, "## Obtener instrucción PID: %d - Instrucción: %s", pid, instruccion);
    
    usleep(retardo_memoria * 1000);
    log_info(logger, "## PID: %d - Obtener instrucción: %d - Instrucción: %s", pid, pc, instruccion); //instrucion es un string que tiene <INSTRUCCIÓN> <...ARGS>

    t_package* paquete_respuesta = crear_paquete(INSTRUCCION, buffer_vacio());
    int32_t tamanio = string_length(instruccion) + 1;
    agregar_a_paquete(paquete_respuesta, instruccion, tamanio);
    enviar_paquete(paquete_respuesta, socket_cliente);

    eliminar_paquete(paquete_respuesta);
    list_destroy_and_destroy_elements(lista, free);
    free(instruccion);

    proceso->metrica_instrucciones_solicitadas++;
}

void read_mem(t_package* paquete, int socket_cliente){
    t_list* datos_paquete_lectura = deserealizar_paquete(paquete);
    int pid = *((int *)list_get(datos_paquete_lectura, 0)); //Validar que el frame es del pid?
    int numero_frame = *((int *)list_get(datos_paquete_lectura, 1));
    int desplazamiento = *((int *)list_get(datos_paquete_lectura, 2));
    int tamanio_valor_leido = *((int *)list_get(datos_paquete_lectura, 3));

    void* direccion_fisica = memoria_fisica + (numero_frame * tam_pagina) + desplazamiento;
    char* valor_leido = malloc(tamanio_valor_leido);
    memcpy(valor_leido, direccion_fisica, tamanio_valor_leido); 

    //log_info(logger_memoria, "Se leyo %d bytes (valor: %s) del frame %d desplazamiento %d para PID %d", tamanio_valor_leido, valor_leido, numero_frame, desplazamiento, pid);
    int direccion_fisica_entero = (numero_frame * tam_pagina) + desplazamiento;
    
    usleep(retardo_memoria * 1000);
    log_info(logger_memoria, "## PID: %d - Lectura - Dir. Física: %d - Tamaño: %d", pid, direccion_fisica_entero, tamanio_valor_leido);

    t_package* paquete_respuesta = crear_paquete(OK_MEMORIA, buffer_vacio());
    agregar_a_paquete(paquete_respuesta, valor_leido, tamanio_valor_leido);
    enviar_paquete(paquete_respuesta, socket_cliente);
    eliminar_paquete(paquete_respuesta);
    free(valor_leido);

    t_proceso* proceso = buscar_pid_en_memoria(pid, lista_de_pids);
    proceso->metrica_lecturas++;
    list_destroy_and_destroy_elements(datos_paquete_lectura, free);
} //el tamanio recibido cuantos bytes puede ser? max bytes de una pagina es tam_pagina

void write_mem(t_package* paquete, int socket_cliente){
    t_list* datos_paquete_escritura = deserealizar_paquete(paquete);
    int pid = *((int *)list_get(datos_paquete_escritura, 0)); //Validar que el frame es del pid?
    int numero_frame = *((int *)list_get(datos_paquete_escritura, 1));
    int desplazamiento = *((int *)list_get(datos_paquete_escritura, 2));
    char* valor = (char*)list_get(datos_paquete_escritura, 3);
    log_info(logger_memoria, "RECIBIDO CADENA %s", valor);

    void* direccion_fisica = memoria_fisica + (numero_frame * tam_pagina) + desplazamiento;
    memcpy(direccion_fisica, valor, string_length(valor) + 1);
    //log_info(logger_memoria, "Se escribió '%s' en frame %d, desplazamiento %d", valor, numero_frame, desplazamiento);
    int direccion_fisica_entero = (numero_frame * tam_pagina) + desplazamiento;
    
    usleep(retardo_memoria * 1000);
    log_info(logger_memoria, "## PID: %d - Escritura - Dir. Física: %d - Tamaño: %d", pid, direccion_fisica_entero, string_length(valor));

    t_package* paquete_respuesta = crear_paquete(OK_MEMORIA, buffer_vacio());
    enviar_paquete(paquete_respuesta, socket_cliente);
    eliminar_paquete(paquete_respuesta);

    t_proceso* proceso = buscar_pid_en_memoria(pid, lista_de_pids);
    proceso->metrica_escrituras++;
    list_destroy_and_destroy_elements(datos_paquete_escritura, free);
}

//Cuando CACHE esta activada y se desea utilizar una pagina que no se encuentra cargada en ella
//CPU debe obtener el frame y ?copiar el contenido?
void enviar_contenido_frame(t_package* paquete, int socket_cliente){
    t_list* datos_frame = deserealizar_paquete(paquete);
    int numero_frame = *((int *)list_get(datos_frame, 0)); //Validar que el frame es del pid?
    int pid = *((int *)list_get(datos_frame, 1));

    void* direccion_fisica = memoria_fisica + (numero_frame * tam_pagina) + 0;
    char* contenido_pagina = calloc(1, tam_pagina + 1);
    memcpy(contenido_pagina, direccion_fisica, tam_pagina);

    usleep(retardo_memoria * 1000);
    t_proceso* proceso = buscar_pid_en_memoria(pid, lista_de_pids);
    int direccion_fisica_entero = (numero_frame * tam_pagina) + 0;
    proceso->metrica_lecturas++;
    log_info(logger_memoria, "## PID: %d - Lectura - Dir. Física: %d - Tamaño: %d", proceso->pid, direccion_fisica_entero, tam_pagina);

    t_package* paquete_respuesta = crear_paquete(ENVIAR_CONTENIDO_FRAME, buffer_vacio());
    agregar_a_paquete(paquete_respuesta, contenido_pagina, tam_pagina + 1);
    enviar_paquete(paquete_respuesta, socket_cliente);
    eliminar_paquete(paquete_respuesta);
    free(contenido_pagina);
    list_destroy_and_destroy_elements(datos_frame, free);
}

//cuando se reemplaza una entrada en cpu que fue modificada, previamente actualizo memoria con lo que tenia esa entrada para no perder lo realizado
void actualizar_contenido_frame(t_package* paquete, int socket_cliente){
    t_list* datos_paquete_actualizacion = deserealizar_paquete(paquete);
    int numero_frame = *((int *)list_get(datos_paquete_actualizacion, 0));
    int pid = *((int *)list_get(datos_paquete_actualizacion, 1));
    char* contenido_frame_deserealizado = (char*)list_get(datos_paquete_actualizacion, 2);

    void* direccion_fisica =  memoria_fisica + (numero_frame * tam_pagina) + 0;
    memcpy(direccion_fisica, contenido_frame_deserealizado , tam_pagina + 1); //tam_pagina + 1? es un char*

    //TODO:
    //Si la cpu tiene cache habilitada, las escrituras se realizan directamente en sus entradas. Si una se reemplaza y fue modificada/escrita,
    //recien se actualiza memoria fisica con esta funcion. No se si cuenta como escritura para el log final
    usleep(retardo_memoria  * 1000);
    t_proceso* proceso = buscar_pid_en_memoria(pid, lista_de_pids);
    int direccion_fisica_entero = (numero_frame * tam_pagina) + 0;
    proceso->metrica_escrituras++;
    log_info(logger_memoria, "## PID: %d - Escritura - Dir. Física: %d - Tamaño: %d", proceso->pid, direccion_fisica_entero, tam_pagina);

    t_package* paquete_respuesta = crear_paquete(OK_MEMORIA, buffer_vacio());
    enviar_paquete(paquete_respuesta, socket_cliente);
    eliminar_paquete(paquete_respuesta);
    list_destroy_and_destroy_elements(datos_paquete_actualizacion, free);
}

/*
void detach_hilo_ejecucion(void* elemento){
    pthread_t* hilo = (pthread_t*)elemento;
    //pthread_detach(*hilo);
    pthread_join(*hilo, NULL);
    //free(hilo);
}
*/
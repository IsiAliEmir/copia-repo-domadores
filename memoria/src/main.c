#include <utils/servidor.h>
#include "check.h"

// -------------------------------------------------------
// Variables globales y prototipos de funciones (memoria_utils.h)
// -------------------------------------------------------

t_log* logger_memoria;
t_config* config_memoria;
char* puerto_escucha;
char* tam_memoria;
char* tam_pagina;
char* cantidad_niveles;
char* retardo_memoria;
char* path_swapfile;
char* retard_swap;
char* log_level;
char* dump_path;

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
//bool hs_client_to_module_valid(int, hs_code, hs_code, t_log*);
void comenzar_servidor_escucha();
void procesar_cliente();

/*------------------------Mauri------------------------*/

int main()
{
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

void crear_logger_memoria()
{
    if((logger_memoria = log_create("memoria.log", "MEMORIA", true, LOG_LEVEL_TRACE)) == NULL)
    {
        printf("Error. No se pudo crear el logger.");
        abort();
    }
}

void crear_config_memoria()
{
    if((config_memoria = config_create("../memoria.config")) == NULL)
    {
        log_error(logger_memoria, "Error. No se pudo crear el config.");
        abort();
    }
}

void extraer_parametros_memoria()
{
    puerto_escucha = config_get_string_value(config_memoria, "PUERTO_ESCUCHA");
    tam_memoria = config_get_string_value(config_memoria, "TAM_MEMORIA");
    tam_pagina = config_get_string_value(config_memoria, "ENTRADAS_POR_TABLA");
    cantidad_niveles = config_get_string_value(config_memoria, "CANTIDAD_NIVELES");
    retardo_memoria = config_get_string_value(config_memoria, "RETARDO_MEMORIA");
    path_swapfile = config_get_string_value(config_memoria, "PATH_SWAPFILE");
    retard_swap = config_get_string_value(config_memoria, "RETARDO_SWAP");
    log_level = config_get_string_value(config_memoria, "LOG_LEVEL");
    dump_path = config_get_string_value(config_memoria, "DUMP_PATH");
}

void esperar_saludo(int fd_conexion, t_log* logger) // se puede dejar en /utils/servidor.c y /utils/servidor.h
{
	int handshake;
	int resultado; // OK es 1, error es 0.

	log_info(logger, "Esperando saludo del cliente...");
	if(recv(fd_conexion, &handshake, sizeof(int), MSG_WAITALL) == -1)
    {
        log_error(logger, "Error. No se pudo recibir el saludo (%s).", strerror(errno));
        return;
    }
	resultado = (handshake == 777) ? 1 : 0;

	if (send(fd_conexion, &resultado, sizeof(int), 0) == -1) {
        log_error(logger, "Error. No se pudo enviar la respuesta (%s).", strerror(errno));
        return;
    }
	log_info(logger, "Fin del handshake.");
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


void comenzar_servidor_escucha(){ //Usar asterisco? void*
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
            pthread_create(&thr_server_conn, 0, procesar_cliente, connection_info); // ,(void *)connection_info);
            //Permite tener multiples conex para el mismo servidor, proceso a los clientes en paralelo, cada uno tiene su hilo
        }
        else{
            free(connection_info);
        }
    } //Me queda duda en que momento aceptar_clientes se vuelve false y se cierra el servidor. Porque es un while(true), espera activa esta bien? CPU al maximo = desaprobacion? Nunca se libera el socket?
    
    pthread_exit(0); //funcionamiento ?
}


void procesar_cliente(){
//SWITCH QUE DETERMINA QUE HACER SI ES UNA PETICION DE CPU O SI ES UNA PETICION DE KERNEL
}



//Funcion hay espacio en memoria? (La utiliza Kernel para poder inicializar procesos en la cola NEW.)

//Checkpoint 2. Devolver lista de instrucciones


//Handshake de Cliente a Servidor
/*
    bool hs_client_to_module_valid(int socket_server, hs_code hs_module_origin, hs_code hs_module_expected, t_log *logger){
        int HS_Recv_A = -1;
        int HS_Send_A = -1;
        int HS_Origin = hs_module_origin;
        int HS_Expected = hs_module_expected;

        // Mando quien soy
        send(socket_server, &HS_Origin, sizeof(int), 0);

        // Recibo quien es el otro
        recv(socket_server, &HS_Recv_A, sizeof(int), MSG_WAITALL);

        // Chequeo si es el modulo que espero
        if (HS_Recv_A == HS_Expected){
            log_info(logger, "Handshake valido - Conexion aceptada");
            HS_Send_A = HSOK;
        }
        else{
            log_warning(logger, "Handshake invalido - Conexion rechazada");
            HS_Send_A = HSFAIL;
        }

        send(socket_server, &HS_Send_A, sizeof(int), 0);

        return (HS_Send_A == HSOK);
}
*/

/*------------------------Mauri------------------------*/
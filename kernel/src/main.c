#include <utils/cliente.h>
#include <utils/servidor.h>
#include <utils/structsHS.h>
#include "procesos.h" //tiene serializar_mensajes.h adentro

// -------------------------------------------------------
// Variables globales y prototipos de funciones (kernel_utils.h)
// -------------------------------------------------------

t_log* logger_kernel;
t_config* config_kernel;
char* ip_memoria;
char* puerto_memoria;
char* puerto_escucha_dispatch;
char* puerto_escucha_interrupt;
char* puerto_escucha_io;
char* algoritmo_corto_plazo;
char* algoritmo_ingreso_a_ready;
char* alfa;
char* tiempo_suspension;
char* log_level;

void crear_logger_kernel();
void crear_config_kernel();
void extraer_parametros_kernel();
void enviar_saludo(int, t_log*);
void esperar_saludo(int, t_log*); 

bool hs_client_to_module_valid(int, hs_code, hs_code, t_log*); //mejor void no?

// -------------------------------------------------------
// Programa principal (kernel_main.c)
// -------------------------------------------------------

int main(){
	crear_logger_kernel();
    crear_config_kernel();
    extraer_parametros_kernel();
	log_info(logger_kernel, "Inicio de Kernel.");

    /*-------- Ejemplo de funcionamiento de pos() y wait() --------*/
    sem_init(&hay_pcbs_en_new, 0, 0);

    procesos_existentes_en_sistema = list_create();
    cola_new = list_create();

    //Descomentar cuantos pcbs desee crear. El post()/signal del semaforo esta dentro de crear_pcb()
    crear_pcb("Archivo_random 1", 10, logger_kernel);
    //crear_pcb("Archivo_random 2", 30, logger_kernel);
    //crear_pcb("Archivo_random 3", 5, logger_kernel);

    sem_wait(&hay_pcbs_en_new);

    t_pcb *proceso = list_get(cola_new, 0);
    printf("Longitud de lista: %d\n",list_size(cola_new));
    printf("Nombre del archivo: %s\n",proceso->pc);

    if(list_size(cola_new) == 0){
        printf("Lista vacia\n");
    } else if(list_size(cola_new) == 1){
        printf("Lista con 1 elemento\n");
    } else if(list_size(cola_new) > 1){
        printf("Lista con mas de 1 elemento\n");
    }
    
    liberar_pcb(proceso);
    list_remove(cola_new, 0);
    list_remove(procesos_existentes_en_sistema, 0);
    printf("Longitud de lista despues de liberar el primer pcb de la lista: %d\n",list_size(cola_new));
    //printf("\nNombre del archivo: %s\n",proceso->pc); Como fue liberado da segmentation fault

    list_destroy(procesos_existentes_en_sistema);
    list_destroy(cola_new);
    /*-------- Ejemplo de funcionamiento de pos() y wait() --------*/


    /* Chequear si todas las listas son utiles logica/teoricamente. Por ej, EXEC no es una lista. */
    //cola_ready = list_create();
    //cola_blocked = list_create();
    //cola_susp_ready = list_create();
    //cola_susp_blocked = list_create();


	// -------------------------------------------------------
	// Conexion y handshake con Memoria. 
    // Pareciera que en realidad esta conexion la hace dentro de los planificadores, como por ej el de Largo Plazo al crear un nuevo proceso en memoria, y no asi externamente por si sola.
	// -------------------------------------------------------

	log_trace(logger_kernel, "Inicio de conexion con Memoria.");
	int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_kernel);

	if(fd_conexion_memoria != -1){
        //log_info(logger_kernel, "Inicio de handshake.");
        hs_client_to_module_valid(fd_conexion_memoria, HSKERNEL, HSMEMORIA, logger_kernel);
		close(fd_conexion_memoria);
    }
	else{
        log_error(logger_kernel, "Error al conectar con la memoria");
		//se hace close del socket -1?
        //return;
    }

	// -------------------------------------------------------
	// Conexion y handshake con IO (como server)
	// -------------------------------------------------------
	
	log_trace(logger_kernel, "Inicio de conexion con IO.");
	int fd_escucha_io = iniciar_servidor(puerto_escucha_io, logger_kernel);
	int fd_conexion_io = -1;

	if(fd_escucha_io != -1)
	{
		log_info(logger_kernel, "Esperando solicitudes de conexion...");
		fd_conexion_io = esperar_cliente(fd_escucha_io, logger_kernel);
	}
	if(fd_conexion_io != -1)
    {
        log_info(logger_kernel, "Inicio de handshake.");
        esperar_saludo(fd_conexion_io, logger_kernel);
		close(fd_conexion_io);
		close(fd_escucha_io);
    }

	// -------------------------------------------------------
	// Conexion y handshake con CPU (Dispatch) (como server)
	// -------------------------------------------------------

	log_trace(logger_kernel, "Inicio de conexion con CPU (Dispatch).");
	int fd_escucha_cpu_dispatch = iniciar_servidor(puerto_escucha_dispatch, logger_kernel);
	int fd_conexion_cpu_dispatch = -1;
	
	if(fd_escucha_cpu_dispatch != -1)
	{
		log_info(logger_kernel, "Esperando solicitudes de conexion...");
		fd_conexion_cpu_dispatch = esperar_cliente(fd_escucha_cpu_dispatch, logger_kernel);
	}
	if(fd_conexion_cpu_dispatch != -1)
    {
        log_info(logger_kernel, "Inicio de handshake.");
        esperar_saludo(fd_conexion_cpu_dispatch, logger_kernel);
		close(fd_conexion_cpu_dispatch);
		close(fd_escucha_cpu_dispatch);
    }

	// -------------------------------------------------------
	// Conexion y handshake con CPU (Interrupt) (como server)
	// -------------------------------------------------------

	log_trace(logger_kernel, "Inicio de conexion con CPU (Interrupt).");
	int fd_escucha_cpu_interrupt = iniciar_servidor(puerto_escucha_interrupt, logger_kernel);
	int fd_conexion_cpu_interrupt = -1;
	
	if(fd_escucha_cpu_interrupt != -1)
	{
		log_info(logger_kernel, "Esperando solicitudes de conexion...");
		fd_conexion_cpu_interrupt = esperar_cliente(fd_escucha_cpu_interrupt, logger_kernel);
	}
	if(fd_conexion_cpu_interrupt != -1)
    {
        log_info(logger_kernel, "Inicio de handshake.");
        esperar_saludo(fd_conexion_cpu_interrupt, logger_kernel);
		close(fd_conexion_cpu_interrupt);
		close(fd_escucha_cpu_interrupt);
    }

	log_info(logger_kernel, "Fin de Kernel.");
	log_destroy(logger_kernel);
	config_destroy(config_kernel);
	return EXIT_SUCCESS;
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (kernel_utils.c)
// -------------------------------------------------------

void crear_logger_kernel()
{
    if((logger_kernel = log_create("kernel.log", "KERNEL", true, LOG_LEVEL_TRACE)) == NULL)
    {
        printf("Error. No se pudo crear el logger.");
        abort();
    }
}

void crear_config_kernel()
{
    if((config_kernel = config_create("../kernel.config")) == NULL)
    {
        log_error(logger_kernel, "Error. No se pudo crear el config.");
        abort();
    }
}

void extraer_parametros_kernel()
{
	ip_memoria = config_get_string_value(config_kernel, "IP_MEMORIA");
    puerto_memoria = config_get_string_value(config_kernel, "PUERTO_MEMORIA");
    puerto_escucha_dispatch = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_DISPATCH");
    puerto_escucha_interrupt = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_INTERRUPT");
    puerto_escucha_io = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_IO");
    algoritmo_corto_plazo = config_get_string_value(config_kernel, "ALGORITMO_CORTO_PLAZO");
    algoritmo_ingreso_a_ready = config_get_string_value(config_kernel, "ALGORITMO_INGRESO_A_READY");
    alfa = config_get_string_value(config_kernel, "ALFA");
    tiempo_suspension = config_get_string_value(config_kernel, "TIEMPO_SUSPENSION");
    log_level = config_get_string_value(config_kernel, "LOG_LEVEL");
}

void enviar_saludo(int fd_conexion, t_log* logger) // se puede dejar en /utils/cliente.c y /utils/cliente.h
{
    int handshake = 777;
	int result;
	if(send(fd_conexion, &handshake, sizeof(int), 0) == -1)
    {
        log_error(logger, "Error. No se pudo enviar el saludo (%s).", strerror(errno));
        return;
    }
    log_info(logger, "Esperando respuesta del servidor...");
	if(recv(fd_conexion, &result, sizeof(int), MSG_WAITALL) == -1)
    {
        log_error(logger, "Error. No se pudo recibir la respuesta (%s).", strerror(errno));
        return;
    }
	if(result == 1)
		log_info(logger, "Handshake exitoso.");
	else
		log_error(logger, "Error. Lo recibido y lo enviado no coinciden.");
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
    
    // Mando estado del handshake. Confirmacion o no de la conexion.
    send(socket_server, &HS_Send_A, sizeof(int), 0);

    return (HS_Send_A == HSOK);
}
#include <utils/cliente.h>

#define FIN_DE_IO 1
#define DESCONEXION 0

// -------------------------------------------------------
// Variables globales y prototipos de funciones (io_utils.h)
// -------------------------------------------------------

t_log* logger_io;
t_config* config_io;
char* ip_kernel;
char* puerto_kernel;
char* log_level;
int fd_conexion = -1;

void crear_logger_io(void);
void crear_config_io(void);
void extraer_parametros_io(void);
void iniciar_programa(int);
void enviar_saludo(t_log*);
void enviar_identificacion(char*);
void esperar_peticiones(void);
void esperar_PID(int*);
void esperar_tiempo(int*);
void enviar_mensaje_kernel(int);
void cerrar_socket(int);
void finalizar_ok(void);
void finalizar_con_error(void);

// -------------------------------------------------------
// Programa principal (io_main.c)
// -------------------------------------------------------

int main(int argc, char* argv[])
{
    iniciar_programa(argc);
    char* id_dispositivo = argv[1];

    log_trace(logger_io, "Inicio de conexion con Kernel.");
    if((fd_conexion = crear_conexion(ip_kernel, puerto_kernel, logger_io)) == -1)
        finalizar_con_error();
   
    log_info(logger_io, "Inicio de handshake.");
    enviar_saludo(logger_io);

    log_info(logger_io, "Inicio de identificacion.");
    enviar_identificacion(id_dispositivo);
    
    log_info(logger_io, "Inicio de manejo de peticiones.");
    esperar_peticiones();

    finalizar_ok();
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (io_utils.c)
// -------------------------------------------------------

void crear_logger_io()
{
    if((logger_io = log_create("io.log", "IO", true, LOG_LEVEL_TRACE)) == NULL)
    {
        printf("Error. No se pudo crear el logger.");
        exit(EXIT_FAILURE);
    }
}

void crear_config_io()
{
    if((config_io = config_create("./io.config")) == NULL) // ejecutar desde /src.
    {
        log_error(logger_io, "Error. No se pudo crear el config.");
        log_destroy(logger_io);
        exit(EXIT_FAILURE);
    }
}

void extraer_parametros_io()
{
    ip_kernel = config_get_string_value(config_io, "IP_KERNEL");
    puerto_kernel = config_get_string_value(config_io, "PUERTO_KERNEL");
    log_level = config_get_string_value(config_io, "LOG_LEVEL");
}

void cerrar_socket(int fd_socket) // si el socket es -1, no hace nada.
{
	if(fd_socket != -1)
		if(close(fd_socket) == -1)
			log_error(logger_io, "Error. No se pudo cerrar el socket (%s).", strerror(errno)); // ojo que usa un logger global.
}

void finalizar_con_error()
{
    log_info(logger_io, "Fin del programa (FAILURE).");
    log_destroy(logger_io);
    config_destroy(config_io);
    cerrar_socket(fd_conexion);
    exit(EXIT_FAILURE);
}

void finalizar_ok()
{
    log_info(logger_io, "Fin del programa (SUCCESS).");
    log_destroy(logger_io);
    config_destroy(config_io);
    cerrar_socket(fd_conexion);
    exit(EXIT_SUCCESS);
}

void iniciar_programa(int argc)
{
    crear_logger_io();
    crear_config_io();
    extraer_parametros_io();
    if (argc != 2)
    {
        log_error(logger_io, "Error. Debe ingresarse un nombre de dispositivo de IO como parametro de entrada.");
        finalizar_con_error();
    }
}

void enviar_saludo(t_log* logger) // para hacerla generica, agregar un parametro para el fd_socket.
{
    int buffer = HANDSHAKE;
	int resultado;
	if(send(fd_conexion, &buffer, sizeof(int), 0) == -1)
    {
        log_error(logger, "Error. No se pudo enviar el saludo (%s).", strerror(errno));
        finalizar_con_error();
    }
    log_info(logger, "Esperando respuesta del servidor...");
	if(recv(fd_conexion, &resultado, sizeof(int), MSG_WAITALL) == -1)
    {
        log_error(logger, "Error. No se pudo recibir la respuesta (%s).", strerror(errno));
        finalizar_con_error();
    }
	if(resultado != 1)
    {   log_error(logger, "Error en el handshake (los protocolos no coinciden).");
        finalizar_con_error();
    }
	log_info(logger, "Handshake exitoso.");
}

void enviar_identificacion(char* id)
{
    int bytes_enviados = send(fd_conexion, id, strlen(id)+1, 0);
    if(bytes_enviados == -1)
    {
        log_error(logger_io, "Error. No se pudo enviar el nombre del dispositivo (%s).", strerror(errno));
        finalizar_con_error();
    }
    log_debug(logger_io, "Se enviaron %d bytes.", bytes_enviados);
}

void esperar_peticiones()
{
    while(true) // loop de recibir, dormir y avisar.
    {
        int pid;
        esperar_PID(&pid);
        int tiempo;
        esperar_tiempo(&tiempo);

        log_info(logger_io, "PID: %d - Inicio de IO - Tiempo: %d.", pid, tiempo);
        usleep(tiempo); // en microsegundos.
        log_info(logger_io, "PID: %d - Fin de IO.", pid);

        enviar_mensaje_kernel(FIN_DE_IO);
    }
}

void esperar_PID(int* buffer_pid)
{
    int bytes_recibidos = -1;

    log_info(logger_io, "Esperando PID...");
    bytes_recibidos = recv(fd_conexion, buffer_pid, sizeof(int), 0);
    if(bytes_recibidos == -1)
    {
        log_error(logger_io, "Error. No se pudo recibir el PID (%s).", strerror(errno));
        finalizar_con_error();
    }
    if(bytes_recibidos == 0) 
    {
        log_error(logger_io, "Error. El remitente cerro la conexion.");
        finalizar_con_error();
    }
    log_debug(logger_io, "Se recibieron %d bytes.", bytes_recibidos);
}

void esperar_tiempo(int* buffer_tiempo)
{
    int bytes_recibidos = -1;
    
    log_info(logger_io, "Esperando tiempo de IO...");
    bytes_recibidos = recv(fd_conexion, buffer_tiempo, sizeof(int), 0);
    if(bytes_recibidos == -1)
    {
        log_error(logger_io, "Error. No se pudo recibir el tiempo de IO (%s).", strerror(errno));
        finalizar_con_error();
    }
    if(bytes_recibidos == 0) 
    {
        log_error(logger_io, "Error. El remitente cerro la conexion.");
        finalizar_con_error();
    }
    log_debug(logger_io, "Se recibieron %d bytes.", bytes_recibidos);
}

void enviar_mensaje_kernel(int codigo_mensaje)
{
    int bytes_enviados = -1;
    int buffer_mensaje = codigo_mensaje;

    bytes_enviados = send(fd_conexion, &buffer_mensaje, sizeof(int), 0);
    if(bytes_enviados == -1)
    {
        log_error(logger, "Error. No se pudo enviar el mensaje (%s).", strerror(errno));
        finalizar_con_error();
    }
    log_debug(logger_io, "Se enviaron %d bytes.", bytes_enviados);
}
#include <utils/utils.h>
#include <utils/structs_hs.h>
#include "ciclo_de_instrucciones.h"

// -------------------------------------------------------
// Variables globales y prototipos de funciones (cpu_utils.h)
// -------------------------------------------------------

t_log* logger_cpu;
t_config* config_cpu;

char* ip_memoria;
char* puerto_memoria;
char* ip_kernel;
char* puerto_kernel_dispatch;
char* puerto_kernel_interrupt;
char* entradas_tlb;
char* reemplazo_tlb;
char* entradas_cache;
char* reemplazo_cache;
char* retardo_cache;
char* log_level;

void crear_logger_cpu(void);
void crear_config_cpu(void);
void extraer_parametros_cpu(void);

// -------------------------------------------------------
// Programa principal (cpu_main.c)
// -------------------------------------------------------

int main(int argc, char* argv[]){
    crear_logger_cpu();
    crear_config_cpu();
    extraer_parametros_cpu();
    log_info(logger_cpu, "Inicio de CPU.");
    char* id_cpu = argv[1];

    // -------------------------------------------------------
    // Conexion con Memoria
    // -------------------------------------------------------

    log_trace(logger_cpu, "Inicio de conexion con Memoria.");
    int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_cpu);

    if(fd_conexion_memoria != -1){
        log_info(logger_cpu, "Inicio de handshake.");
        hs_client_to_module_valid(fd_conexion_memoria, HSCPU, HSMEMORIA, logger_cpu);
        //close(fd_conexion_memoria);
    }

    // -------------------------------------------------------
    // Conexion con Kernel (Dispatch)
    // -------------------------------------------------------

    log_trace(logger_cpu, "Inicio de conexion con Kernel (Dispatch).");
    int fd_conexion_kernel_dispatch = crear_conexion(ip_kernel, puerto_kernel_dispatch, logger_cpu);
    if(fd_conexion_kernel_dispatch != -1){
        log_info(logger_cpu, "Inicio de handshake.");
        if(hs_client_to_module_valid(fd_conexion_kernel_dispatch, HSCPU, HSKERNEL, logger_cpu)){
            t_package* paquete_id = crear_paquete(CPU_ID, buffer_vacio());

            int32_t tamanio_id = string_length(id_cpu) + 1;

            agregar_a_paquete(paquete_id, id_cpu, tamanio_id);
            enviar_paquete(paquete_id, fd_conexion_kernel_dispatch);
            eliminar_paquete(paquete_id);
        }

        //close(fd_conexion_kernel_dispatch);
        } else{
        log_error(logger_cpu, "Error al conectar con Kernel Interrupt");
    }
    
    // -------------------------------------------------------
    // Conexion con Kernel (Interrupt)
    // -------------------------------------------------------

    log_trace(logger_cpu, "Inicio de conexion con Kernel (Interrupt).");
    int fd_conexion_kernel_interrupt = crear_conexion(ip_kernel, puerto_kernel_interrupt, logger_cpu);
    if(fd_conexion_kernel_interrupt != -1){
        log_info(logger_cpu, "Inicio de handshake.");
        hs_client_to_module_valid(fd_conexion_kernel_interrupt, HSCPUINTERRUPTION, HSKERNEL, logger_cpu);
        /*if(hs_client_to_module_valid(fd_conexion_kernel_interrupt, HSCPUINTERRUPTION, HSKERNEL, logger_cpu) == HSOK){
            t_package* paquete_id = crear_paquete(CPU_ID, buffer_vacio());

            int32_t tamanio_id = string_length(tamanio_id) + 1;

            agregar_a_paquete(paquete_id, id_cpu, tamanio_id);
            enviar_paquete(paquete_id, fd_conexion_kernel_interrupt);
            eliminar_paquete(paquete_id);
        }*/
        //send(fd_conexion_kernel_interrupt, id_cpu, strlen(id_cpu)+1, 0);}
        close(fd_conexion_kernel_interrupt);
    }
    
    // -------------------------------------------------------
    // Ciclo de instrucciones
    // -------------------------------------------------------
    
    t_contexto_cpu* cpu = malloc(sizeof(t_contexto_cpu));
    cpu->flag_desalojo = 0;
    cpu->fin_de_pseucodigo = 0;
    cpu->pc = 0;

    while(cpu->fin_de_pseucodigo == 0){
        //Recibro proceso a ejecutar
        recibir_proceso_a_ejecutar(logger_cpu, fd_conexion_kernel_dispatch, cpu);

        //Ciclo de Instrucciones
        do{
            fetch(logger_cpu, cpu, fd_conexion_memoria);
            decode(cpu);
            execute(logger_cpu, cpu);
            //cpu->pc++;
        } while(cpu->flag_desalojo == 0);

        //If motivo_de_desalojo != Nada Envio a Kernel
        if(cpu->motivo_desalojo != CONTINUE && cpu->motivo_desalojo != SEGFAULT ){
            comunicar_desalojo_a_kernel(cpu, fd_conexion_kernel_dispatch);
        }
    }

/*
    for(int i= 0; i<4; i++){
            //Recibro proceso a ejecutar
        recibir_proceso_a_ejecutar(logger_cpu, fd_conexion_kernel_dispatch, cpu);

        //Ciclo de Instrucciones
        do{
            fetch(logger_cpu, cpu, fd_conexion_memoria);
            decode(cpu);
            execute(logger_cpu, cpu);
            cpu->pc++;
        } while(cpu->flag_desalojo == 0);

        //If motivo_de_desalojo != Nada Envio a Kernel
        if(cpu->motivo_desalojo != CONTINUE && cpu->motivo_desalojo != SEGFAULT ){
            comunicar_desalojo_a_kernel(cpu, fd_conexion_kernel_dispatch);
        }
    }
*/








    //Nota: La CPU finalizaria cuando lea que la ultima instruccion es vacio. Cambiaria Flag fin de pseucodigo. Caso segFault

    /*
    flag_desalojo: se activa cuando el Kernel decide desalojar el proceso (por ejemplo, por fin de quantum en Round Robin).
    flag_interrupt: se activa cuando llega una interrupción externa (por ejemplo, una señal desde el Kernel).
    flag_fin_programa: se activa cuando el proceso finaliza su ejecución (instrucción EXIT o error irrecuperable).

    En execute(), si se ejecuta una instrucción EXIT, ahí deberías setear flag_fin_programa = true.
    Si en execute() se ejecuta una instrucción bloqueante (como I/O), podrías setear flag_desalojo = true.
    Si en otro hilo llega una interrupción, puede setear flag_interrupt = true.
    */
    

    log_info(logger_cpu, "Fin del programa.");
    log_destroy(logger_cpu);
    config_destroy(config_cpu);
    return 0;
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (utils_cpu.c)
// -------------------------------------------------------

void crear_logger_cpu(){
    if((logger_cpu = log_create("cpu.log", "CPU", true, LOG_LEVEL_TRACE)) == NULL)
    {
        printf("Error. No se pudo crear el logger.");
        abort();
    }
}

void crear_config_cpu(){
    if((config_cpu = config_create("./cpu.config")) == NULL) // ejecutar desde /src.
    {
        log_error(logger_cpu, "Error. No se pudo crear el config.");
        abort();
    }
}

void extraer_parametros_cpu(){
    ip_memoria = config_get_string_value(config_cpu, "IP_MEMORIA");
    puerto_memoria = config_get_string_value(config_cpu, "PUERTO_MEMORIA");
    ip_kernel = config_get_string_value(config_cpu, "IP_KERNEL");
    puerto_kernel_dispatch = config_get_string_value(config_cpu, "PUERTO_KERNEL_DISPATCH");
    puerto_kernel_interrupt = config_get_string_value(config_cpu, "PUERTO_KERNEL_INTERRUPT");
    entradas_tlb = config_get_string_value(config_cpu, "ENTRADAS_TLB");
    reemplazo_tlb = config_get_string_value(config_cpu, "REEMPLAZO_TLB");
    entradas_cache = config_get_string_value(config_cpu, "ENTRADAS_CACHE");
    reemplazo_cache = config_get_string_value(config_cpu, "REEMPLAZO_CACHE");
    retardo_cache = config_get_string_value(config_cpu, "RETARDO_CACHE");
    log_level = config_get_string_value(config_cpu, "LOG_LEVEL");
}
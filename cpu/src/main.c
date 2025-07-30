#include <utils/utils.h>
#include <utils/structs_hs.h>
#include "ciclo_de_instrucciones.h"
#include "utils_cpu.h"

// -------------------------------------------------------
// prototipos de funciones
// -------------------------------------------------------

void crear_logger_cpu(char*);
void crear_config_cpu(void);
void extraer_parametros_cpu(void);
void recibir_info_esquema_memoria(int);
void* escuchar_interrupciones_de_kernel(void*);

void eliminar_entradas_cache(t_log*, t_contexto_cpu*, int);
void eliminar_entradas_tlb(t_contexto_cpu*);

// -------------------------------------------------------
// Programa principal (cpu_main.c)
// -------------------------------------------------------

int main(int argc, char* argv[])
{
    if(argc != 2)
    {
        printf("Error. Se debe ingresar el ID de la CPU como parametro de entrada.\n");
        exit(EXIT_FAILURE);
    }
    crear_config_cpu();
    extraer_parametros_cpu();

    char* id_cpu = argv[1];
    char* nombre_archivo_log = string_new();
    string_append(&nombre_archivo_log, id_cpu);
    string_append(&nombre_archivo_log, ".log");
    crear_logger_cpu(nombre_archivo_log);
    free(nombre_archivo_log);
    log_info(logger_cpu, "Inicio de CPU.");

    // -------------------------------------------------------
    // Conexion con Memoria
    // -------------------------------------------------------

    log_trace(logger_cpu, "Inicio de conexion con Memoria.");
    int fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_cpu);

    if(fd_conexion_memoria != -1){
        log_info(logger_cpu, "Inicio de handshake.");
        hs_client_to_module_valid(fd_conexion_memoria, HSCPU, HSMEMORIA, logger_cpu);

        recibir_info_esquema_memoria(fd_conexion_memoria);
        log_info(logger_cpu, "TAMANIO DE PAGINA: %d", tam_pagina);
        log_info(logger_cpu, "ENTRADAS POR TABLA: %d", entradas_por_tabla);
        log_info(logger_cpu, "CANTIDAD DE NIVELES: %d", cantidad_niveles);

        //close(fd_conexion_memoria);
    }

    // -------------------------------------------------------
    // Conexion con Kernel (Dispatch)
    // -------------------------------------------------------

    log_trace(logger_cpu, "Inicio de conexion con Kernel (Dispatch).");
    fd_conexion_kernel_dispatch = crear_conexion(ip_kernel, puerto_kernel_dispatch, logger_cpu);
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
    fd_conexion_kernel_interrupt = crear_conexion(ip_kernel, puerto_kernel_interrupt, logger_cpu);
    if(fd_conexion_kernel_interrupt != -1){
        log_info(logger_cpu, "Inicio de handshake.");
        //hs_client_to_module_valid(fd_conexion_kernel_interrupt, HSCPUINTERRUPTION, HSKERNEL, logger_cpu);
        
        if(hs_client_to_module_valid(fd_conexion_kernel_interrupt, HSCPUINTERRUPTION, HSKERNEL, logger_cpu)){
            t_package* paquete_id = crear_paquete(CPU_ID, buffer_vacio());
            int32_t tamanio_id = string_length(id_cpu) + 1;
            agregar_a_paquete(paquete_id, id_cpu, tamanio_id);
            enviar_paquete(paquete_id, fd_conexion_kernel_interrupt);
            eliminar_paquete(paquete_id);
        }
        
        //send(fd_conexion_kernel_interrupt, id_cpu, strlen(id_cpu)+1, 0);}
        //close(fd_conexion_kernel_interrupt);
    }

    paquetes_interrupt = list_create();
    pthread_create(&thr_recibir_interrupciones, 0, escuchar_interrupciones_de_kernel, NULL);
    pthread_detach(thr_recibir_interrupciones);
    
    pthread_mutex_init(&mutex_hay_interrupt_srt_pendiente, 0);
    
    // -------------------------------------------------------
    // Ciclo de instrucciones
    // -------------------------------------------------------
    
    t_contexto_cpu* cpu = malloc(sizeof(t_contexto_cpu));
    cpu->pid = -1;
    cpu->pc = 0;
    cpu->instruccion = NULL;
    cpu->instruccion_tipo = UNKNOWN_INSTRUCTION;
    cpu->instruccion_parametros = NULL;
    cpu->flag_desalojo = 0;
    cpu->motivo_desalojo = CONTINUE;
    cpu->flag_fin_programa = 0;
    cpu->salida_mmu = NULL;
    cpu->estado_cache = setear_estado_cache();
    cpu->estado_tlb = setear_estado_tlb();
    cpu->puntero_clock = 0;
    cpu->flag_interrupt_srt = 0;

    if(cpu->estado_cache == CACHE_ACTIVADA){
        iniciar_cache();
    }

    if(cpu->estado_tlb == TLB_ACTIVADA){
        iniciar_tlb();
    }

    while(1){
        //Tiene un receive bloqueante que permite a la CPU esperar sin espera activa
        recibir_proceso_a_ejecutar(logger_cpu, fd_conexion_kernel_dispatch, cpu);

        //Ciclo de Instrucciones
        do{
            fetch(logger_cpu, cpu, fd_conexion_memoria);
            decode(logger_cpu, cpu, fd_conexion_memoria);
            execute(logger_cpu, cpu, fd_conexion_memoria);
            check_interrupt(logger_cpu, cpu);
            
            if (cpu->flag_desalojo == 0){
                cpu->instruccion_tipo = UNKNOWN_INSTRUCTION;
                free(cpu->instruccion);
                cpu->instruccion = NULL;
                string_array_destroy(cpu->instruccion_parametros);
                cpu->instruccion_parametros = NULL;
            }
        } while(cpu->flag_desalojo == 0 && cpu->flag_interrupt_srt == 0 && cpu->flag_fin_programa == 0);
        //flag desalojo viene por syscalls desalojantes
        //flag fin programa es por fin del archivo de pseudocodigo
        //flag interrupt srt es por interrupcion recibida desde kernel

        //cuidado con borrar el pid antes. LAST: Debido a los usleep que hay al escribir en memoria, si esto se coloca despues de desalojar el usleep da tiempo a eliminar el pid de memoria
        if((cpu->motivo_desalojo != CONTINUE && cpu->motivo_desalojo != M_INIT_PROC && cpu->flag_desalojo == 1) || (cpu->motivo_desalojo == M_INTERRUPT)){
            if(cpu->estado_cache == CACHE_ACTIVADA){ eliminar_entradas_cache(logger_cpu, cpu, fd_conexion_memoria); }
            if(cpu->estado_tlb == TLB_ACTIVADA){ eliminar_entradas_tlb(cpu); }
        }

        //Si existe un motivo de desalojo, comunico a kernel para que tome el control
        if((cpu->motivo_desalojo != CONTINUE && cpu->flag_desalojo == 1) || (cpu->motivo_desalojo == M_INTERRUPT))
        {
            pthread_mutex_lock(&mutex_hay_interrupt_srt_pendiente);
            hay_interrupt_srt_pendiente = false;
            pthread_mutex_unlock(&mutex_hay_interrupt_srt_pendiente);
            comunicar_desalojo_a_kernel(cpu, fd_conexion_kernel_dispatch);
            limpiar_contexto_cpu(cpu);
        }

        flag_global_interrupt = 0;
        cpu->flag_interrupt_srt = 0;
        cpu->motivo_desalojo = CONTINUE;
    }

    log_info(logger_cpu, "Fin del programa.");
    log_destroy(logger_cpu);
    config_destroy(config_cpu);
    return 0;
}

// -------------------------------------------------------
// Cuerpo de funciones auxiliares (utils_cpu.c)
// -------------------------------------------------------

void crear_config_cpu(){
    if((config_cpu = config_create("./cpu.config")) == NULL){ //ejecutar desde /src.
        printf("Error. No se pudo crear el config.");
        abort();
    }
}

void extraer_parametros_cpu(){
    ip_memoria = config_get_string_value(config_cpu, "IP_MEMORIA");
    puerto_memoria = config_get_string_value(config_cpu, "PUERTO_MEMORIA");
    ip_kernel = config_get_string_value(config_cpu, "IP_KERNEL");
    puerto_kernel_dispatch = config_get_string_value(config_cpu, "PUERTO_KERNEL_DISPATCH");
    puerto_kernel_interrupt = config_get_string_value(config_cpu, "PUERTO_KERNEL_INTERRUPT");
    entradas_tlb = config_get_int_value(config_cpu, "ENTRADAS_TLB");
    reemplazo_tlb = config_get_string_value(config_cpu, "REEMPLAZO_TLB");
    entradas_cache = config_get_int_value(config_cpu, "ENTRADAS_CACHE");
    reemplazo_cache = config_get_string_value(config_cpu, "REEMPLAZO_CACHE");
    retardo_cache = config_get_int_value(config_cpu, "RETARDO_CACHE");
    log_level = config_get_string_value(config_cpu, "LOG_LEVEL");
}

void crear_logger_cpu(char* nombre_archivo_log){
    if((logger_cpu = log_create(nombre_archivo_log, "CPU", true, log_level_from_string(log_level))) == NULL){
        printf("Error. No se pudo crear el logger.");
        abort();
    }
}

void recibir_info_esquema_memoria(int socket_memoria){
    t_package* paquete = recibir_paquete(socket_memoria);
    t_list* lista_de_elementos_del_paquete  = deserealizar_paquete(paquete);
    tam_pagina = *((int *)list_get(lista_de_elementos_del_paquete, 0));
    entradas_por_tabla = *((int *)list_get(lista_de_elementos_del_paquete, 1));
    cantidad_niveles = *((int *)list_get(lista_de_elementos_del_paquete, 2));
    list_destroy_and_destroy_elements(lista_de_elementos_del_paquete, free);
    eliminar_paquete(paquete);
}

void* escuchar_interrupciones_de_kernel(void* args){
    bool error = false;
    while(!error){
        t_package* paquete_interrupcion = recibir_paquete(fd_conexion_kernel_interrupt);
        switch(paquete_interrupcion->codigo_operacion){
            case RECIBIR_INTERRUPCION:
                flag_global_interrupt = 1;
                pthread_mutex_lock(&mutex_hay_interrupt_srt_pendiente);
                hay_interrupt_srt_pendiente = true;
                pthread_mutex_unlock(&mutex_hay_interrupt_srt_pendiente);
                log_warning(logger_cpu, "Hay interrupcion SRT pendiente (kernel esta esperando confirmacion).");
                break;
            default:
                error = true;
                break;
        }
        eliminar_paquete(paquete_interrupcion);
    }
    return NULL;
}

//TODO: ordenar en cache y tlb.c

void eliminar_entradas_cache(t_log* logger, t_contexto_cpu* cpu, int socket_memoria){
    //por cada entrada
    for(int i = 0; i < entradas_cache; i++){
        t_entrada_cache* entrada = list_get(lista_entradas_cache, i);

        //Valido que las entradas a eliminar pertenezcan al proceso que esta desalojando en este ciclo de ejecucion
        if(cpu->pid == entrada->pid){
            //pregunto bit modificado
            if(entrada->bit_modificado == 1){
                actualizar_frame_en_memoria(logger, socket_memoria, entrada);
            }

            //Pregunto si el bit esta ocupado, si lo esta, limpiarlo.
            //log_info(logger_cpu,"ENTRADA CACHE NRO %d. Valor del bit de bitmap: %d", i, bitarray_test_bit(bitmap_cache, i));
            if(bitarray_test_bit(bitmap_cache, i) == 1){
                //No elimino la entrada, simplemente marco que su bit en el bitmap como disponible
                bitarray_clean_bit(bitmap_cache, i);
            }
        }

    }
}

//Old: Puede que no esten todas las entradas cargadas y el list_remove daria error ( = list_remove(lista_entradas_cache, 0); )
//Me corrijo: La cantidad de entradas siempre se carga a la lista de entradas de cache en iniciar_cache()

void eliminar_entradas_tlb(t_contexto_cpu* cpu){
    //por cada entrada
    for(int i = 0; i < entradas_tlb; i++){
        t_entrada_tlb* entrada = list_get(lista_entradas_tlb, i);

        //Valido que las entradas a eliminar pertenezcan al proceso que esta desalojando en este ciclo de ejecucion
        if(cpu->pid == entrada->pid){
            //Pregunto si el bit esta ocupado, si lo esta, limpiarlo.
            //log_info(logger_cpu,"ENTRADA TLB NRO %d. Valor del bit de bitmap: %d", i, bitarray_test_bit(bitmap_tlb, i));
            if(bitarray_test_bit(bitmap_tlb, i) == 1){
                //marco que su bit en el bitmap como disponible
                bitarray_clean_bit(bitmap_tlb, i);
            }
        }
    }
}
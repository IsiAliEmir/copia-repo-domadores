#ifndef CICLO_DE_INSTRUCCIONES_H
#define CICLO_DE_INSTRUCCIONES_H

#include <commons/log.h>
#include <utils/serializar_mensajes.h>
#include <utils/structs_hs.h>
#include "utils_cpu.h"
#include <math.h> //pow

/*Movido a structs_hs.h porque tmb Kernel lo utiliza en el P. Corto Plazo
typedef enum{
    CONTINUE,
    M_DUMP_MEMORY,
    M_IO,
    M_INIT_PROC,
    M_EXIT,
    INTERRUPCION,
    SEGFAULT
} t_motivo_desalojo;

*/
typedef enum{
    NOOP,
    WRITE,
    READ,
    GOTO,
    IO,
    INIT_PROC,
    DUMP_MEMORY,
    EXIT_PROC,
	UNKNOWN_INSTRUCTION
} t_instruccion;

typedef struct{
    int numero_frame;
    int desplazamiento;
} t_direccion_fisica;

typedef struct{
    uint32_t pid;
    uint32_t pc;

    char *instruccion; //String para tranformar en enum
    t_instruccion instruccion_tipo; //Util para switch en execute()

    char **instruccion_parametros; //Parametros de la instruccion

    int flag_desalojo;
    t_motivo_desalojo motivo_desalojo;

    //int fin_de_pseucodigo;
    int flag_fin_programa;

    //uint32_t base;
    //uint32_t limite;
    //uint32_t direccion_fisica;
    t_direccion_fisica* direccion_fisica;
} t_contexto_cpu;


void recibir_proceso_a_ejecutar(t_log*, int, t_contexto_cpu*);
void fetch(t_log*, t_contexto_cpu*, int);
void obtener_intruccion(t_log*, t_contexto_cpu*, int);
void decode(t_log*, t_contexto_cpu*, int);
t_direccion_fisica* mmu(t_log*, char*, int, int);
void execute(t_log*, t_contexto_cpu*, int);

void noop();
void write_mem(t_log*, t_contexto_cpu*, int);
void read_mem(t_log*, t_contexto_cpu*, int);
void go_to(t_contexto_cpu*);

void desalojar_cpu(t_contexto_cpu*, t_motivo_desalojo);
void comunicar_desalojo_a_kernel(t_contexto_cpu*, int);
void limpiar_contexto_cpu(t_contexto_cpu*);

#endif /* CICLO_DE_INSTRUCCIONES_H_ */
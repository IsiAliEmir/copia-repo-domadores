#ifndef CICLO_DE_INSTRUCCIONES_H
#define CICLO_DE_INSTRUCCIONES_H

#include <commons/log.h>
#include <utils/serializar_mensajes.h>
#include <utils/structs_hs.h>

typedef enum{
	INSTR_READ_MEM,
	INSTR_WRITE_MEM,
	PROCESS_EXIT,
	DUMP_MEMORY,
	INSTR_IO,
	PROCESS_CREATE,
	UNKNOWN_INSTRUCTION,
} t_instruccion;

typedef struct{
    uint32_t pid;
    uint32_t pc;
    //uint32_t base;
    //uint32_t limite;
    //uint32_t direccion_fisica;
    t_instruccion instruccion_tipo;
    char *instruccion;
    char **instruccion_parametros;
} t_contexto_cpu;

void recibir_proceso_a_ejecutar(t_log*, int, t_contexto_cpu*);
void fetch(t_log*, t_contexto_cpu*, int);
void obtener_intruccion(t_log*, t_contexto_cpu*, int);
void decode();
void execute();

#endif /* CICLO_DE_INSTRUCCIONES_H_ */
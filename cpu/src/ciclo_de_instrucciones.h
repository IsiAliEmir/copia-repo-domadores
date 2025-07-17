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
    //int indice_nro_entrada;
    int pid; //se lo asigno de la cpu
    int pagina;
    int frame;
    t_temporal* timestamp; //util para algoritmo de reemplazo fifo y lru
} t_entrada_tlb;

typedef struct{
    int indice_nro_entrada;
    int pid; //se lo asigno de la cpu
    int pagina;
    int frame_en_memoria;
    //char* contenido;
    void* contenido;

    int desplazamiento; //util en instruccion write_mem() cuando cache esta habilitada

    int bit_uso;
    int bit_modificado;
} t_entrada_cache;

typedef struct{
    union{
        t_direccion_fisica* direccion_fisica;
        t_entrada_cache* entrada_cache;
    };
} t_salida_mmu;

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

    //t_direccion_fisica* direccion_fisica;
    op_code estado_cache;
    op_code estado_tlb;
    t_salida_mmu* salida_mmu;
    int puntero_clock;

    int flag_interrupt_srt;
} t_contexto_cpu;


void recibir_proceso_a_ejecutar(t_log*, int, t_contexto_cpu*);
void fetch(t_log*, t_contexto_cpu*, int);
void obtener_intruccion(t_log*, t_contexto_cpu*, int);
void decode(t_log*, t_contexto_cpu*, int);
void execute(t_log*, t_contexto_cpu*, int);
void check_interrupt(t_log*, t_contexto_cpu*);

t_salida_mmu* mmu(t_log*, t_contexto_cpu*, int);
int obtener_numero_de_frame_en_memoria(t_log*, int, int, int);
void recibir_contenido_frame(int, t_entrada_cache*);
void actualizar_frame_en_memoria(t_log*, int, t_entrada_cache*);

void iniciar_cache();
op_code setear_estado_cache();
int obtener_indice_entrada_libre_cache();
t_entrada_cache* encontrar_entrada_con_numero_pagina_en_cache(int);
t_entrada_cache* seleccionar_entrada_a_reemplazar_segun_algoritmo_cache(t_contexto_cpu*);
t_entrada_cache* reemplazar_en_cache_con_clock(t_contexto_cpu*);
t_entrada_cache* reemplazar_en_cache_con_clock_modificado(t_contexto_cpu*);
t_entrada_cache* buscar_pagina_en_cache(t_log*, int, int, t_contexto_cpu*);

void iniciar_tlb();
op_code setear_estado_tlb();
int obtener_indice_entrada_libre_tlb();
t_entrada_tlb* encontrar_entrada_con_numero_pagina_en_tlb(int);
t_entrada_tlb* seleccionar_entrada_a_reemplazar_segun_algoritmo_tlb();
t_entrada_tlb* reemplazar_en_tlb_con_fifo();
t_entrada_tlb* reemplazar_en_tlb_con_lru();
t_entrada_tlb* buscar_pagina_en_tlb(t_log*, int, int, t_contexto_cpu*);

void noop();
void write_mem(t_log*, t_contexto_cpu*, int);
void read_mem(t_log*, t_contexto_cpu*, int);
void go_to(t_contexto_cpu*);

void desalojar_cpu(t_contexto_cpu*, t_motivo_desalojo);
void comunicar_desalojo_a_kernel(t_contexto_cpu*, int);
void limpiar_contexto_cpu(t_contexto_cpu*);

#endif /* CICLO_DE_INSTRUCCIONES_H_ */
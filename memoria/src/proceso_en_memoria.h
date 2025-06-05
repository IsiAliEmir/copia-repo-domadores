#ifndef PROCESO_EN_MEMORIA_H
#define PROCESO_EN_MEMORIA_H

#include <stdlib.h> //malloc
#include <commons/string.h> //Para funcion del string_duplicate()
#include <commons/collections/list.h>

#include <utils/serializar_mensajes.h>
//uint32_t

extern pthread_mutex_t mutex_lista_pids_memoria;
typedef struct{
    uint32_t pid;
    uint32_t pc;
    uint32_t tamanio;
    char* archivo;
    t_list* instrucciones;
} t_proceso;

t_proceso* crear_proceso_en_memoria(int, int, char* );
t_proceso* buscar_pid_en_memoria(int, t_list*);
void mostrar_instruccion(void*);

#endif /* PROCESO_EN_MEMORIA_H_ */

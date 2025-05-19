#include "proceso_en_memoria.h"

//Funcion para crear proceso en memoria. Campos importantes PID, PC y Instrucciones.
t_proceso* crear_proceso_en_memoria(int pid, int tamanio, char* archivo){
    t_proceso *proceso = malloc(sizeof(t_pcb));
    proceso->pid = pid;
    proceso->pc = 0; //Eliminar campo pc de t_pcb de procesos.c
    proceso->tamanio = tamanio; //En memoria, por ahora campo para info nomas
    proceso->archivo = string_duplicate(archivo); //EN memoria, por ahora campo para info nomas
    proceso->instrucciones = NULL;

    return proceso;
}

//Funcion a usar en list_iterate para printear y ver que se almacenaron bien los strings de las instrucciones 
void mostrar_instruccion(void* instruccion_void){
    char* instruccion = (char*)instruccion_void;
    printf("Instrucción: %s\n", instruccion);
}
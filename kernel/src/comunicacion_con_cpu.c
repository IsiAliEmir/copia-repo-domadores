#include "comunicacion_con_cpu.h"

//t_list* lista_cpus_disponibles = NULL;

/*
bool cpu_esta_disponible(void* ptr){
	t_cpu_conexion* cpu = (t_cpu_conexion*) ptr;
	return cpu->estado == DISPONIBLE;
}

bool hay_cpus_disponibles(t_list* lista_cpus){
	return list_any_satisfy(lista_cpus, cpu_esta_disponible);
}

t_cpu_conexion* tomar_primera_cpu_disponible(t_list* lista_cpus){
	t_list* lista_cpus_disponibles = list_filter(lista_cpus, cpu_esta_disponible);

	return list_get(lista_cpus_disponibles,0);
}
*/

void enviar_proceso_a_cpu(t_cpu_conexion* cpu, t_cpu_conexion_interrupt* cpu_interrupt, t_pcb* proceso){
    cpu->pid_proceso_ejecutando = proceso->pid; //cpu sabe que proceso se encuentra ejecutando
    cpu_interrupt->pid_proceso_ejecutando = proceso->pid;
    t_package* paquete = crear_paquete(DISPATCH_PROCESO, buffer_vacio());
    agregar_a_paquete(paquete, &(proceso->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(proceso->pc), sizeof(uint32_t));
    enviar_paquete(paquete, cpu->socket);
    eliminar_paquete(paquete);
}

//Funcion para buscar cpus en sistema por nombre
t_cpu_conexion_interrupt* encontrar_cpu_por_nombre(char* nombre_buscado){
    t_cpu_conexion_interrupt* cpu_buscado = NULL;
    for (int i = 0; i < list_size(lista_cpus_interrupt); i++){
        cpu_buscado = (t_cpu_conexion_interrupt*)list_get(lista_cpus_interrupt, i);
        if(cpu_buscado != NULL && strcmp(cpu_buscado->id, nombre_buscado) == 0){
            return cpu_buscado;
        }
    }
    return NULL;
}

t_cpu_conexion_interrupt* encontrar_cpu_por_pid(int pid_buscado){ //utiliza lista_cpus_interrupt, que es una lista de cpus en sistema (no se modifica)
    t_cpu_conexion_interrupt* cpu_buscado = NULL;
    for (int i = 0; i < list_size(lista_cpus_interrupt); i++){
        cpu_buscado = (t_cpu_conexion_interrupt*)list_get(lista_cpus_interrupt, i);
        if (cpu_buscado != NULL && cpu_buscado->pid_proceso_ejecutando == pid_buscado){
            return cpu_buscado;
        }
    }
    return NULL;
}

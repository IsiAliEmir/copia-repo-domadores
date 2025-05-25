#include "comunicacion_con_cpu.h"

t_list* lista_cpus_disponibles = NULL;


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

void enviar_proceso_a_cpu(t_pcb* proceso, int socket_cpu_dispatch){
    t_package* paquete = crear_paquete(DISPATCH_PROCESO, buffer_vacio());
    agregar_a_paquete(paquete, &(proceso->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(proceso->pc), sizeof(uint32_t));
    enviar_paquete(paquete, socket_cpu_dispatch);
    eliminar_paquete(paquete);
}

/* //New
void enviar_proceso_a_cpu(t_cpu_conexion* cpu, t_pcb* proceso){
    t_package* paquete = crear_paquete(DISPATCH_PROCESO, buffer_vacio());
    agregar_a_paquete(paquete, &(proceso->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(proceso->pc), sizeof(uint32_t));
    enviar_paquete(paquete, cpu->socket);
    eliminar_paquete(paquete);
}
*/

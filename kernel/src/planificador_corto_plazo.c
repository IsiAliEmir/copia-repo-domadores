#include "planificador_corto_plazo.h"

void enviar_proceso_a_cpu(t_pcb* proceso, int socket_cpu_dispatch){
    t_package* paquete = crear_paquete(DISPATCH_PROCESO, buffer_vacio());
    agregar_a_paquete(paquete, &(proceso->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(proceso->pc), sizeof(uint32_t));
    enviar_paquete(paquete, socket_cpu_dispatch);
    eliminar_paquete(paquete);
}

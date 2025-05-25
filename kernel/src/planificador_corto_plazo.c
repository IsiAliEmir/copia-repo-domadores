#include "planificador_corto_plazo.h"

pthread_t thr_corto_plazo;
t_list* lista_cpus = NULL;

char* algoritmo_de_config; //Eliminar. Solo para que compile commit
t_list* cola_ready1; //Eliminar. Solo para que compile commit

void iniciar_planificador_corto_plazo(t_log* logger){
    //presionar_enter(logger);
    log_info(logger, "Inicio de planificador de corto plazo");
    pthread_create(&thr_corto_plazo, 0, ejecutar_planificador_corto_plazo, NULL);
    pthread_join(thr_corto_plazo, NULL);
    //pthread_detach(thr_largo_plazo);
}


void* ejecutar_planificador_corto_plazo(){
   while(1){

    sem_wait(&sem_nuevo_proceso_en_ready);

    if(hay_cpus_disponibles(lista_cpus)){
        t_cpu_conexion* cpu = tomar_primera_cpu_disponible(lista_cpus);
        t_pcb* proceso = planificar_corto_plazo_segun_algoritmo(algoritmo_de_config);
        //enviar_proceso_a_cpu(cpu, proceso);
        cpu->estado = NO_DISPONIBLE;
        }
    }

    return NULL;
}

t_pcb* planificar_corto_plazo_segun_algoritmo(char* algoritmo){
    if(strcmp(algoritmo, "FIFO") == 0) {
        return planificar_corto_plazo_con_fifo(cola_ready1);
    } else if(strcmp(algoritmo, "SJF") == 0) {
        return planificar_corto_plazo_con_sjf();
    } else if(strcmp(algoritmo, "SRT") == 0) {
        return planificar_corto_plazo_con_srt();
    } else return NULL;
}

t_pcb* planificar_corto_plazo_con_fifo(t_list* cola_ready){
    pthread_mutex_lock(&mutex_ready);
    t_pcb* proceso = (t_pcb*)list_remove(cola_ready, 0);
    pthread_mutex_unlock(&mutex_ready);
    proceso->estado = EXEC;

    return proceso;
}

t_pcb* planificar_corto_plazo_con_sjf(){
    return NULL;
}

t_pcb* planificar_corto_plazo_con_srt(){
    return NULL;
}
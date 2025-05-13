#include "planificador_largo_plazo.h"

pthread_t thr_largo_plazo;

void iniciar_planificador_largo_plazo(t_log* logger, char* algoritmo){
    presionar_enter();
    log_info(logger, "Inicio de planificador de largo plazo");
    pthread_create(&thr_largo_plazo, NULL, (void*)ejecutar_planificador_largo_plazo, (void*)algoritmo);
}
//El parametro del hilo sera el char* algoritmo_ingreso_a_ready de main.


void presionar_enter(){
    char buffer[10];
    fgets(buffer, sizeof(buffer), stdin);
    while(strcmp(buffer, "\n") != 0){
        fgets(buffer, sizeof(buffer), stdin);
    }
}
//Old way con getchar(). No restringe caracteres que no sean \n del enter. Elegir dspues


void* ejecutar_planificador_largo_plazo(void* algoritmo){
    char* algoritmo_str = (char*) algoritmo; //casteo
    bool respuesta_memoria;
    t_pcb* proceso;

    while(1){
        sem_wait(&hay_pcbs_en_new);

        if(list_size(cola_new) == 1){ //PRIMER PROCESO DE LA LISTA.
            proceso = list_get(cola_new, 0);
            int socket_memoria = -1;// handshake y conexion con memoria
            respuesta_memoria = iniciar_peticion_memoria(proceso,socket_memoria);
        
            if(respuesta_memoria == 1){
                //RTA POSITIVA
                //Logica para pasar proceso de NEW a READY

                //Aniadir proceso a cola ready
                //Quitar proceso de cola new

                //Aca sirve funcion devolver pid del proceso, para poder utilizar list_add y list_remove del proceso con ese pid
            } else{
                //RTA NEGATIVA
                //Logica esperar que finalize otro proceso para volver a intentarlo
            }
        } else{ //HAY OTROS PROCESOS EN LISTA.
            //Usar algoritmo definido en el archivo. Puede ser FIFO o Proceso mas chico primero
            planificar_largo_plazo_segun_algoritmo(algoritmo_str);
        }
    }

    //DUDA: Entiendo que la logica de pasar un proceso a EXIT es a traves de una SYSCALL EXIT, y que como instruccion, lo maneja la CPU
}

void planificar_largo_plazo_segun_algoritmo(char* algoritmo){
    if(strcmp(algoritmo, "FIFO") == 0) {
        planificar_largo_plazo_con_fifo();
    } else if(strcmp(algoritmo, "PMCP") == 0) {
        planificar_largo_plazo_con_pmcp();
    }
}

void planificar_largo_plazo_con_fifo(){}
void planificar_largo_plazo_con_pmcp(){}

//CONTEMPLAR JOIN/DETACH DEL HILO. Cuando terminaria?
#include "config.h"


t_config* iniciar_config(char* path){
    t_config * nuevo_config = config_create(path);
    if(nuevo_config == NULL){
        perror("Error al intentar cargar el config.");
        exit(EXIT_FAILURE);
    }

    return nuevo_config;

}

//TODO: REVISAR DONDE VA EXTERN AL LOGGER EN CADA .C O .H
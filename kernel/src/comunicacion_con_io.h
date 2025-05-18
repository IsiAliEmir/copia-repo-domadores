#ifndef COMUNICACION_CON_IO_H
#define COMUNICACION_CON_IO_H

#include "utils_kernel.h"

#define MAX_BUFFER_SIZE 50

extern t_list* dispositivos_io;

void* atender_conexiones_io(void*);
void* manejar_solicitudes_io (void*);
void esperar_identificacion(int);
void enviar_peticion_io(int);
void esperar_aviso_fin_de_io(int);
void imprimir_dispositivo(void*);
void eliminar_dispositivo(void*);

#endif
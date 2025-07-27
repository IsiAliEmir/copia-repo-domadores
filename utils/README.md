- [x] CPU -> MEMORIA
- [x] I/O -> KERNEL
- [X] CPU -> KERNEL
- [X] KERNEL -> MEMORIA
- [ ] MANEJO DE ERRORES
- [ ] DESTROY_CONFIG DE CADA MODULO
- [ ] REVISAR UBICACION DE LOG
- [ ] IMPLEMENTAR HILOS PARA LOS SOCKETS ESCUCHA DE KERNEL Y MEMORIA

- [ ] DECIDIR SI COLOCAR LOGS DENTRO DE LAS FUNCIONES O LOGGEAR LUEGO DE CADA EVENTO EN EL MAIN. LOGGERA DENTRO DE FUNCIONES TIENE LA DESVENTAJA DE SI O SI PASAR EL T_LOG COMO PARAMETRO
- [ ] LIMPIAR VARIABLES CHAR* GLOBALES? Quedamos en no. Revisar luego la memoria final
- [ ] Abstraer el codigo de cpu

06-05-2025
- [ ] Chequear que todo los sockets de conexion, punteros, estructuras declaradas se liberen. Elses de validaciones

20-05-2025
(Habiendo creado el archivo "Instrucciones" con las instrucciones en /home/utnso/scripts/)

Orden de ejecucion:
1- Levantar modulo Memoria
2- Levantar modulo Kernel
3- En Kernel, apretar ENTER para iniciar el planificador
4- Levantar modulo CPU
5- En Kernel, apretar ENTER para enviar proceso a ejecutar a la CPU. (Esto es temporal hasta que el planificador de corto plazo sea quien envie los procesos a ejecutar a las CPUs disponibles)

25-05-2025
Luego de haber levantado los modulos, hacer "ctrl" + "c" en este orden en cada consola:
-CPU/s levantada/s.
-Kernel
-Memoria

Aclaro porque si se cierra primero Memoria por ej. la VM se freezea

26-05
Para ejecutar:
-Levantar memoria ./bin/memoria
-Levantar Kernel ./bin/kernel Instrucciones 15
-Levantar CPU ./bin/cpu nombrecpu
-En Kernel, apretar ENTER para iniciar los planificadores

05-06-25
KERNEL:
1-Implementar syscall IO
2-Implementar Syscall Dump
3-Implementar Planificador mediano plazo
4-Implementar algoritmos SJF y SRT del planificador de corto plazo

19-07-2025
//WIP: comente compactar el archivo swapfile

//Warnings de Kernel se deben a que modifique el
//los Else del plani de largo plazo
//Lo arreglo prox commit

27-07-2025

1)

==9905== 104 bytes in 26 blocks are definitely lost in loss record 56 of 80
==9905==    at 0x4848899: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==9905==    by 0x10E7E5: poner_en_cola_de_espera (comunicacion_con_io.c:689)
==9905==    by 0x10FECD: atender_syscall_IO (planificador_corto_plazo.c:301)
==9905==    by 0x10F7E1: ejecutar_proceso (planificador_corto_plazo.c:170)
==9905==    by 0x4909AC2: start_thread (pthread_create.c:442)
==9905==    by 0x499AA03: clone (clone.S:100)

Memory leak salvable?

2) Yo siempre hago en este orden

sem_post(&sem_nuevo_proceso_en_ready);
if(strcmp(algoritmo_corto_plazo, "SRT") == 0){ sem_post(&sem_check_srt); }

Vos en atender_mensajes_IO(), en el caso de que no sea susp blocked, haces primero
if(strcmp(algoritmo_corto_plazo, "SRT") == 0){ sem_post(&sem_check_srt); } (esta dentro de desbloquear_por_fin_de_IO())

y luego
sem_post(&sem_nuevo_proceso_en_ready); 



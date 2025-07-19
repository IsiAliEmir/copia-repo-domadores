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


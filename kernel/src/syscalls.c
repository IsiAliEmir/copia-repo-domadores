#include "syscalls.h"

char* syscall_enum_to_string(t_motivo_desalojo motivo) {
    char* nombre_syscall;

    switch (motivo){
        case M_INIT_PROC:
            nombre_syscall = "INIT_PROC";
            break;
        case M_EXIT:
            nombre_syscall = "EXIT";
            break;
        case M_DUMP_MEMORY:
            nombre_syscall = "DUMP_MEMORY";
            break;
        case M_IO:
            nombre_syscall = "IO";
            break;
        case CONTINUE:
            nombre_syscall = "CONTINUE";
            break;
        case INTERRUPCION:
            nombre_syscall = "INTERRUPCION";
            break;
        case SEGFAULT:
            nombre_syscall = "SEGFAULT";
            break;
        default:
            nombre_syscall = "NO DEFINIDO";
            break;
    }

    return nombre_syscall;
}
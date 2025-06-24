#include "structs_hs.h"

int hs_server_to_module_get_type(int socket_client, hs_code hs_module_origin, t_log *logger){
    int HS_Recv_A = -1;
    int HS_Recv_B = -1;
    int HS_Origin = hs_module_origin;

    // Recibo conexion
    recv(socket_client, &HS_Recv_A, sizeof(int), MSG_WAITALL);

    // Mando quien soy
    send(socket_client, &HS_Origin, sizeof(int), 0);

    // Espero confirmacion
    recv(socket_client, &HS_Recv_B, sizeof(int), MSG_WAITALL);

    // Chequeo si es el modulo se desconecta
    if (HS_Recv_B == HSOK){
        //log_info(logger, "Handshake valido - Conexion aceptada");
        return HS_Recv_A;
    }
    else{
        log_warning(logger, "Handshake invalido - Conexion rechazada");
        return -1;
    }
}

bool hs_client_to_module_valid(int socket_server, hs_code hs_module_origin, hs_code hs_module_expected, t_log *logger){
    int HS_Recv_A = -1;
    int HS_Send_A = -1;
    int HS_Origin = hs_module_origin;
    int HS_Expected = hs_module_expected;

    // Mando quien soy
    send(socket_server, &HS_Origin, sizeof(int), 0);

    // Recibo quien es el otro
    recv(socket_server, &HS_Recv_A, sizeof(int), MSG_WAITALL);

    // Chequeo si es el modulo que espero
    if (HS_Recv_A == HS_Expected){
        //log_info(logger, "Handshake valido - Conexion aceptada");
        HS_Send_A = HSOK;
    }
    else{
        log_warning(logger, "Handshake invalido - Conexion rechazada");
        HS_Send_A = HSFAIL;
    }
    
    // Mando estado del handshake. Confirmacion o no de la conexion.
    send(socket_server, &HS_Send_A, sizeof(int), 0);

    return (HS_Send_A == HSOK);
}
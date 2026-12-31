#pragma once
#include <stdint.h>
typedef struct Net Net;
/* Codigos de fallo: W wifi, S sockets, D dns, C conexion, A azar, X certificado, H handshake, R lectura/escritura */
extern char net_err; extern int net_code;
Net *net_open(void);
void net_close(Net *n);
/* Devuelve el codigo HTTP (0 si falla). resp recibe cabeceras + cuerpo. */
int net_request(Net *n, const char *method, const char *path, const char *token, const char *body, int blen, char *resp, int rmax);

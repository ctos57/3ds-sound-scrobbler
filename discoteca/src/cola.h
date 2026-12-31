/* La cola de descargas: una canción detrás de otra, en su propio hilo. Sobrevive a cerrar la aplicación. */
#ifndef COLA_H
#define COLA_H
#include "cosas.h"
#define MAX_COLA 200
enum { D_ESPERA, D_BUSCA, D_BAJA, D_GUARDA, D_HECHA, D_FALLO };
typedef struct { cosa c; uint8_t estado; int parte; char error[120]; uint32_t h; } descarga;
void cola_inicia(const char *casa);
void cola_termina(void);
int cola_mete(const cosa *c);           /* 1 dentro; 0 llena; -1 ya estaba */
int cola_n(void);
int cola_mira(int i, descarga *o);      /* una copia */
int cola_estado(const char *vid, uint32_t huella);  /* D_… o -1 */
int cola_pendientes(void);
int cola_ahora(descarga *o);            /* la que está en marcha */
void cola_quita(int i);                 /* quita una que espera, o repite una que falló */
void cola_limpia(void);                 /* fuera las hechas y las falladas */
int cola_terminadas(void);              /* cuántas han acabado bien desde que se abrió */
#endif

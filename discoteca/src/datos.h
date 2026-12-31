/* El hilo que pregunta a ListenBrainz y a YouTube Music sin parar la pantalla. */
#ifndef DATOS_H
#define DATOS_H
#include "cosas.h"
enum { M_MENU, M_FICHA, M_COLA, M_BUSCA, M_DISCO, M_ESCUCHAS, M_MAS, M_LISTAS, M_LISTA };   /* de M_BUSCA en adelante, se piden */
typedef struct { int modo, clase, periodo; char que[300]; cosa de; } peticion;
void datos_inicia(void);
void datos_termina(void);
int datos_pide(const peticion *p);      /* da un número; la petición anterior se abandona */
lista *datos_recoge(int num);           /* la lista de esa petición cuando llegue (es tuya), o NULL */
const lista *datos_actividad(int periodo);      /* para el ecualizador; la pide si hace falta. NULL mientras no esté */
int datos_total(void);                  /* escuchas de siempre; -1 si no se sabe */
int datos_entrada(char *error, size_t n);       /* 0 conectando, 1 dentro, 2 sin clave, 3 fallo */
#endif

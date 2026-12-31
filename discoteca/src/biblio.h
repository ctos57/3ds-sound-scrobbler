/* Tu música en la tarjeta: qué hay, y en qué carpeta va lo nuevo. */
#ifndef BIBLIO_H
#define BIBLIO_H
#include "cosas.h"
#define MAX_CARPETA 100                 /* lo que enseña 3DS Sound: 100 canciones por carpeta y 3000 en total */
#define MAX_TOTAL 3000
void biblio_lee(volatile int *sigue);   /* recorre la carpeta Music; en su propio hilo */
int biblio_lista(void);                 /* ya se sabe lo que hay */
int biblio_canciones(void);
const char *biblio_raiz(void);
uint32_t biblio_huella(const char *artista, const char *titulo);
int biblio_tengo_h(uint32_t huella);
int biblio_tengo(const char *artista, const char *titulo);
void biblio_apunta(const char *artista, const char *titulo);
/* Crea las carpetas que falten y deja en o la ruta de la canción, sin pisar nada. 0: no se pudo. */
int biblio_ruta(const cosa *c, const char *artista_disco, char *o, size_t n);
void biblio_quita_suelta(const cosa *q);    /* borra la copia sin disco que dejaban las versiones viejas */
void biblio_raiz_prueba(const char *r);
#endif

/* Lo que sale en las listas: una canción, un disco, un artista, una escucha o una lista de ListenBrainz. */
#ifndef COSAS_H
#define COSAS_H
#include <stddef.h>
#include <stdint.h>
#include <time.h>
enum { C_CANCION, C_DISCO, C_ARTISTA, C_LISTA };
typedef struct cosa {
    uint8_t tipo;
    char titulo[160], artista[128], disco[160];
    char vid[12];               /* id de YouTube, si se sabe */
    char ficha[48];             /* disco en YouTube Music (MPRE…) o lista de ListenBrainz */
    char foto[240];             /* dirección de la portada */
    int pista, anio, segs, veces;
    int64_t cuando;             /* escucha: segundos UTC */
} cosa;
typedef struct lista {
    char titulo[160], sub[160];
    int n, cabe;
    cosa *c;
    int barra[64], n_barras, corte;     /* actividad: del corte en adelante, el periodo de ahora */
    int total, distintos;               /* escuchas de siempre; artistas, discos o canciones distintos */
    char error[160];                    /* si no hay nada que enseñar, por qué */
} lista;
lista *lista_nueva(void);
cosa *lista_otra(lista *l);             /* un hueco más, a cero; NULL sin memoria */
void lista_libera(lista *l);
void copia(char *o, size_t n, const char *s);   /* sin partir un carácter UTF-8 por la mitad */
/* para comparar: minúsculas, sin tildes, solo letras y cifras; sin_parentesis quita «(Remastered)», «[Live]»… */
void norma(char *o, size_t n, const char *s, int sin_parentesis);
int parecidos(const char *a, const char *b);    /* 0 no; 1 uno contiene al otro; 2 iguales sin paréntesis; 3 iguales */
#endif

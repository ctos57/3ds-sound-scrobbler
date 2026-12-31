/* El M4A de YouTube viene en pedazos (moof + mdat). Aquí se rehace como uno normal, con su índice delante, y con las
 * etiquetas justas: título, artista, disco, año y pista. El audio no se toca. */
#ifndef M4A_H
#define M4A_H
#include <stddef.h>
#include <stdint.h>
#include "cosas.h"
/* Saca la cabecera nueva (de malloc) y dónde está el audio: tras ella van, en orden, los tramos de tr. */
typedef struct { size_t de, n; } tramo;
typedef struct { uint8_t *cabecera; size_t n_cabecera; tramo *tr; int n_tr; int segs; size_t audio; } m4a;
int m4a_rehace(const uint8_t *d, size_t n, const cosa *c, m4a *o, char *error, size_t ne);
void m4a_libera(m4a *o);
#endif

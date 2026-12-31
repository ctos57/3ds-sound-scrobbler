/* YouTube Music sin cuenta: buscar, la ficha de un disco y la dirección del audio (AAC a 128 kbps, itag 140). */
#ifndef YT_H
#define YT_H
#include "cosas.h"
#include "red.h"
enum { YT_CANCIONES, YT_DISCOS };
/* NULL: no se pudo, y en error por qué. */
lista *yt_busca(red *r, const char *que, int tipo, char *error, size_t n);
lista *yt_disco(red *r, const char *ficha, char *error, size_t n);
/* 1: url lista. secs: lo que dura el vídeo. */
int yt_audio(red *r, const char *vid, char *url, size_t n, long *bytes, int *segs, char *error, size_t ne);
int yt_encuentra(red *r, cosa *c, char *error, size_t n);   /* busca una canción por título y artista y rellena lo que falte */
#endif

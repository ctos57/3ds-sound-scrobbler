#pragma once
#include <stdint.h>
#include "tags.h"
/* Cola: una linea por escucha, "hora\tms\tpista\tartista\ttitulo\talbum\n", hora local de la consola. */
int queue_line(char *o, int max, int64_t ts, uint32_t dur, const Tags *t);
/* JSON para ListenBrainz con hasta `max_items` lineas desde q. offset = hora real - hora de la consola.
   now=1 hace un playing_now. Devuelve la longitud del JSON (0 si nada); *used = bytes de cola, *count = escuchas. */
int queue_json(const char *q, int len, int64_t offset, int now, int max_items, char *o, int max, int *used, int *count);
int64_t http_date(const char *headers); /* cabecera Date en segundos UTC, 0 si no hay */
int64_t civil_unix(int y, int m, int d, int hh, int mm, int ss);

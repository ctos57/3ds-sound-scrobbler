/* ListenBrainz: quién eres, qué escuchas y qué te recomienda. */
#ifndef LB_H
#define LB_H
#include "cosas.h"
#include "red.h"
extern char lb_clave[64], lb_usuario[64];
enum { LB_SEMANA, LB_MES, LB_ANIO, LB_SIEMPRE, LB_PERIODOS };
enum { LB_ARTISTAS, LB_DISCOS, LB_CANCIONES, LB_CLASES };
extern const char *const lb_periodo[LB_PERIODOS];
int lb_lee_clave(void);                             /* de la tarjeta: la misma que usa el scrobbler */
int lb_entra(red *r, char *error, size_t n);        /* 1 bien, 0 clave no válida, -1 sin conexión */
int lb_total(red *r);                               /* escuchas de siempre, o -1 */
lista *lb_escuchas(red *r);
lista *lb_mas(red *r, int clase, int periodo);
lista *lb_actividad(red *r, int periodo);           /* solo barras y total */
lista *lb_listas(red *r);
lista *lb_canciones_de(red *r, const cosa *lista_lb);
#endif

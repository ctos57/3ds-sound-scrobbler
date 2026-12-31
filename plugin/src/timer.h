#pragma once
#include <stdint.h>
/* Temporizador de apagado y pulsaciones. Sin nada de la consola: se prueba en el PC. */
enum { TM_NADA, TM_VENCE, TM_CADUCA };
#define TM_TARDE 300000 /* si vence con mas de 5 min de retraso, la consola estaba dormida: no se apaga */
#ifndef TM_MINUTO
#define TM_MINUTO 60000 /* ms; las pruebas lo acortan */
#endif
typedef struct { int min; int64_t left, wall; uint64_t mono, visto; } Timer; /* min: lo elegido (0 = desactivado) */
void timer_set(Timer *t, int min, int64_t wall_ms, uint64_t mono_ms);
/* Llamarla a menudo. Cuenta con el reloj de la consola, que sigue en reposo, y con los ciclos por si la hora se cambia atras. */
int timer_step(Timer *t, int64_t wall_ms, uint64_t mono_ms);
int timer_quedan(const Timer *t);          /* minutos, hacia arriba; 0 = desactivado */
int timer_siguiente(int min);              /* desactivado, 15, 30, 45, 60, 90, desactivado */
/* Sin panel: una pulsacion. Si hay uno en marcha, la primera solo lo ensenya (0); otra antes de 15 s cambia (1). */
int timer_pulsa(Timer *t, int64_t wall_ms, uint64_t mono_ms);
void timer_hora(int64_t wall_ms, int *h, int *m);

/* Al ir a Discoteca y volver, el temporizador sigue: «minutos vencimiento» */
int timer_guarda(const Timer *t, int64_t wall_ms, char *o, int n);
int timer_lee(Timer *t, const char *s, int64_t wall_ms, uint64_t mono_ms); /* 1 si seguia en marcha */

enum { SEL_NADA, SEL_SOLO, SEL_DIAG };
enum { SELEC_LIBRE, SELEC_SOLO, SELEC_NULA, SELEC_MIXTA }; /* NULA: esperar a que suelte SELECT; MIXTA: ya no abre, aun puede ser L+R+SELECT */
typedef struct { int fase; } Selec;
/* sel, lr, otra: SELECT, L+R a la vez, cualquier otro boton (L o R sueltos incluidos) o toque.
   SEL_DIAG al juntarse los tres; SEL_SOLO al soltar SELECT si no se toco nada mas. */
int selec_step(Selec *s, int sel, int lr, int otra);

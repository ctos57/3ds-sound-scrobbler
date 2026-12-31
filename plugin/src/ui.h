#pragma once
#include <3ds.h>
#include "timer.h"
/* Panel dentro de 3DS Sound, sin parchear codigo: ver «Panel» en LEEME.md. */
enum { UI_CERRADO, UI_ABIERTO };
/* 0 = abierto. Otro valor = no se ha tocado nada; es el codigo G del diagnostico. */
int ui_abre(const Timer *t, const char *aviso); /* con aviso: solo ese texto, sin botones */
int ui_paso(Timer *t, u32 abajo, u32 mantenidos, touchPosition toque); /* cada 20 ms; devuelve UI_* */
void ui_cierra(void);

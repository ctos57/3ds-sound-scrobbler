#pragma once
/* Textos en el idioma de la consola: español, francés o inglés (cualquier otro). En el código van en español. */
enum { ID_EN, ID_ES, ID_FR };
extern int idioma;
void idioma_lee(void);
const char *tr(const char *es) __attribute__((format_arg(1)));  /* si no está en la tabla, vuelve igual */
#define _(s) tr(s)

/* Las portadas, bajadas en su hilo según se ven. */
#ifndef PORTADAS_H
#define PORTADAS_H
#include <stdint.h>
void portadas_inicia(void);
void portadas_termina(void);
const uint8_t *portada_de(const char *url);     /* 48x48 en el orden de la GPU; NULL mientras no esté */
const uint8_t *portada_grande(const char *url, int *vez);  /* 128x128; vez cambia con cada una nueva */
#endif

#pragma once
#include <stdint.h>
/* Panel del temporizador. Solo dibuja en memoria: el mismo codigo se compila en el PC (test/panel_png.c). */
#define PAN_W 320
#define PAN_H 240
#define PAN_OPC 6       /* 15 30 45 60 90 y el interruptor */
#define PAN_VOLVER 6
extern const int panel_min[PAN_OPC];
typedef struct {
    int cursor, pulsado;   /* 0..5, PAN_VOLVER o -1 */
    int elegido, quedan;   /* minutos; 0 = desactivado */
    int hora, minuto;      /* a la que se apaga */
    uint32_t acento;       /* 0xRRGGBB, el color que el usuario tiene puesto en 3DS Sound */
    const char *aviso;     /* si no es NULL, solo se ve este texto */
} Panel;
/* RGB565 girado como lo quiere la pantalla: columna a columna, de abajo arriba */
/* La letra de la consola, si se puede leer; si no, la de fuente.h */
void panel_letra_sistema(void);
void panel_dibuja(uint16_t *fb, const Panel *p);
int panel_toque(int x, int y);           /* opcion en ese punto o -1 */
int panel_mueve(int cursor, int dx, int dy);
/* Color de interfaz a partir de la pantalla: primero la franja de abajo, luego la cabecera de arriba. */
#define ACENTO_NEUTRO 0x7A7067
typedef struct { uint32_t n[4096], total; } Muestras;
void acento_suma(Muestras *m, uint32_t rgb);
uint32_t acento_de(const Muestras *abajo, const Muestras *arriba);

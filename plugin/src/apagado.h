#pragma once
/* Pide a la consola un apagado normal. Si lo aceptan, no vuelve. Si nadie lo hace, vuelve.
   log recibe una linea por intento fallido; el que llama ya ha guardado todo. */
void apagado_pide(void (*log)(const char *));

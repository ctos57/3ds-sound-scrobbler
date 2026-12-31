#pragma once
#include <3ds.h>
/* START: de 3DS Sound a Discoteca 3DS. */
#ifndef DISCOTECA
#define DISCOTECA 0x000400000F7D5C00ULL
#endif
int salto_hay(void);        /* 1 instalada, 0 no, -1 no se sabe */
Result salto_pide(void);    /* pide el cambio al sistema, que cierra esta aplicacion */

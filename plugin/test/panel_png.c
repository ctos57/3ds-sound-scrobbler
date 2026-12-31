/* Dibuja el panel en el PC: panel_png salida.ppm RRGGBB elegido quedan cursor pulsado [idioma 0-2] */
#include "../src/panel.h"
#include "../src/idioma.h"
#include <stdio.h>
#include <stdlib.h>
int main(int c, char **v){
    static uint16_t fb[PAN_W*PAN_H]; if (c<7) return 1;
    Panel p={atoi(v[5]),atoi(v[6]),atoi(v[3]),atoi(v[4]),23,45,(uint32_t)strtoul(v[2],0,16)};
    if (c>7) T=&textos[atoi(v[7])];
    panel_dibuja(fb,&p);
    FILE *f=fopen(v[1],"wb"); fprintf(f,"P6 320 240 255\n");
    for (int y=0;y<240;y++) for (int x=0;x<320;x++){ int k=fb[x*240+239-y]; fputc((k>>11)*255/31,f); fputc((k>>5&63)*255/63,f); fputc((k&31)*255/31,f); }
    fclose(f); return 0;
}

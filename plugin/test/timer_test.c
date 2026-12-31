#include "../src/timer.h"
#include "../src/panel.h"
#include "../src/idioma.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define M 60000LL
int main(void){
    Timer t={0}; int64_t w=1000000*M; uint64_t m=5000;
    /* apagado: nunca vence */
    for (int i=0;i<1000;i++) assert(timer_step(&t,w+=M,m+=M)==TM_NADA);
    { Timer a={0},c={0}; char b[48]; assert(!timer_guarda(&a,w,b,sizeof b)); timer_set(&a,30,w,m); timer_step(&a,w+10*M,m+10*M); assert(timer_guarda(&a,w+10*M,b,sizeof b)>0);
      assert(timer_lee(&c,b,w+15*M,99) && c.min==30 && timer_quedan(&c)==15); assert(!timer_lee(&c,b,w+31*M,99)); assert(!timer_lee(&c,"",w,1)); assert(!timer_lee(&c,"basura",w,1)); assert(!timer_lee(&c,b,w-60*M,1)); }
    /* 30 min a pasos de 20 ms: vence una sola vez y a su hora */
    timer_set(&t,30,w,m); int64_t w0=w; int v=0;
    assert(timer_quedan(&t)==30);
    while (w<w0+40*M){ int r=timer_step(&t,w+=20,m+=20); if (r){ assert(r==TM_VENCE && w-w0==30*M); v++; } }
    assert(v==1 && !timer_quedan(&t) && !t.min);
    /* cuenta el minuto en curso */
    timer_set(&t,15,w,m); timer_step(&t,w+=1,m+=1); assert(timer_quedan(&t)==15);
    timer_step(&t,w+=14*M,m+=14*M); assert(timer_quedan(&t)==1);
    /* hora de la consola atrasada una hora: manda el contador de ciclos */
    timer_set(&t,15,w,m); timer_step(&t,w-=60*M,m+=5*M); assert(timer_quedan(&t)==10);
    /* reposo: los ciclos se paran y el reloj no */
    timer_step(&t,w+=6*M,m+=10); assert(timer_quedan(&t)==4);
    assert(timer_step(&t,w+=6*M,m+=10)==TM_VENCE);
    timer_set(&t,15,w,m); assert(timer_step(&t,w+=8*60*M,m+=10)==TM_CADUCA && !t.min); /* dormida toda la noche */
    /* mensaje de Luma: primero ensenya, luego cambia */
    memset(&t,0,sizeof t);
    int esp[]={15,30,45,60,90,0,15};
    for (int i=0;i<7;i++){ assert(timer_pulsa(&t,w,m+=5000)==1 && t.min==esp[i]); }
    timer_step(&t,w+=M,m+=M); assert(timer_pulsa(&t,w,m)==0 && t.min==15 && timer_quedan(&t)==14);
    assert(timer_pulsa(&t,w,m+=2000)==1 && t.min==30);
    { int h,mi; timer_hora((23*60+50)*M+20*M,&h,&mi); assert(h==0 && mi==10); }
    /* SELECT */
    Selec s={0};
#define P(a,b,c) selec_step(&s,a,b,c)
    assert(!P(1,0,0)&&!P(1,0,0)&&P(0,0,0)==SEL_SOLO&&!P(0,0,0));              /* solo */
    assert(!P(1,0,0)&&!P(1,0,1)&&P(1,1,1)==SEL_DIAG&&!P(1,1,1)&&!P(1,0,1)&&!P(1,0,0)&&!P(0,0,0)); /* SELECT, L, R */
    assert(!P(0,1,1)&&P(1,1,1)==SEL_DIAG&&!P(0,1,1)&&!P(0,0,0));              /* L+R y luego SELECT */
    assert(!P(1,0,1)&&!P(1,0,0)&&!P(0,0,0));                                  /* L+abajo+SELECT de Rosalina */
    assert(!P(1,0,0)&&!P(0,0,1));                                             /* suelta justo al pulsar otra */
    s.fase=SELEC_NULA; assert(!P(1,0,0)&&!P(0,0,0)&&!P(1,0,0)&&P(0,0,0)==SEL_SOLO); /* el que cerro el panel no lo reabre */
    /* panel: cursor, toques y que no se salga de la memoria con ningun estado (ASAN) */
    int c=0; for (int i=0;i<7;i++) c=panel_mueve(c,1,0); assert(c==2);
    assert(panel_mueve(2,0,1)==5 && panel_mueve(5,0,-1)==2 && panel_mueve(5,1,0)==5 && panel_mueve(0,-1,0)==4);
    assert(panel_toque(30,70)==0 && panel_toque(280,70)==4 && panel_toque(160,140)==5 && panel_toque(20,230)==PAN_VOLVER && panel_toque(160,20)==-1 && panel_toque(250,230)==-1);
    static uint16_t fb[PAN_W*PAN_H+16]; for (int i=0;i<16;i++) fb[PAN_W*PAN_H+i]=0xBEEF;
    assert(idioma_de(5)==ID_ES && idioma_de(2)==ID_FR && idioma_de(1)==ID_EN && idioma_de(0)==ID_EN && idioma_de(3)==ID_EN && idioma_de(255)==ID_EN);
    for (int l=0;l<3;l++) for (const char *const *q=(const char*const*)&textos[l];q<(const char*const*)&textos[l+1];q++) assert(*q && **q);
    for (int l=0;l<3;l++) for (int o=0;T=&textos[l],o<PAN_OPC;o++) for (int q=0;q<=95;q+=5) for (int k=-1;k<7;k++){ Panel p={k,k,panel_min[o],q,23,59,0x2870E0u*(q+1)&0xFFFFFF}; panel_dibuja(fb,&p); }
    for (int i=0;i<16;i++) assert(fb[PAN_W*PAN_H+i]==0xBEEF);
    /* color de la interfaz */
    static Muestras a,b; memset(&a,0,sizeof a); memset(&b,0,sizeof b);
    for (int i=0;i<300;i++){ acento_suma(&a,0xE84070+(i%8)*0x010101); acento_suma(&a,0xEFEAE0); acento_suma(&a,0x463F52); }
    uint32_t x=acento_de(&a,&b); printf("acento %06X\n",x); assert((x>>16)>0xD0 && (x>>8&255)<0x60);
    memset(&a,0,sizeof a); for (int i=0;i<300;i++) acento_suma(&a,0xEFEAE0); assert(acento_de(&a,&b)==ACENTO_NEUTRO);
    for (int i=0;i<300;i++) acento_suma(&b,0x30A050);
    x=acento_de(&a,&b); assert((x>>8&255)>0x90 && (x>>16)<0x50);
    puts("temporizador ok"); return 0;
}

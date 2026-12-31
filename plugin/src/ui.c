/* Panel del temporizador en la pantalla de abajo de 3DS Sound (EUR).
   La aplicacion entrega cada imagen escribiendo en la memoria compartida de GSP a traves de un puntero, y lee
   botones y toques a traves de otros dos. Con el panel abierto esos punteros van a copias nuestras: la
   aplicacion sigue viva, dibujando y sonando, pero ni pinta abajo ni recibe pulsaciones. Al cerrar, vuelven. */
#include <3ds.h>
#include <string.h>
#include "ui.h"
#include "panel.h"
#ifndef GSP_ST
#define GSP_ST   0x003C0010 /* estado de nn::gx: +0x5C y +0x60 imagen de arriba y abajo, +0x77 cerrando */
#define GSP_LISTO 0x00373ADC /* byte: GSP iniciado */
#define HID_DEV  0x003BB678 /* {evento, botones}, {evento, toques} */
#endif
#ifndef SIN_COMPROBAR
/* Instrucciones y constantes de las que dependen esas direcciones */
static const u32 firma[][2]={{0x001C8064,0x003C0010},{0x002D5AF4,0xEBFBC958},{0x002D5AFC,0xE280005C},{0x002D5B04,0xE7901104},
    {0x002B8954,0x003BB678},{0x002C4F84,0xE5900004},{0x002BDCC8,0xE591C004},{0x002D6958,0xE5950010},{0x002C6C8C,0xE5950010}};
#endif
#define RD(a) (*(vu32*)(a))
#define P_ARR RD(GSP_ST+0x5C)
#define P_ABA RD(GSP_ST+0x60)
#define P_PAD RD(HID_DEV+4)
#define P_TOQ RD(HID_DEV+12)

typedef struct { u32 activa, a, b, paso, modo, sel, attr; } Ent;
typedef struct { vu32 cab; Ent e[2]; u32 r; } Info; /* 0x40, como en la memoria compartida */
static Info falsa __attribute__((aligned(32)));
static u32 nada[0xA8] __attribute__((aligned(32))); /* memoria de HID sin datos */
static Info *real; static Ent orig; static u32 cab0, r_pad, r_toq;
static u32 fbs; static int cual, abierto;
static Panel pan; static u64 t_vivo, t_uso; static u32 v_arr, v_aba; static int dedo;
#define PASO  480
#define UNO   0x26000 /* 480*320 redondeado a paginas */

static u64 ahora(void){ return svcGetSystemTick()/CPU_TICKS_PER_MSEC; }
static void duerme(int ms){ svcSleepThread(ms*1000000LL); }
static int legible(u32 a, u32 n){ MemInfo m; PageInfo p; return a && R_SUCCEEDED(svcQueryMemory(&m,&p,a)) && (m.perm&MEMPERM_READ) && a+n<=m.base_addr+m.size; }
/* Escribe la cache en memoria y la vacia, pidiendoselo a GSP como cualquier aplicacion. No usar el svc 0x91 de Luma:
   recorre direcciones de esta aplicacion tambien en los otros nucleos, donde no existen, y cuelga la consola. */
static Handle gsp;
static Result vacia(const void *p, u32 n){
    u32 *c=getThreadCommandBuffer(); Result r;
    c[0]=IPC_MakeHeader(8,2,2); c[1]=(u32)p; c[2]=n; c[3]=IPC_Desc_SharedHandles(1); c[4]=CUR_PROCESS_HANDLE;
    return R_FAILED(r=svcSendSyncRequest(gsp)) ? r : (Result)c[1];
}
static int abre_gsp(void){
    if (gsp) return 1;
    srvSetBlockingPolicy(true); Result r=srvGetServiceHandle(&gsp,"gsp::Gpu"); srvSetBlockingPolicy(false);
    if (R_FAILED(r)) gsp=0;
    return gsp!=0;
}
static void cierra_gsp(void){ if (gsp) svcCloseHandle(gsp); gsp=0; }
static int ui_en_home(void){ return (*(vu32*)0x1FF800F0&0xFFFF)==2; } /* PLG_CFG_INHOME de Luma */
/* Los sonidos de los botones de 3DS Sound, con su funcion (0x20B624: objeto de efectos, numero). Este hilo tiene menos
   prioridad que los suyos y comparte nucleo, asi que solo corre cuando ellos esperan; al subirla durante la llamada,
   ninguno puede colarse a medias. */
enum { SON_TOCA=0x01000052, SON_ELIGE=0x01000044, SON_VUELVE=0x01000048 };
void ui_suena(int cual){
#ifndef SIN_COMPROBAR
    static const u32 f[][2]={{0x0020B624,0xE92D4070},{0x0020B67C,0xEBFD4DDD},{0x0020B698,0x003C9490},{0x0027C9C8,0x3c98b4}};
    s32 prio; u32 id=cual==0?SON_TOCA:cual==1?SON_ELIGE:SON_VUELVE;
    for (unsigned i=0;i<sizeof f/sizeof *f;i++) if (RD(f[i][0])!=f[i][1]) return;
    if (!RD(0x3c98b4) || R_FAILED(svcGetThreadPriority(&prio,CUR_THREAD_HANDLE)) || R_FAILED(svcSetThreadPriority(CUR_THREAD_HANDLE,0x18))) return;
    ((int(*)(u32,u32))0x0020B624)(0x3c98b4,id);
    svcSetThreadPriority(CUR_THREAD_HANDLE,prio);
#else
    (void)cual;
#endif
}
/* La aplicacion no ha empezado a cerrar GSP: la memoria compartida sigue ahi */
static int gsp_vivo(void){ return *(vu8*)GSP_LISTO && !*(vu8*)(GSP_ST+0x77); }

static void entrega(const Ent *e){ /* igual que 0x2D5AAC de la aplicacion */
    int i=(real->cab&1)^1; real->e[i]=*e; __dsb();
    u32 v; do v=__ldrex((s32*)&real->cab); while (__strex((s32*)&real->cab,(s32)((v&~0xFFFFu)|i|0x100)));
}
static void espera_gsp(void){ for (int i=0;i<10 && gsp_vivo() && (real->cab&0xFF00);i++) duerme(10); }

static void muestrea(u32 cab, const Ent *e, int filas0, int filas1, int ancho, Muestras *m){
    static const u8 bpp[5]={4,3,2,2,2}; (void)cab;
    u32 f=e->modo&7, dir=e->a; if (f>4) return;
    u32 n=bpp[f], col=e->paso; if (col<240*n || col>1024 || !legible(dir,col*ancho)) return;
    /* En VRAM solo escribe la GPU y la aplicacion no la lee: no hay nada que vaciar */
    if (dir<0x1F000000 || dir>=0x1F600000) vacia((void*)dir,col*ancho);
    for (int x=2;x<ancho;x+=3){
        const u8 *c=(const u8*)(dir+x*col)+(239-filas1)*n;
        for (int y=filas0;y<=filas1;y++,c+=n){
            u32 r,g,b,v;
            if (n==4){ r=c[3]; g=c[2]; b=c[1]; } else if (n==3){ r=c[2]; g=c[1]; b=c[0]; }
            else { v=c[0]|c[1]<<8;
                if (f==2){ r=(v>>11)*255/31; g=(v>>5&63)*255/63; b=(v&31)*255/31; }
                else if (f==3){ r=(v>>11)*255/31; g=(v>>6&31)*255/31; b=(v>>1&31)*255/31; }
                else { r=(v>>12)*17; g=(v>>8&15)*17; b=(v>>4&15)*17; } }
            acento_suma(m,r<<16|g<<8|b);
        }
    }
}
static void pinta(const Timer *t){
    pan.elegido=t->min; pan.quedan=timer_quedan(t);
    timer_hora((int64_t)osGetTime()+t->left,&pan.hora,&pan.minuto);
    cual^=1; u16 *fb=(u16*)(fbs+cual*UNO);
    panel_dibuja(fb,&pan); vacia(fb,PASO*320);
    /* 0x102: RGB565 en FCRAM, lo que pone nngx en esa memoria (0x1FF244-0x1FF25C) */
    Ent e={(u32)cual,(u32)fb,0,PASO,0x102,(u32)cual,0};
    espera_gsp(); if (gsp_vivo()) entrega(&e);
}
int ui_abre(const Timer *t, const char *aviso){
#ifndef SIN_COMPROBAR
    for (unsigned i=0;i<sizeof firma/sizeof *firma;i++) if (RD(firma[i][0])!=firma[i][1]) return 1;
#endif
    if (abierto || ui_en_home() || !gsp_vivo()) return 2;
    u32 arr=P_ARR, aba=P_ABA;
    if ((arr&0x7F) || aba!=arr+0x40 || !legible(arr,0x80)) return 3;
    r_pad=P_PAD; r_toq=P_TOQ;
    if ((r_pad&0xFFF) || r_toq!=r_pad+0xA8 || !legible(r_pad,0x2A0)) return 4;
    /* Tiene que estar presentando imagenes: si no, manda otra pantalla (teclado, menu) */
    v_arr=RD(arr); v_aba=RD(aba);
    for (int i=0;;i++){ if (i==60) return 5; duerme(9); if (!gsp_vivo()) return 2; if (RD(arr)!=v_arr || RD(aba)!=v_aba) break; }
    if (!abre_gsp()) return 7;
    if (!fbs){ /* de la memoria de la aplicacion, para que la direccion le valga a GSP y al menu HOME; una sola vez */
        u32 d=0; Result r=svcControlMemory(&d,0,0,2*UNO,MEMOP_ALLOC_LINEAR,MEMPERM_READ|MEMPERM_WRITE);
        if (R_FAILED(r)){ cierra_gsp(); return 6; }
        fbs=d;
    }
    real=(Info*)aba; panel_letra_sistema();
    { static Muestras ab, ar; memset(&ab,0,sizeof ab); memset(&ar,0,sizeof ar);
      Info *a=(Info*)arr; u32 c=real->cab, d=a->cab; Ent e=real->e[c&1], g=a->e[d&1];
      muestrea(c,&e,226,239,320,&ab); muestrea(d,&g,0,15,400,&ar);
      pan.acento=acento_de(&ab,&ar); }
    if (!gsp_vivo()){ cierra_gsp(); return 2; }
    /* Desvio. El hilo tiene menos prioridad que los de la aplicacion, asi que nunca la pilla a medias */
    memcpy(&falsa,(void*)real,sizeof falsa); falsa.cab&=~0xFF00u; cab0=falsa.cab;
    memset(nada,0,sizeof nada); nada[4]=nada[42+4]=0xFFFFFFFF; /* indice -1: ninguna lectura */
    __dsb(); P_ABA=(u32)&falsa; P_PAD=(u32)nada; P_TOQ=(u32)&nada[42]; __dsb();
    espera_gsp(); orig=real->e[real->cab&1]; cual=(int)(orig.activa&1);
    pan.cursor=0; for (int i=0;i<5;i++) if (t->min==panel_min[i]) pan.cursor=i;
    pan.pulsado=-1; dedo=0; t_vivo=t_uso=ahora(); v_arr=RD(arr); v_aba=falsa.cab;
    pan.aviso=aviso; abierto=1; pinta(t); ui_suena(1);
    return 0;
}
void ui_cierra(void){
    if (!abierto) return;
    abierto=0; cierra_gsp();
    if (gsp_vivo()){
        espera_gsp();
        Ent e=falsa.cab!=cab0?falsa.e[falsa.cab&1]:orig; /* la ultima imagen de la aplicacion */
        if (gsp_vivo()) entrega(&e);
    }
    if (P_ABA==(u32)&falsa) P_ABA=(u32)real;
    __dsb();
    /* Los botones, cuando no quede ninguno pulsado y HID haya olvidado los toques del panel (8 muestras) */
    int libre=0;
    for (int i=0;i<150 && libre<4;i++){ duerme(20); hidScanInput(); libre=(hidKeysHeld()&(0xFFF|KEY_TOUCH))?0:libre+1; }
    if (P_PAD==(u32)nada) P_PAD=r_pad;
    if (P_TOQ==(u32)&nada[42]) P_TOQ=r_toq;
    __dsb();
}
int ui_paso(Timer *t, u32 ab, u32 man, touchPosition tq){
    if (!abierto) return UI_CERRADO;
    u64 n=ahora(); int elige=-1, cambia=0, fin=0;
    if (!gsp_vivo() || ui_en_home()){ ui_cierra(); return UI_CERRADO; }
    { u32 a=RD(P_ARR), b=falsa.cab; if (a!=v_arr || b!=v_aba){ v_arr=a; v_aba=b; t_vivo=n; } }
    if (ab || dedo) t_uso=n;
    if (n-t_vivo>1500 || n-t_uso>30000){ ui_cierra(); return UI_CERRADO; } /* tapa, HOME u olvido */
    int dx=!!(ab&KEY_DRIGHT)-!!(ab&KEY_DLEFT), dy=!!(ab&KEY_DDOWN)-!!(ab&KEY_DUP);
    if (dx||dy){ pan.cursor=panel_mueve(pan.cursor,dx,dy); cambia=1; ui_suena(0); }
    if (ab&KEY_A) elige=pan.cursor;
    if (ab&(KEY_B|KEY_SELECT)) fin=1;
    if (man&KEY_TOUCH){
        int z=panel_toque(tq.px,tq.py); if (!dedo){ dedo=z<0?-1:z+1; if (z>=0) ui_suena(0); }
        int p=dedo>0 && z==dedo-1 ? z : -1;
        if (p!=pan.pulsado){ pan.pulsado=p; cambia=1; }
    } else if (dedo){
        if (pan.pulsado==PAN_VOLVER) fin=1; else if (pan.pulsado>=0){ elige=pan.pulsado; pan.cursor=elige; }
        pan.pulsado=-1; dedo=0; cambia=1;
    }
    if (elige>=0){ ui_suena(1); static int ultimo=30; int m=elige<5?panel_min[elige]:t->min?0:ultimo; if (m) ultimo=m; timer_set(t,m,(int64_t)osGetTime(),n); cambia=1; }
    if (fin){ ui_suena(2); ui_cierra(); return UI_CERRADO; }
    if (cambia || timer_quedan(t)!=pan.quedan) pinta(t);
    return UI_ABIERTO;
}

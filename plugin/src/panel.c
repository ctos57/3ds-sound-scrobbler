#include "panel.h"
#include "idioma.h"
#include <stdio.h>
#include <string.h>
typedef struct { uint16_t c, d; uint8_t w, h; int8_t x, y; uint16_t av; } Letra;
typedef struct { const Letra *l; const uint8_t *d; int n, asc; } Fuente;
#include "fuente.h"
#include "piezas.h"
#ifdef __3DS__
#include <3ds.h>
#endif

const int panel_min[PAN_OPC]={15,30,45,60,90,0};
static uint16_t *F;

/* --- Pintar --- */
#define PX(x,y) F[(x)*PAN_H+PAN_H-1-(y)]
static uint32_t mez(uint32_t a, uint32_t b, int t){ /* t de 0 (a) a 255 (b) */
    uint32_t r=0; for (int s=0;s<24;s+=8){ int x=a>>s&255, y=b>>s&255; r|=(uint32_t)((x*(255-t)+y*t+127)/255)<<s; } return r;
}
static uint16_t c565(uint32_t c){ return (c>>8&0xF800)|(c>>5&0x7E0)|(c>>3&0x1F); }
static void px(int x, int y, uint32_t c, int a){
    if (x<0||y<0||x>=PAN_W||y>=PAN_H||a<=0) return;
    if (a<255){
        uint16_t o=PX(x,y); uint32_t v=(o&0xF800u)<<8|(o&0x7E0u)<<5|(o&0x1Fu)<<3; v|=(v>>5&0x70007)|(v>>6&0x300);
        c=mez(v,c,a);
    }
    PX(x,y)=c565(c);
}
static float raiz(float x){ return __builtin_sqrtf(x); }
static const Letra *letra(const Fuente *f, int c){
    for (int i=0;i<f->n;i++) if (f->l[i].c==c) return &f->l[i];
    return &f->l[0];
}
static int sig(const char **s){ /* UTF-8 de hasta dos bytes */
    int c=(uint8_t)*(*s)++; if (c>=0xC0 && **s) c=(c&31)<<6|((uint8_t)*(*s)++&63);
    return c;
}
static int ancho(const Fuente *f, const char *s){ int w=0; while (*s) w+=letra(f,sig(&s))->av; return (w+8)/16; }
/* y = parte alta de las mayusculas */
static void texto(const Fuente *f, int x, int y, const char *s, uint32_t c, int alfa){
    int p=x*16;
    while (*s){
        const Letra *l=letra(f,sig(&s)); const uint8_t *d=f->d+l->d; int ox=(p+8)/16+l->x;
        for (int k=0;k<l->w*l->h;k++){
            int v=k&1?d[k/2]>>4:d[k/2]&15;
            if (v) px(ox+k%l->w,y+l->y+k/l->w,c,v*17*alfa/255);
        }
        p+=l->av;
    }
}

/* --- Letra de la consola: hojas A4 en teselas de 8x8, como las usa la GPU --- */
#ifdef __3DS__
static CFNT_s *sis;
void panel_letra_sistema(void){
    Handle turno=0; if (sis) return;
    if (R_FAILED(APT_GetLockHandle(0,&turno))) return; /* el turno de APT es de toda la aplicacion */
    if (svcWaitSynchronization(turno,1000000000LL)==0){
        if (R_SUCCEEDED(fontEnsureMapped())){ sis=fontGetSystemFont(); if (sis && fontGetGlyphInfo(sis)->sheetFmt!=GPU_A4) sis=NULL; }
        svcReleaseMutex(turno);
    }
    svcCloseHandle(turno);
}
static int a4(const uint8_t *h, int w, int x, int y){
    int m=0; for (int b=0;b<3;b++) m|=(x>>b&1)<<(2*b)|(y>>b&1)<<(2*b+1);
    int i=((y>>3)*(w>>3)+(x>>3))*64+m; return i&1?h[i/2]>>4:h[i/2]&15;
}
static float sis_ancho(const char *s, float e){ float w=0; while (*s) w+=fontGetCharWidthInfo(sis,fontGlyphIndexFromCodePoint(sis,sig(&s)))->charWidth*e; return w; }
static void sis_texto(float x, int base, const char *s, float e, uint32_t c){
    const TGLP_s *g=fontGetGlyphInfo(sis); int por=g->nRows*g->nLines;
    while (*s){
        int n=fontGlyphIndexFromCodePoint(sis,sig(&s)); charWidthInfo_s *an=fontGetCharWidthInfo(sis,n);
        const uint8_t *hoja=fontGetGlyphSheetTex(sis,n/por); int k=n%por;
        int cx=k%g->nRows*(g->cellWidth+1)+1, cy=k/g->nRows*(g->cellHeight+1)+1;
        float x0=x+an->left*e, y0=base-g->baselinePos*e; int gw=an->glyphWidth, gh=g->cellHeight;
        for (int j=(int)y0;j<y0+gh*e;j++) for (int i=(int)x0;i<x0+gw*e;i++){
            int v=0; /* 4x4 muestras por punto */
            for (int q=0;q<16;q++){
                float fx=(i+(q%4+.5f)/4-x0)/e, fy=(j+(q/4+.5f)/4-y0)/e;
                if (fx>=0&&fy>=0&&fx<gw&&fy<gh) v+=a4(hoja,g->sheetWidth,cx+(int)fx,cy+(int)fy);
            }
            if (v) px(i,j,c,v*255/240);
        }
        x+=an->charWidth*e;
    }
}
#else
void panel_letra_sistema(void){}
#endif
/* Texto con la linea de base en y; cuerpo como en ui_text del kit (30 = tamanyo natural). al: 0 izquierda, 1 centro, 2 derecha */
static void letrero(int x, int y, const char *s, int cuerpo, uint32_t c, int al){
#ifdef __3DS__
    if (sis){ float e=cuerpo/30.f, w=sis_ancho(s,e); sis_texto((float)(int)(x-w*al/2+.5f),y,s,e,c); return; }
#endif
    int num=1; for (const char *p=s;*p;p++) if ((*p<'0'||*p>'9')&&*p!=' ') num=0;
    const Fuente *f=num&&cuerpo>=24?&F20:cuerpo>=18?&F16:&F13;
    texto(f,x-ancho(f,s)*al/2,y-f->asc,s,c,255);
}

/* --- Piezas de 3ds-uikit --- */
#define FONDO  0xE9E4DA
#define TINTA  0x6B6559
#define TENUE  0x857D70
static int luz(uint32_t c){ return ((c>>16&255)*77+(c>>8&255)*150+(c&255)*29)>>8; }
static uint32_t sobre(uint32_t c){ return luz(c)>172?0x3E3833:0xFFFFFF; }
static uint32_t c888(uint16_t o){ uint32_t v=(o&0xF800u)<<8|(o&0x7E0u)<<5|(o&0x1Fu)<<3; return v|(v>>5&0x70007)|(v>>6&0x300); }
/* El azul de las piezas pasa al color de la interfaz conservando sus luces */
static uint32_t tinta_de(uint32_t c, uint32_t ac, int ref){
    int l=luz(c); return l<ref?mez(0,ac,l*255/ref):mez(ac,0xFFFFFF,(l-ref)*255/(256-ref));
}
/* La pieza p con su elemento en x,y y de ancho w (solo estira el centro), recortada a [rx0,rx1). ac<0: sus colores */
static void pieza(const Pieza *p, int x, int y, int w, int rx0, int rx1, int64_t ac){
    int W=p->cap?w+p->izq*2:p->w, ref=0;
    if (ac>=0) ref=luz(c888(p->c[(p->arr+(p->h-p->arr)/2)*p->w+p->w/2]));
    for (int i=0;i<W;i++){
        int X=x-p->izq+i, s=!p->cap?i:i<p->cap?i:i>=W-p->cap?p->w-(W-i):p->cap;
        if (X<rx0||X>=rx1) continue;
        for (int j=0;j<p->h;j++){
            int k=j*p->w+s, a=p->a[k]; if (!a) continue;
            uint32_t c=c888(p->c[k]); px(X,y-p->arr+j,ac>=0?tinta_de(c,(uint32_t)ac,ref):c,a);
        }
    }
}
/* Las cuatro esquinas que marcan lo elegido con la cruceta, como en el kit */
static void marca(int x, int y, int w, int h, uint32_t c){
    float cx=x+w/2.f, cy=y+h/2.f;
    for (int j=y-5;j<y+h+5;j++) for (int i=x-5;i<x+w+5;i++){
        if ((i>=x+13&&i<x+w-13)||(j>=y+13&&j<y+h-13)) continue;
        float dx=__builtin_fabsf(i+.5f-cx)-(w/2.f-15), dy=__builtin_fabsf(j+.5f-cy)-(h/2.f-15), d;
        d=(dx<=0||dy<=0?(dx>dy?dx:dy):raiz(dx*dx+dy*dy))-17.5f; if (d<0) d=-d;
        float a=2-d; if (a>0) px(i,j,c,a>=1?255:(int)(a*255));
    }
}
static const struct { short x, y, w, h; } zona[PAN_OPC+1]={
    {10,38,56,70},{71,38,56,70},{132,38,56,70},{193,38,56,70},{254,38,56,70},{10,120,300,40},{0,209,110,31}};
#define CORTE 200

void panel_dibuja(uint16_t *fb, const Panel *p){
    char s[80]; uint32_t ac=p->acento; F=fb;
    int activo=p->elegido>0;
    for (int i=0;i<PAN_W*PAN_H;i++) fb[i]=c565(FONDO);
    for (int y=209;y<PAN_H;y++){ uint32_t c=y==209?mez(ac,0xFFFFFF,130):mez(mez(ac,0xFFFFFF,40),mez(ac,0,30),(y-210)*255/29); for (int x=0;x<PAN_W;x++) px(x,y,c,255); }
    if (p->aviso){ letrero(160,118,p->aviso,20,TINTA,1); return; } /* de camino a otra aplicacion */
    letrero(160,25,T->titulo,18,TINTA,1);
    for (int i=0;i<5;i++){
        int on=activo && p->elegido==panel_min[i], h=on||p->pulsado==i, x=zona[i].x, m=x+zona[i].w/2;
        pieza(h?&P_TILE_DOWN:&P_TILE,x,38,56,0,320,h?(int64_t)ac:-1);
        uint32_t t=h?sobre(ac):TINTA;
        snprintf(s,sizeof s,"%d",panel_min[i]); letrero(m,77+h,s,28,t,1); letrero(m,96+h,T->min,15,t,1);
    }
    /* Interruptor de dos mitades, como el de StreetPass en 3DS Sound */
    pieza(&P_WIDE,10,120,300,0,activo?CORTE:320,-1);
    if (activo) pieza(&P_WIDE_DOWN,10,120,300,CORTE,320,ac);
    else for (int y=122;y<158;y++) px(CORTE,y,0x8F867A,120);
    letrero(105,146,T->apagar,17,TINTA,1);
    letrero((CORTE+310)/2,146,activo?T->si:T->no,17,activo?sobre(ac):TENUE,1);
    if (activo) snprintf(s,sizeof s,p->quedan==1?T->queda:T->quedan,p->quedan,p->hora,p->minuto);
    else snprintf(s,sizeof s,"%s",T->elige);
    letrero(160,186,s,15,TENUE,1);
    if (p->cursor>=0 && p->cursor<PAN_OPC) marca(zona[p->cursor].x,zona[p->cursor].y,zona[p->cursor].w,zona[p->cursor].h,ac);
    pieza(p->pulsado==PAN_VOLVER?&P_TAB_L_DOWN:&P_TAB_L,0,209,0,0,320,-1);
    letrero(52,231,T->volver,18,0xFFFFFF,1);
}
int panel_toque(int x, int y){
    for (int i=0;i<=PAN_OPC;i++) if (x>=zona[i].x-3&&x<zona[i].x+zona[i].w+3&&y>=zona[i].y-3&&y<zona[i].y+zona[i].h+3) return i;
    return -1;
}
int panel_mueve(int c, int dx, int dy){
    static int col=1;
    if (c<5) col=c;
    if (dy) return dy>0?5:col;
    if (dx && c<5) return (c+dx+5)%5;
    return c;
}

/* --- Color de la interfaz --- */
void acento_suma(Muestras *m, uint32_t c){ m->n[(c>>12&0xF00)|(c>>8&0xF0)|(c>>4&0xF)]++; m->total++; }
static uint32_t gana(const Muestras *m, int vivo, uint32_t *votos){
    /* Tonos parecidos (la franja lleva degradado) suman juntos: el centro es el mas repetido */
    uint32_t mejor=0, b=0;
    for (int i=0;i<4096;i++){
        int r=i>>8, g=i>>4&15, z=i&15, mx=r>g?r:g, mn=r<g?r:g; if (z>mx) mx=z; if (z<mn) mn=z;
        if (vivo && mx-mn<4) continue;
        if (m->n[i]>mejor){ mejor=m->n[i]; b=i; }
    }
    if (!mejor){ *votos=0; return 0; }
    uint64_t R=0,G=0,B=0; uint32_t n=0; int r0=b>>8,g0=b>>4&15,b0=b&15;
    for (int r=r0-2;r<=r0+2;r++) for (int g=g0-2;g<=g0+2;g++) for (int z=b0-2;z<=b0+2;z++){
        if (r<0||g<0||z<0||r>15||g>15||z>15) continue;
        uint32_t k=m->n[r<<8|g<<4|z]; n+=k; R+=k*r; G+=k*g; B+=k*z;
    }
    *votos=n;
    return (uint32_t)(R*17/n)<<16|(uint32_t)(G*17/n)<<8|(uint32_t)(B*17/n);
}
uint32_t acento_de(const Muestras *ab, const Muestras *ar){
    uint32_t v,c;
    c=gana(ab,1,&v); if (ab->total && v*100>=ab->total*12) return c;
    c=gana(ar,1,&v); if (ar->total && v*100>=ar->total*40) return c;
    return ACENTO_NEUTRO;
}

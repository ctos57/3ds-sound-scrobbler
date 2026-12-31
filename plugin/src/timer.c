#include "timer.h"
#include <stdio.h>
#include <stdlib.h>
void timer_set(Timer *t, int min, int64_t wall, uint64_t mono){
    t->min=min; t->left=(int64_t)min*TM_MINUTO; t->wall=wall; t->mono=mono;
}
int timer_step(Timer *t, int64_t wall, uint64_t mono){
    int64_t dw=wall-t->wall, dm=(int64_t)(mono-t->mono);
    t->wall=wall; t->mono=mono;
    if (!t->min) return TM_NADA;
    if (dm<0) dm=0;
    t->left-=dw>dm?dw:dm;
    if (t->left>0) return TM_NADA;
    int r=t->left<-TM_TARDE?TM_CADUCA:TM_VENCE;
    t->min=0; t->left=0;
    return r;
}
int timer_quedan(const Timer *t){ return t->min && t->left>0 ? (int)((t->left+TM_MINUTO-1)/TM_MINUTO) : 0; }
int timer_siguiente(int m){ return m<15?15:m<30?30:m<45?45:m<60?60:m<90?90:0; }
int timer_pulsa(Timer *t, int64_t wall, uint64_t mono){
    int cambia=!t->min || (t->visto && mono-t->visto<15000);
    if (cambia) timer_set(t,timer_siguiente(t->min),wall,mono);
    t->visto=mono;
    return cambia;
}
void timer_hora(int64_t wall, int *h, int *m){
    int64_t x=wall/60000%1440; if (x<0) x+=1440;
    *h=(int)(x/60); *m=(int)(x%60);
}
int timer_guarda(const Timer *t, int64_t wall, char *o, int n){
    return t->min && t->left>0 ? snprintf(o,n,"%d %lld\n",t->min,(long long)(wall+t->left)) : 0;
}
int timer_lee(Timer *t, const char *s, int64_t wall, uint64_t mono){
    char *p; int m=(int)strtol(s,&p,10); int64_t queda=strtoll(p,NULL,10)-wall;
    if (m<=0 || m>90 || queda<=0 || queda>(int64_t)m*TM_MINUTO) return 0; /* vencido, o la hora ha cambiado */
    timer_set(t,m,wall,mono); t->left=queda; return 1;
}
int selec_step(Selec *s, int sel, int lr, int otra){
    if (sel && lr && s->fase!=SELEC_NULA){ s->fase=SELEC_NULA; return SEL_DIAG; }
    if (!sel){ int r=s->fase==SELEC_SOLO && !otra ? SEL_SOLO : SEL_NADA; s->fase=SELEC_LIBRE; return r; }
    if (s->fase==SELEC_LIBRE) s->fase=SELEC_SOLO;
    if (otra && s->fase==SELEC_SOLO) s->fase=SELEC_MIXTA;
    return SEL_NADA;
}

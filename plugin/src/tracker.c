#include "tracker.h"
#include <string.h>
static int same(const uint16_t *a, const uint16_t *b){
    for (int i=0;i<PATH_LEN;i++){ if (a[i]!=b[i]) return 0; if (!a[i]) return 1; }
    return 1;
}
int tracker_step(Tracker *t, const Sample *s, uint64_t now, int64_t wall){
    if (!s->path[0] || s->dur<1000 || s->dur>24u*3600*1000 || s->pos>s->dur+5000) return EV_NONE;
    int restart = s->pos<5000 && s->pos+3000<t->cur.pos && (t->done || t->cur.pos+5000>=t->cur.dur);
    if (!t->active || t->cur.dur!=s->dur || restart || !same(t->cur.path,s->path)){
        memset(t,0,sizeof *t);
        t->cur=*s; t->active=1; t->moved_ms=now; t->started=wall-s->pos/1000;
        return EV_NONE;
    }
    if (s->pos!=t->cur.pos){
        /* Un salto mayor que el tiempo transcurrido es que han movido la barra: no cuenta.
           Con la tapa cerrada la posicion puede avanzar a trompicones, y eso si cuenta. */
        if (s->pos>t->cur.pos){
            uint64_t d=s->pos-t->cur.pos;
            if (d<=(now-t->moved_ms)*2+2000) t->listened+=d;
        }
        t->cur.pos=s->pos; t->moved_ms=now;
    }
    if (!t->done && s->dur>=30000 && (t->listened>=s->dur/2 || t->listened>=240000)){
        t->done=1; return EV_SCROBBLE;
    }
    if (!t->now_sent && !t->done && t->listened>=8000){ t->now_sent=1; return EV_NOW; }
    return EV_NONE;
}

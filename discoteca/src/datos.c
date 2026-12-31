#include "datos.h"
#include "idioma.h"
#include "hilo.h"
#include "lb.h"
#include "red.h"
#include "yt.h"
#include <stdio.h>
#include <string.h>
static cerrojo c;
static hilo h;
static volatile int corre, vivo, entrada, total = -1;
static int num, hecha;
static peticion pend;
static lista *llega;
static lista *activ[LB_PERIODOS];
static volatile int act_pide[LB_PERIODOS];
static int64_t act_otra[LB_PERIODOS];
static char mal[160];
static struct { lista *l; int64_t t; } guardada[LB_CLASES][LB_PERIODOS];    /* las estadísticas cambian una vez al día */

static lista *calco(const lista *l)
{
    lista *o = lista_nueva();
    if (!o) return NULL;
    *o = *l;
    o->c = malloc((size_t)(l->n ? l->n : 1) * sizeof(cosa));
    if (!o->c) { free(o); return NULL; }
    memcpy(o->c, l->c, (size_t)l->n * sizeof(cosa));
    o->cabe = l->n;
    return o;
}
static lista *mal_lista(const char *e) { lista *l = lista_nueva(); if (l) copia(l->error, sizeof l->error, e); return l; }

static int entra(red *r)
{
    char e[160] = "";
    if (entrada == 1) return 1;
    if (!lb_clave[0] && !lb_lee_clave()) { entrada = 2; return 0; }
    int k = lb_entra(r, e, sizeof e);
    echa(&c);
    copia(mal, sizeof mal, e);
    quita(&c);
    entrada = k == 1 ? 1 : 3;
    if (k == 1) total = lb_total(r);
    return k == 1;
}
static lista *disco(red *r, const peticion *p)
{
    char e[160] = "", q[320];
    const char *ficha = p->de.ficha;
    char f[48] = "";
    if (strncmp(ficha, "MPRE", 4)) {    /* de ListenBrainz solo se sabe el nombre */
        const char *d = p->de.tipo == C_DISCO ? p->de.titulo : p->de.disco;
        snprintf(q, sizeof q, "%s %s", p->de.artista, d);
        lista *l = yt_busca(r, q, YT_DISCOS, e, sizeof e);
        int nota = 0;
        for (int i = 0; l && i < l->n; i++) {
            int t = parecidos(l->c[i].titulo, d), a = parecidos(l->c[i].artista, p->de.artista), s = t * 10 + a * 5;
            if (t && a && s > nota) nota = s, copia(f, sizeof f, l->c[i].ficha);
        }
        lista_libera(l);
        if (!f[0]) return mal_lista(e[0] ? e : _("Ese disco no está en YouTube Music, o no con ese nombre."));
        ficha = f;
    }
    lista *l = yt_disco(r, ficha, e, sizeof e);
    return l ? l : mal_lista(e);
}
static lista *hace(red *r, const peticion *p)
{
    char e[160] = "";
    lista *l = NULL;
    if (p->modo == M_BUSCA) {
        l = yt_busca(r, p->que, p->clase ? YT_DISCOS : YT_CANCIONES, e, sizeof e);
        if (l && !l->n) snprintf(l->error, sizeof l->error, _("No hay resultados."));
        return l ? l : mal_lista(e);
    }
    if (p->modo == M_DISCO) return disco(r, p);
    if (!entra(r)) return mal_lista(entrada == 2 ? _("Falta la clave de ListenBrainz.\nGuárdala en la tarjeta, en 3ds/discoteca/token.txt") : mal);
    if (p->modo == M_ESCUCHAS) return lb_escuchas(r);
    if (p->modo == M_LISTAS) return lb_listas(r);
    if (p->modo == M_LISTA) return lb_canciones_de(r, &p->de);
    lista **g = &guardada[p->clase][p->periodo].l;
    int64_t *t = &guardada[p->clase][p->periodo].t;
    if (*g && ms_ahora() - *t < 3600000) return calco(*g);
    l = lb_mas(r, p->clase, p->periodo);
    if (l && l->n) { lista_libera(*g); *g = calco(l); *t = ms_ahora(); }
    return l;
}
static void trabaja(void *u)
{
    (void)u;
    red *r = red_nueva(&vivo);
    vivo = 1;
    if (r) entra(r);
    while (r && corre) {
        peticion p;
        int n = 0, a = -1;
        echa(&c);
        if (num != hecha) p = pend, n = num, vivo = corre;
        else for (int i = 0; i < LB_PERIODOS; i++) if (act_pide[i] && !activ[i] && ms_ahora() >= act_otra[i]) { a = i; vivo = corre; break; }
        quita(&c);
        if (n) {
            lista *l = hace(r, &p);
            echa(&c);
            hecha = n;
            if (n == num && vivo) lista_libera(llega), llega = l; else lista_libera(l);
            quita(&c);
        } else if (a >= 0) {
            lista *l = entrada == 2 ? NULL : entra(r) ? lb_actividad(r, a) : NULL;
            if (l && l->n_barras) { echa(&c); activ[a] = l; quita(&c); }
            if (entrada == 1 && total < 0) total = lb_total(r);
            if (!activ[a]) lista_libera(l), act_otra[a] = ms_ahora() + (vivo ? 30000 : 0);
        } else duerme_ms(40);
    }
    red_libera(r);
}
void datos_inicia(void)
{
    cerrojo_inicia(&c);
    corre = 1;
    if (!hilo_abre(&h, trabaja, NULL, 96 * 1024, 3, -2)) corre = 0, entrada = 3;
}
void datos_termina(void)
{
    corre = vivo = 0;
    hilo_cierra(&h);
    lista_libera(llega), llega = NULL;
}
int datos_pide(const peticion *p)
{
    echa(&c);
    pend = *p;
    int n = ++num;
    vivo = 0;                           /* corta lo que esté bajando; el hilo la vuelve a poner al empezar esta */
    lista_libera(llega), llega = NULL;
    quita(&c);
    return n;
}
lista *datos_recoge(int n)
{
    lista *l = NULL;
    echa(&c);
    if (n == num && hecha == n) l = llega, llega = NULL;
    quita(&c);
    return l;
}
const lista *datos_actividad(int p) { act_pide[p] = 1; return activ[p]; }
int datos_total(void) { return total; }
int datos_entrada(char *e, size_t n) { echa(&c); if (e) copia(e, n, mal); quita(&c); return entrada; }

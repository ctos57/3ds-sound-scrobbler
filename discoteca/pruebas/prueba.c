/* En el PC, con YouTube y ListenBrainz de verdad: gcc … && ./prueba CARPETA USUARIO */
#include "../src/biblio.h"
#include "../src/cola.h"
#include "../src/hilo.h"
#include "../src/lb.h"
#include "../src/red.h"
#include "../src/yt.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void ve(const lista *l, int k) { if (!l) { puts("  NULL"); return; } printf("  n=%d «%s» «%s» %s\n", l->n, l->titulo, l->sub, l->error); for (int i = 0; i < l->n && i < k; i++) { const cosa *c = &l->c[i]; printf("   %d|%s|%s|%s|%s|%s|p%d %d %ds x%d %lld|%.60s\n", c->tipo, c->titulo, c->artista, c->disco, c->vid, c->ficha, c->pista, c->anio, c->segs, c->veces, (long long)c->cuando, c->foto); } }
int main(int a, char **v)
{
    char e[200] = "", t[100];
    norma(t, sizeof t, "Canción Ñandú (Remastered 2011)", 1); assert(!strcmp(t, "cancionnandu"));
    norma(t, sizeof t, "Šķ Žø łß", 0); puts(t);
    assert(parecidos("Rather Be (feat. Jess Glynne)", "Rather Be") == 2); assert(!parecidos("Hola", "Adiós"));
    assert(biblio_huella("Clean Bandit", "Rather Be (feat. Jess Glynne)") == biblio_huella("Clean Bandit & Otro", "Rather Be"));
    assert(biblio_huella("Queen", "Bohemian Rhapsody (Remastered 2011)") == biblio_huella("QUEEN", "Bohemian Rhapsody"));
    assert(biblio_huella("Queen", "Tema (Live)") != biblio_huella("Queen", "Tema"));
    assert(biblio_huella("Daft Punk", "Something About Us (Love Theme from Interstella 5555)") != biblio_huella("Daft Punk", "Something About Us"));
    volatile int si = 1;
    assert(red_arranca("romfs/ca.pem"));
    red *r = red_nueva(&si);
    lista *l = yt_busca(r, "clean bandit rather be", YT_CANCIONES, e, sizeof e); ve(l, 3); puts(e); assert(l && l->n);
    cosa k = l->c[0]; lista_libera(l);
    l = yt_busca(r, "Rosalía \"Motomami\"", YT_DISCOS, e, sizeof e); ve(l, 2); assert(l && l->n);
    cosa dd = l->c[0]; lista_libera(l); l = yt_disco(r, dd.ficha, e, sizeof e); ve(l, 3); lista_libera(l);
    strcpy(lb_usuario, a > 2 ? v[2] : "mr_monkey");
    ve(l = lb_escuchas(r), 2); lista_libera(l);
    for (int i = 0; i < LB_CLASES; i++) ve(l = lb_mas(r, i, LB_SIEMPRE), 2), lista_libera(l);
    for (int i = 0; i < LB_PERIODOS; i++) { l = lb_actividad(r, i); printf("  barras %d corte %d: ", l->n_barras, l->corte); for (int j = 0; j < l->n_barras; j++) printf("%d ", l->barra[j]); puts(l->error); lista_libera(l); }
    l = lb_listas(r); ve(l, 6); cosa ll = l->n > 1 ? l->c[1] : l->c[0]; lista_libera(l); ve(l = lb_canciones_de(r, &ll), 3); lista_libera(l);
    biblio_raiz_prueba(v[1]); biblio_lee(&si); printf("biblioteca: %d\n", biblio_canciones());
    char casa[200]; snprintf(casa, sizeof casa, "%s/../", v[1]); cola_inicia(casa);
    cosa x = {0}; strcpy(x.titulo, "Bohemian Rhapsody"); strcpy(x.artista, "Queen");
    cosa y = {0}; strcpy(y.titulo, "zzqx no existe"); strcpy(y.artista, "nadie nadie");
    cosa z = {0}; strcpy(z.titulo, "Some Nights"); strcpy(z.artista, "fun.");
    assert(cola_mete(&k) == 1 && cola_mete(&k) == -1 && cola_mete(&x) == 1 && cola_mete(&y) == 1 && cola_mete(&z) == 1);
    while (cola_pendientes()) duerme_ms(100);
    for (int i = 0; i < cola_n(); i++) { descarga d; cola_mira(i, &d); printf("%s: %d %s\n", d.c.titulo, d.estado, d.error); }
    assert(biblio_tengo("Clean Bandit", "Rather Be") && biblio_tengo("Queen", "Bohemian Rhapsody"));
    cola_termina(); red_libera(r); red_termina(); puts("BIEN"); return 0;
}

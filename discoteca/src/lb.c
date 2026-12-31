#include "lb.h"
#include "idioma.h"
#include "jd.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef LB
#define LB "https://api.listenbrainz.org/1/"
#endif
#define TOPE (3 * 1024 * 1024)
char lb_clave[64], lb_usuario[64];
const char *const lb_periodo[LB_PERIODOS] = {"Esta semana", "Este mes", "Este año", "Siempre"};
static const char *const rango[LB_PERIODOS] = {"this_week", "this_month", "this_year", "all_time"};

int lb_lee_clave(void)
{
    static const char *const f[] = {"sdmc:/3ds/discoteca/token.txt", "sdmc:/3ds/3ds-sound-scrobbler/token.txt"};
    for (int i = 0; i < 2; i++) {
        FILE *a = fopen(f[i], "rb");
        char b[128];
        size_t n = a ? fread(b, 1, sizeof b, a) : 0, k = 0;
        if (a) fclose(a);
        for (size_t j = 0; j < n && k + 1 < sizeof lb_clave; j++) if (isalnum((unsigned char)b[j]) || b[j] == '-') lb_clave[k++] = b[j];
        lb_clave[k] = 0;
        if (k >= 30) return 1;
    }
    lb_clave[0] = 0;
    return 0;
}
static jd_doc *pide(red *r, const char *ruta, int *k, char *error, size_t n)
{
    char u[400];
    snprintf(u, sizeof u, LB "%s", ruta);
    char *t = red_pide(r, u, NULL, lb_clave, NULL, TOPE, NULL, k);
    jd_doc *d = jd_lee(t);
    if (d) return d;
    if (*k == 204) snprintf(error, n, _("ListenBrainz aún no lo ha calculado.\nPrueba con otro periodo (L y R)."));
    else if (*k == 429) snprintf(error, n, _("Demasiadas preguntas seguidas a ListenBrainz. Espera unos segundos."));
    else if (*k && *k != 200) snprintf(error, n, _("ListenBrainz responde %d. Prueba más tarde."), *k);
    else snprintf(error, n, _("No se pudo hablar con ListenBrainz.\n%s"), red_fallo(r));
    return NULL;
}
int lb_entra(red *r, char *error, size_t n)
{
    int k = 0;
#ifdef PRUEBA                           /* en el emulador, un usuario cualquiera: sus datos son públicos */
    FILE *f = fopen("sdmc:/usuario.txt", "r");
    if (f) { lb_clave[0] = 0; if (fscanf(f, "%63s", lb_usuario) != 1) lb_usuario[0] = 0; fclose(f); return lb_usuario[0] != 0; }
#endif
    jd_doc *d = pide(r, "validate-token", &k, error, n);
    if (!d) return -1;
    copia(lb_usuario, sizeof lb_usuario, jd_s(jd_raiz(d), "user_name"));
    jd_libera(d);
    if (!lb_usuario[0]) snprintf(error, n, _("ListenBrainz no reconoce la clave de la tarjeta."));
    return lb_usuario[0] != 0;
}
static const char *yo(void)             /* el nombre, apto para una dirección */
{
    static __thread char o[200];
    size_t k = 0;
    for (const char *p = lb_usuario; *p && k + 4 < sizeof o; p++) {
        if (isalnum((unsigned char)*p) || strchr("-_.~", *p)) o[k++] = *p; else k += (size_t)sprintf(o + k, "%%%02X", (unsigned char)*p);
    }
    o[k] = 0;
    return o;
}
int lb_total(red *r)
{
    char u[300], e[160];
    int k = 0;
    snprintf(u, sizeof u, "user/%s/listen-count", yo());
    jd_doc *d = pide(r, u, &k, e, sizeof e);
    int t = d ? (int)jd_n(jd_raiz(d), "payload.count") : -1;
    jd_libera(d);
    return t;
}
static void portada(cosa *c, const jd *j)       /* de Cover Art Archive, a 250 puntos */
{
    const char *m = jd_s(j, "caa_release_mbid");
    long long i = jd_n(j, "caa_id");
    if (m[0] && i > 0) snprintf(c->foto, sizeof c->foto, "https://coverartarchive.org/release/%s/%lld-250.jpg", m, i);
}
lista *lb_escuchas(red *r)
{
    char u[300];
    int k = 0;
    lista *l = lista_nueva();
    if (!l) return NULL;
    snprintf(u, sizeof u, "user/%s/listens?count=60", yo());
    jd_doc *d = pide(r, u, &k, l->error, sizeof l->error);
    const jd *a = jd_de(jd_raiz(d), "payload.listens");
    for (const jd *q = a ? a->hijo : NULL; q; q = q->sig) {
        const jd *t = jd_de(q, "track_metadata");
        cosa *c = lista_otra(l);
        if (!c) break;
        c->tipo = C_CANCION;
        copia(c->titulo, sizeof c->titulo, jd_s(t, "track_name"));
        copia(c->artista, sizeof c->artista, jd_s(t, "artist_name"));
        copia(c->disco, sizeof c->disco, jd_s(t, "release_name"));
        c->segs = (int)(jd_n(t, "additional_info.duration_ms") / 1000);
        if (!c->segs) c->segs = (int)jd_n(t, "additional_info.duration");
        c->cuando = jd_n(q, "listened_at");
        portada(c, jd_de(t, "mbid_mapping"));
    }
    jd_libera(d);
    if (!l->n && !l->error[0]) snprintf(l->error, sizeof l->error, _("Todavía no hay escuchas."));
    return l;
}
lista *lb_mas(red *r, int clase, int p)
{
    static const char *const que[] = {"artists", "releases", "recordings"};
    static const char *const nom[] = {"artist_name", "release_name", "track_name"};
    static const char *const tot[] = {"payload.total_artist_count", "payload.total_release_count", "payload.total_recording_count"};
    static const uint8_t tipo[] = {C_ARTISTA, C_DISCO, C_CANCION};
    char u[300], ruta[40];
    int k = 0;
    lista *l = lista_nueva();
    if (!l) return NULL;
    snprintf(u, sizeof u, "stats/user/%s/%s?count=50&range=%s", yo(), que[clase], rango[p]);
    jd_doc *d = pide(r, u, &k, l->error, sizeof l->error);
    snprintf(ruta, sizeof ruta, "payload.%s", que[clase]);
    const jd *a = jd_de(jd_raiz(d), ruta);
    l->distintos = (int)jd_n(jd_raiz(d), tot[clase]);
    for (const jd *q = a ? a->hijo : NULL; q; q = q->sig) {
        cosa *c = lista_otra(l);
        if (!c) break;
        c->tipo = tipo[clase];
        copia(c->titulo, sizeof c->titulo, jd_s(q, nom[clase]));
        copia(c->artista, sizeof c->artista, jd_s(q, "artist_name"));
        copia(c->disco, sizeof c->disco, jd_s(q, "release_name"));
        c->veces = (int)jd_n(q, "listen_count");
        portada(c, q);
    }
    jd_libera(d);
    if (!l->n && !l->error[0]) snprintf(l->error, sizeof l->error, _("Aún no hay nada en este periodo."));
    return l;
}
lista *lb_actividad(red *r, int p)
{
    char u[300];
    int k = 0;
    lista *l = lista_nueva();
    if (!l) return NULL;
    snprintf(u, sizeof u, "stats/user/%s/listening-activity?range=%s", yo(), rango[p]);
    jd_doc *d = pide(r, u, &k, l->error, sizeof l->error);
    const jd *a = jd_de(jd_raiz(d), "payload.listening_activity");
    int empezo = 0;
    for (const jd *q = a ? a->hijo : NULL; q && l->n_barras < 64; q = q->sig) {
        int v = (int)jd_n(q, "listen_count"), i = l->n_barras;
        if (p == LB_SIEMPRE && !v && !empezo) continue;         /* los años de antes de tener cuenta */
        empezo = 1;
        if (p == LB_SEMANA ? i == 7 : p == LB_ANIO ? i == 12 : p == LB_MES && i && !strncmp(jd_s(q, "time_range"), "01 ", 3)) l->corte = i;
        if (p == LB_SIEMPRE && !l->total) l->total = (int)strtol(jd_s(q, "time_range"), NULL, 10);     /* el primer año */
        l->barra[l->n_barras++] = v;
    }
    jd_libera(d);
    return l;
}
static void nombre_lista(cosa *c, const char *t)    /* «Weekly Jams for X, week of 2026-12-28 Mon» */
{
    const char *const es[][3] = {
        {"Daily Jams", _("Mezcla del día"), _("Lo que sueles escuchar, para hoy")},
        {"Weekly Jams", _("Mezcla de la semana"), _("Lo que sueles escuchar, para esta semana")},
        {"Weekly Exploration", _("Para descubrir"), _("Canciones nuevas para ti, de esta semana")},
        {"Top Discoveries", _("Descubrimientos"), _("Lo que más descubriste ese año")},
        {"Top Missed Recordings", _("Lo que te perdiste"), _("Lo que oyeron otros con gustos como los tuyos")}};
    copia(c->titulo, sizeof c->titulo, t);
    for (unsigned i = 0; i < sizeof es / sizeof *es; i++) if (!strncmp(t, es[i][0], strlen(es[i][0]))) {
        const char *a = strstr(t, " of 20");
        int anio = a ? atoi(a + 4) : 0, dia = 0, mes = 0, y = 0;
        const char *f = strstr(t, "week of ");
        copia(c->artista, sizeof c->artista, es[i][2]);
        if (f && sscanf(f + 8, "%d-%d-%d", &y, &mes, &dia) == 3) snprintf(c->titulo, sizeof c->titulo, "%s (%d/%d)", es[i][1], dia, mes);
        else if (i > 2 && anio) snprintf(c->titulo, sizeof c->titulo, _("%s de %d"), es[i][1], anio);
        else copia(c->titulo, sizeof c->titulo, es[i][1]);
    }
}
lista *lb_listas(red *r)
{
    char u[300];
    int k = 0;
    lista *l = lista_nueva();
    if (!l) return NULL;
    snprintf(u, sizeof u, "user/%s/playlists/createdfor?count=25", yo());
    jd_doc *d = pide(r, u, &k, l->error, sizeof l->error);
    const jd *a = jd_de(jd_raiz(d), "playlists");
    if (d) {                            /* la radio de recomendaciones: no es una lista guardada, se hace al pedirla */
        cosa *c = lista_otra(l);
        if (c) c->tipo = C_LISTA, copia(c->titulo, sizeof c->titulo, _("Recomendadas para ti")), copia(c->artista, sizeof c->artista, _("Según lo que escuchas")), copia(c->ficha, sizeof c->ficha, "radio");
    }
    for (const jd *q = a ? a->hijo : NULL; q; q = q->sig) {
        const char *id = strrchr(jd_s(q, "playlist.identifier"), '/');
        cosa *c = id ? lista_otra(l) : NULL;
        if (!c) continue;
        c->tipo = C_LISTA;
        copia(c->ficha, sizeof c->ficha, id + 1);
        nombre_lista(c, jd_s(q, "playlist.title"));
    }
    jd_libera(d);
    return l;
}
lista *lb_canciones_de(red *r, const cosa *q)
{
    char u[300];
    int k = 0;
    lista *l = lista_nueva();
    if (!l) return NULL;
    int radio = !strcmp(q->ficha, "radio");
    if (radio) snprintf(u, sizeof u, "explore/lb-radio?prompt=recs%%3A%s&mode=easy", yo());
    else snprintf(u, sizeof u, "playlist/%s", q->ficha);
    jd_doc *d = pide(r, u, &k, l->error, sizeof l->error);
    const jd *a = jd_de(jd_raiz(d), radio ? "payload.jspf.playlist.track" : "playlist.track");
    for (const jd *t = a ? a->hijo : NULL; t; t = t->sig) {
        const jd *e = jd_de(jd_de(t, "extension"), "");
        e = e ? e->hijo : NULL;         /* la clave de la extensión es una dirección con puntos: se toma la primera */
        cosa *c = lista_otra(l);
        if (!c) break;
        c->tipo = C_CANCION;
        copia(c->titulo, sizeof c->titulo, jd_s(t, "title"));
        copia(c->artista, sizeof c->artista, jd_s(t, "creator"));
        copia(c->disco, sizeof c->disco, jd_s(t, "album"));
        c->segs = (int)(jd_n(t, "duration") / 1000);
        portada(c, jd_de(e, "additional_metadata"));
    }
    jd_libera(d);
    if (!l->n && !l->error[0]) snprintf(l->error, sizeof l->error, _("Esta lista está vacía."));
    return l;
}

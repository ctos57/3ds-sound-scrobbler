#include "yt.h"
#include "idioma.h"
#include "jd.h"
#include "hilo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define YTM "https://music.youtube.com/youtubei/v1/"
#define CLAVE_YT "AIzaSyAO_FJ2SlqU8Q4STEHLGCilw_Y9_11qcW8"  /* pública: la de la web */
#define TOPE (4 * 1024 * 1024)
static void entre_comillas(char *o, size_t n, const char *s)
{
    size_t k = 0;
    for (; *s && k + 3 < n; s++) {
        if (*s == '"' || *s == '\\') o[k++] = '\\';
        o[k++] = (unsigned char)*s < 32 ? ' ' : *s;
    }
    o[k] = 0;
}
static jd_doc *pide(red *r, const char *url, const char *cuerpo, char *error, size_t n)
{
    int k = 0;
    char *t = red_pide(r, url, cuerpo, NULL, NULL, TOPE, NULL, &k);
    jd_doc *d = jd_lee(t);
    if (!d) { if (k && k != 200) snprintf(error, n, _("YouTube responde %d."), k); else snprintf(error, n, _("No se pudo hablar con YouTube. %s"), red_fallo(r)); }
    return d;
}
static jd_doc *musica(red *r, const char *que, const char *resto, char *error, size_t n)
{
    char u[128], *b = malloc(1200);
    if (!b) return NULL;
    snprintf(u, sizeof u, YTM "%s?prettyPrint=false", que);
    /* en inglés: en español YouTube traduce «feat.» por «con» dentro de los títulos */
    snprintf(b, 1200, "{\"context\":{\"client\":{\"clientName\":\"WEB_REMIX\",\"clientVersion\":\"1.20241127.01.00\",\"hl\":\"en\",\"gl\":\"ES\"}},%s}", resto);
    jd_doc *d = pide(r, u, b, error, n);
    free(b);
    return d;
}
static int a_segs(const char *s)        /* 3:48 o 1:02:03; otra cosa, 0 */
{
    int t = 0, v = 0, dos = 0;
    for (; *s; s++) {
        if (*s >= '0' && *s <= '9') v = v * 10 + *s - '0';
        else if (*s == ':') t = (t + v) * 60, v = 0, dos = 1;
        else return 0;
    }
    return dos ? t + v : 0;
}
static void une(char *o, size_t n, const jd *runs)
{
    char t[400];
    size_t k = 0;
    t[0] = 0;
    for (const jd *q = runs ? runs->hijo : NULL; q; q = q->sig) k += (size_t)snprintf(t + k, k < sizeof t ? sizeof t - k : 0, "%s", jd_s(q, "text")), k = k < sizeof t ? k : sizeof t - 1;
    copia(o, n, t);
}
static void foto_de(char *o, size_t n, const jd *j)
{
    const jd *t = jd_de(j, "thumbnail.musicThumbnailRenderer.thumbnail.thumbnails.0");
    copia(o, n, strlen(jd_s(t, "url")) < n ? jd_s(t, "url") : "");
}
#define COL "musicResponsiveListItemFlexColumnRenderer.text.runs"
typedef struct { lista *l; int tipo; } saca;

static int al_disco(const jd *b, void *u)   /* «Ir al álbum» del menú de la fila: el nombre del disco ya no lleva enlace */
{
    cosa *c = u;
    const char *id = jd_s(b, "browseId");
    if (strncmp(id, "MPRE", 4)) return 1;
    copia(c->ficha, sizeof c->ficha, id);
    return 0;
}
static int fila(const jd *f, void *u)   /* una fila de resultados o de disco */
{
    saca *s = u;
    if (s->l->n >= 100) return 0;
    cosa c;
    memset(&c, 0, sizeof c);
    c.tipo = (uint8_t)(s->tipo == YT_DISCOS ? C_DISCO : C_CANCION);
    une(c.titulo, sizeof c.titulo, jd_de(f, "flexColumns.0." COL));
    foto_de(c.foto, sizeof c.foto, f);
    const char *v = jd_s(f, "playlistItemData.videoId");
    if (strlen(v) == 11) strcpy(c.vid, v);
    const jd *runs = jd_de(f, "flexColumns.1." COL);
    char art[256] = "", trozo[256] = "", tipo[32] = "";
    int parte = 0;
    for (const jd *q = runs ? runs->hijo : NULL;; q = q->sig) {
        const char *t = q ? jd_s(q, "text") : " \xE2\x80\xA2 ";
        if (q && strstr(jd_s(q, "navigationEndpoint.browseEndpoint.browseId"), "MPRE") && s->tipo == YT_CANCIONES) {
            copia(c.disco, sizeof c.disco, t);
            copia(c.ficha, sizeof c.ficha, jd_s(q, "navigationEndpoint.browseEndpoint.browseId"));
        }
        if (strcmp(t, " \xE2\x80\xA2 ")) { size_t k = strlen(trozo); copia(trozo + k, sizeof trozo - k, t); }
        else {
            int an = atoi(trozo);
            if (!parte && (!strcmp(trozo, "Song") || !strcmp(trozo, "Video") || !strcmp(trozo, "Album") || !strcmp(trozo, "Single") || !strcmp(trozo, "EP"))) copia(tipo, sizeof tipo, trozo);
            else if (a_segs(trozo)) c.segs = a_segs(trozo);
            else if (strlen(trozo) == 4 && an > 1900 && an < 2100) c.anio = an;
            else if (!art[0]) copia(art, sizeof art, trozo);
            else if (s->tipo == YT_CANCIONES && !c.disco[0] && trozo[0]) copia(c.disco, sizeof c.disco, trozo);   /* artista • disco • duración */
            parte++;
            trozo[0] = 0;
        }
        if (!q) break;
    }
    copia(c.artista, sizeof c.artista, art);
    if (s->tipo == YT_DISCOS) {
        copia(c.ficha, sizeof c.ficha, jd_s(f, "navigationEndpoint.browseEndpoint.browseId"));
        copia(c.disco, sizeof c.disco, c.titulo);
        if (strncmp(c.ficha, "MPRE", 4)) return 1;
    } else {
        if (!c.vid[0]) return 1;
        if (!c.ficha[0]) jd_busca(jd_de(f, "menu"), "browseEndpoint", al_disco, &c);
        if (!c.ficha[0]) c.disco[0] = 0;    /* sin ficha no era un disco: los vídeos ponen ahí las visitas */
        c.pista = (int)strtol(jd_s(f, "index.runs.0.text"), NULL, 10);
        char d[16];
        une(d, sizeof d, jd_de(f, "fixedColumns.0.musicResponsiveListItemFixedColumnRenderer.text.runs"));
        if (a_segs(d)) c.segs = a_segs(d);
    }
    cosa *o = c.titulo[0] ? lista_otra(s->l) : NULL;
    if (o) *o = c;
    return 1;
}

lista *yt_busca(red *r, const char *que, int tipo, char *error, size_t n)
{
    char q[500], b[700];
    entre_comillas(q, sizeof q, que);
    snprintf(b, sizeof b, "\"query\":\"%s\",\"params\":\"%s\"", q, tipo == YT_DISCOS ? "EgWKAQIYAWoKEAkQBRAKEAMQBA==" : "EgWKAQIIAWoKEAkQBRAKEAMQBA==");
    jd_doc *d = musica(r, "search", b, error, n);
    if (!d) return NULL;
    saca s = {lista_nueva(), tipo};
    if (s.l) jd_busca(jd_raiz(d), "musicResponsiveListItemRenderer", fila, &s);
    jd_libera(d);
    return s.l;
}

static int primera(const jd *j, void *u) { *(const jd **)u = j; return 0; }

lista *yt_disco(red *r, const char *ficha, char *error, size_t n)
{
    char b[160];
    snprintf(b, sizeof b, "\"browseId\":\"%s\"", ficha);
    jd_doc *d = musica(r, "browse", b, error, n);
    if (!d) return NULL;
    const jd *h = NULL;
    char disco[160] = "", artista[128] = "", foto[240] = "", sub[128] = "";
    jd_busca(jd_raiz(d), "musicResponsiveHeaderRenderer", primera, &h);
    une(disco, sizeof disco, jd_de(h, "title.runs"));
    une(artista, sizeof artista, jd_de(h, "straplineTextOne.runs"));
    une(sub, sizeof sub, jd_de(h, "subtitle.runs"));
    foto_de(foto, sizeof foto, h);
    int anio = 0;
    for (const char *p = sub; *p; p++) if (p[0] >= '1' && p[0] <= '2' && strspn(p, "0123456789") == 4) { anio = atoi(p); break; }
    saca s = {lista_nueva(), YT_CANCIONES};
    if (s.l) jd_busca(jd_raiz(d), "musicResponsiveListItemRenderer", fila, &s);
    jd_libera(d);
    if (!s.l) return NULL;
    if (!disco[0] || !s.l->n) { snprintf(error, n, _("YouTube no da la ficha de ese disco.")); lista_libera(s.l); return NULL; }
    copia(s.l->titulo, sizeof s.l->titulo, disco);
    copia(s.l->sub, sizeof s.l->sub, artista);
    for (int i = 0; i < s.l->n; i++) {
        cosa *c = &s.l->c[i];
        copia(c->disco, sizeof c->disco, disco);
        copia(c->ficha, sizeof c->ficha, ficha);
        copia(c->foto, sizeof c->foto, foto);
        c->anio = anio;
        if (!c->pista) c->pista = i + 1;
        if (!c->artista[0]) copia(c->artista, sizeof c->artista, artista);
    }
    return s.l;
}

int yt_encuentra(red *r, cosa *c, char *error, size_t n)
{
    char q[300];
    snprintf(q, sizeof q, "%s %s", c->artista, c->titulo);
    lista *l = yt_busca(r, q, YT_CANCIONES, error, n);
    if (!l) return 0;
    int mejor = -1, nota = 0;
    for (int i = 0; i < l->n; i++) {
        cosa *x = &l->c[i];
        int t = parecidos(x->titulo, c->titulo), a = parecidos(x->artista, c->artista);
        if (!t || !a) continue;         /* mejor no bajarla que bajar otra */
        int p = t * 40 + a * 30 - i + (c->disco[0] ? parecidos(x->disco, c->disco) * 8 : 0);
        if (c->segs && x->segs) { int e = abs(c->segs - x->segs); p += e <= 4 ? 25 : e <= 20 ? 0 : -50; }
        if (p > nota) nota = p, mejor = i;
    }
    if (mejor >= 0) {
        int v = c->veces;
        int64_t w = c->cuando;
        *c = l->c[mejor];
        c->veces = v, c->cuando = w;
    } else snprintf(error, n, _("No está en YouTube Music, o no con ese nombre."));
    lista_libera(l);
    return mejor >= 0;
}

/* El identificador de visita, sin el que YouTube no da el audio: [0][2][0][0][13] */
static void visita(red *r, char *o, size_t n)
{
    char *t = red_pide(r, "https://www.youtube.com/sw.js_data", NULL, NULL, NULL, 200000, NULL, NULL);
    const char *p = t && !strncmp(t, ")]}'", 4) ? strchr(t, '\n') : t;
    jd_doc *d = p ? jd_lee(strdup(p)) : NULL;
    copia(o, n, jd_s(jd_raiz(d), "0.2.0.0.13"));
    jd_libera(d);
    free(t);
}
int yt_audio(red *r, const char *vid, char *url, size_t n, long *bytes, int *segs, char *error, size_t ne)
{
#ifdef PRUEBA                           /* YouTube no sirve audio a Azahar (tampoco a FourthTube): la dirección se saca en el PC */
    FILE *g = fopen("sdmc:/audio.txt", "r");
    if (g) { char f[32]; snprintf(f, sizeof f, "%%%ds %%ld %%d", (int)n - 1); int k = fscanf(g, f, url, bytes, segs); fclose(g); return k == 3; }
#endif
    /* 0 y 1, como FourthTube, que en la consola sí reproduce; 2, la de antes */
    static const char *const suya = "{\"videoId\": \"%s\", \"context\": {\"client\": {\"hl\": \"es\",\"gl\": \"ES\",\"clientName\": \"VISIONOS\",\"clientVersion\": \"0.1\",\"deviceMake\": \"Apple\","
        "\"deviceModel\": \"iPhone16,2\",\"osName\": \"iPhone\",\"userAgent\": \"com.google.ios.youtube/20.10.4 (iPhone16,2; U; CPU iOS 18_3_2 like Mac OS X;)\\\"\",\"osVersion\": \"2.2.22N842\", "
        "\"visitorData\": \"%s\"}}, \"playbackContext\": {\"contentPlaybackContext\": {\"signatureTimestamp\": \"0\"}}}";
    char *b = malloc(4000), v[1500], dice[4] = "---";
    int bien = 0;
    if (!b) return 0;
    for (int vez = 0; vez < 3 && !bien; vez++) {
        visita(r, v, sizeof v);
        if (vez == 2) snprintf(b, 4000, "{\"context\":{\"client\":{\"clientName\":\"VISIONOS\",\"clientVersion\":\"0.1\",\"deviceMake\":\"Apple\",\"deviceModel\":\"RealityDevice14,1\","
            "\"osName\":\"visionOS\",\"osVersion\":\"1.3.21O771\",\"hl\":\"en\",\"gl\":\"ES\",\"visitorData\":\"%s\"}},\"videoId\":\"%s\",\"contentCheckOk\":true,\"racyCheckOk\":true}", v, vid);
        else snprintf(b, 4000, suya, vid, v);
        int k = 0;
        jd_doc *d = jd_lee(red_pide(r, vez == 2 ? "https://www.youtube.com/youtubei/v1/player?prettyPrint=false" : "https://m.youtube.com/youtubei/v1/player?key=" CLAVE_YT "&prettyPrint=false", b, NULL, NULL, TOPE, NULL, &k));
        const jd *j = jd_raiz(d);
        const char *por = jd_s(j, "playabilityStatus.reason");
        dice[vez] = !v[0] ? 'V' : !d ? (k == 400 ? '4' : k ? 'H' : 'C') : strstr(por, "bot") ? 'R' : strstr(por, "unavailable") || strstr(por, "disponible") ? 'N' : 'X';
#ifdef PRUEBA
        FILE *w = fopen("sdmc:/ensayo.txt", "a");
        if (w) fprintf(w, "vez %d visita %d http %d: %s %s\n", vez, (int)strlen(v), k, jd_s(j, "playabilityStatus.status"), por), fclose(w);
#endif
        if (!d) { if (k) snprintf(error, ne, _("YouTube responde %d (YT-%s)."), k, dice); else snprintf(error, ne, _("No se pudo hablar con YouTube (YT-%s)."), dice); if (red_fallo(r)[0]) break; continue; }
        *segs = (int)strtol(jd_s(j, "videoDetails.lengthSeconds"), NULL, 10);
        const jd *fs = jd_de(j, "streamingData.adaptiveFormats");
        for (const jd *f = fs ? fs->hijo : NULL; f; f = f->sig) if (jd_n(f, "itag") == 140 && jd_s(f, "url")[0] && strlen(jd_s(f, "url")) < n) {
            strcpy(url, jd_s(f, "url"));
            *bytes = strtol(jd_s(f, "contentLength"), NULL, 10);
            bien = *bytes > 0;
            break;
        }
        if (!bien) snprintf(error, ne, dice[vez] == 'R' ? _("YouTube no la da ahora mismo. Prueba más tarde (YT-%s).") : dice[vez] == 'N' ? _("YouTube ya no tiene esta canción (YT-%s).") : fs ? _("Esta canción no está en AAC (YT-%s).") : _("YouTube no da el audio (YT-%s)."), dice);
        jd_libera(d);
        if (dice[vez] == 'N') break;
    }
    free(b);
    return bien;
}

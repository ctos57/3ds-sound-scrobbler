#include "m4a.h"
#include "idioma.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define POR_TROZO 22                    /* medio segundo de música por trozo, como iTunes */
typedef struct { uint8_t *b; size_t n, cabe; int mal; } sal;
static void pon(sal *s, const void *p, size_t n)
{
    if (s->n + n > s->cabe) {
        size_t c = (s->n + n) * 2 + 256;
        uint8_t *q = realloc(s->b, c);
        if (!q) { s->mal = 1; return; }
        s->b = q, s->cabe = c;
    }
    if (p) memcpy(s->b + s->n, p, n); else memset(s->b + s->n, 0, n);
    s->n += n;
}
static void p32(sal *s, uint32_t v) { uint8_t b[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v}; pon(s, b, 4); }
static void p16(sal *s, unsigned v) { uint8_t b[2] = {(uint8_t)(v >> 8), (uint8_t)v}; pon(s, b, 2); }
static size_t abre(sal *s, const char *t) { size_t a = s->n; p32(s, 0); pon(s, t, 4); return a; }
static void e32(uint8_t *b, uint32_t v) { b[0] = (uint8_t)(v >> 24), b[1] = (uint8_t)(v >> 16), b[2] = (uint8_t)(v >> 8), b[3] = (uint8_t)v; }
static void cierra(sal *s, size_t a) { if (!s->mal) e32(s->b + a, (uint32_t)(s->n - a)); }
static uint32_t l32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* La caja t dentro de [p, f); deja su contenido en *a y *b. */
static int caja(const uint8_t *p, const uint8_t *f, const char *t, const uint8_t **a, const uint8_t **b)
{
    while (f - p >= 8) {
        uint32_t n = l32(p);
        if (n < 8 || n > (size_t)(f - p)) return 0;
        if (!memcmp(p + 4, t, 4)) { *a = p + 8, *b = p + n; return 1; }
        p += n;
    }
    return 0;
}
static const uint8_t matriz[36] = {0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x40, 0, 0, 0};

static void texto(sal *s, const char *clave, const char *v)
{
    if (!v[0]) return;
    size_t a = abre(s, clave), b = abre(s, "data");
    p32(s, 1), p32(s, 0), pon(s, v, strlen(v));
    cierra(s, b), cierra(s, a);
}

int m4a_rehace(const uint8_t *d, size_t n, const cosa *c, m4a *o, char *error, size_t ne)
{
    const uint8_t *f = d + n, *a, *b, *x, *y, *stsd = NULL, *stsd_f = NULL;
    uint32_t *tam = NULL, nm = 0, cabe = 0, por = 1024, escala = 44100, def_dur = 0, def_tam = 0;
    size_t total = 0;
    int bien = 0;
    memset(o, 0, sizeof *o);
    snprintf(error, ne, _("El audio ha llegado mal."));
    if (!caja(d, f, "moov", &a, &b)) return 0;
    if (caja(a, b, "mvex", &x, &y) && caja(x, y, "trex", &x, &y) && y - x >= 24) def_dur = l32(x + 12), def_tam = l32(x + 16);
    if (!caja(a, b, "trak", &a, &b) || !caja(a, b, "mdia", &a, &b)) return 0;
    if (caja(a, b, "mdhd", &x, &y) && y - x >= 24) escala = l32(x + (x[0] ? 20 : 12));
    if (!caja(a, b, "minf", &a, &b) || !caja(a, b, "stbl", &a, &b) || !caja(a, b, "stsd", &stsd, &stsd_f)) return 0;
    if (!escala || !def_dur) def_dur = 1024;

    for (const uint8_t *p = d; f - p >= 8;) {
        uint32_t t = l32(p);
        if (t < 8 || t > (size_t)(f - p)) goto fin;     /* cortado: no se guarda media canción */
        if (!memcmp(p + 4, "moof", 4) && caja(p + 8, p + t, "traf", &a, &b)) {
            uint32_t dur = def_dur, tm = def_tam;
            if (!caja(a, b, "tfhd", &x, &y) || y - x < 8) goto fin;
            uint32_t fl = l32(x) & 0xFFFFFF;
            const uint8_t *q = x + 8;
            if (fl & 1) goto fin;       /* dirección absoluta: YouTube no la usa */
            if (fl & 2) q += 4;
            if (fl & 8) { if (y - q < 4) goto fin; dur = l32(q), q += 4; }
            if (fl & 16) { if (y - q < 4) goto fin; tm = l32(q); }
            for (const uint8_t *r = a; caja(r, b, "trun", &x, &y); r = y) {
                if (y - x < 8) goto fin;
                fl = l32(x) & 0xFFFFFF;
                uint32_t k = l32(x + 4), paso = 4 * (!!(fl & 0x100) + !!(fl & 0x200) + !!(fl & 0x400) + !!(fl & 0x800));
                q = x + 8;
                if (!(fl & 1) || y - q < 4) goto fin;
                int32_t donde = (int32_t)l32(q);
                q += 4;
                if (fl & 4) q += 4;
                if (y < q || k > 1000000 || (size_t)(y - q) < (size_t)k * paso || donde < 0) goto fin;
                if (nm + k > cabe) {
                    uint32_t *g = realloc(tam, (cabe = (nm + k) * 2) * sizeof *g);
                    if (!g) goto fin;
                    tam = g;
                }
                size_t de = (size_t)(p - d) + (size_t)donde, suma = 0;
                for (uint32_t i = 0; i < k; i++, q += paso) {
                    const uint8_t *w = q;
                    if (fl & 0x100) dur = l32(w), w += 4;
                    if (fl & 0x200) tm = l32(w);
                    if (!nm && !i) por = dur;
                    if (tm > 65536) goto fin;
                    tam[nm + i] = tm, suma += tm;
                }
                if (de > n || suma > n - de) goto fin;
                tramo *g = realloc(o->tr, (size_t)(o->n_tr + 1) * sizeof *g);
                if (!g) goto fin;
                o->tr = g, g[o->n_tr++] = (tramo){de, suma};
                nm += k, total += suma;
            }
        }
        p += t;
    }
    if (!nm || !por) goto fin;
    uint32_t largo = nm * por;
    o->segs = (int)(largo / escala);
    sal s = {0};
    size_t moov, trak, mdia, minf, stbl, k, k2, co;
    k = abre(&s, "ftyp"); pon(&s, "M4A \0\0\0\0M4A mp42isom\0\0\0\0", 24); cierra(&s, k);
    moov = abre(&s, "moov");
    k = abre(&s, "mvhd"); p32(&s, 0), p32(&s, 0), p32(&s, 0), p32(&s, escala), p32(&s, largo), p32(&s, 0x10000), p16(&s, 0x100), pon(&s, NULL, 10), pon(&s, matriz, 36), pon(&s, NULL, 24), p32(&s, 2); cierra(&s, k);
    trak = abre(&s, "trak");
    k = abre(&s, "tkhd"); p32(&s, 7), p32(&s, 0), p32(&s, 0), p32(&s, 1), p32(&s, 0), p32(&s, largo), pon(&s, NULL, 8), p32(&s, 0), p16(&s, 0x100), p16(&s, 0), pon(&s, matriz, 36), pon(&s, NULL, 8); cierra(&s, k);
    mdia = abre(&s, "mdia");
    k = abre(&s, "mdhd"); p32(&s, 0), p32(&s, 0), p32(&s, 0), p32(&s, escala), p32(&s, largo), p16(&s, 0x55C4), p16(&s, 0); cierra(&s, k);
    k = abre(&s, "hdlr"); p32(&s, 0), p32(&s, 0), pon(&s, "soun", 4), pon(&s, NULL, 13); cierra(&s, k);
    minf = abre(&s, "minf");
    k = abre(&s, "smhd"); pon(&s, NULL, 8); cierra(&s, k);
    k = abre(&s, "dinf"); k2 = abre(&s, "dref"); p32(&s, 0), p32(&s, 1); { size_t u = abre(&s, "url "); p32(&s, 1); cierra(&s, u); } cierra(&s, k2), cierra(&s, k);
    stbl = abre(&s, "stbl");
    k = abre(&s, "stsd"), k2 = s.n; pon(&s, stsd, (size_t)(stsd_f - stsd)); cierra(&s, k);
    if (!s.mal) for (size_t i = k2; i + 40 < s.n; i++) if (!memcmp(s.b + i, "esds", 4)) {       /* la velocidad, que YouTube deja a cero */
        uint8_t *e = s.b + i + 8, *ef = s.b + s.n;
        uint32_t bps = (uint32_t)((uint64_t)total * 8 * escala / largo);
        while (e + 14 < ef && !(e[0] == 4 && e[2] == 0x40)) e++;
        if (e + 14 < ef) e32(e + 7, bps), e32(e + 11, bps);
        break;
    }
    uint32_t trozos = (nm + POR_TROZO - 1) / POR_TROZO, resto = nm % POR_TROZO;
    k = abre(&s, "stts"); p32(&s, 0), p32(&s, 1), p32(&s, nm), p32(&s, por); cierra(&s, k);
    k = abre(&s, "stsc"); p32(&s, 0);
    if (!resto || trozos == 1) p32(&s, 1), p32(&s, 1), p32(&s, trozos == 1 ? nm : POR_TROZO), p32(&s, 1);
    else p32(&s, 2), p32(&s, 1), p32(&s, POR_TROZO), p32(&s, 1), p32(&s, trozos), p32(&s, resto), p32(&s, 1);
    cierra(&s, k);
    k = abre(&s, "stsz"); p32(&s, 0), p32(&s, 0), p32(&s, nm); for (uint32_t i = 0; i < nm; i++) p32(&s, tam[i]); cierra(&s, k);
    k = abre(&s, "stco"); p32(&s, 0), p32(&s, trozos), co = s.n, pon(&s, NULL, trozos * 4u); cierra(&s, k);
    cierra(&s, stbl), cierra(&s, minf), cierra(&s, mdia), cierra(&s, trak);
    {
        size_t udta = abre(&s, "udta"), meta = abre(&s, "meta"), ilst;
        p32(&s, 0);
        k = abre(&s, "hdlr"); p32(&s, 0), p32(&s, 0), pon(&s, "mdirappl", 8), pon(&s, NULL, 9); cierra(&s, k);
        ilst = abre(&s, "ilst");
        texto(&s, "\251nam", c->titulo), texto(&s, "\251ART", c->artista), texto(&s, "\251alb", c->disco);
        if (c->anio) { char t[8]; snprintf(t, sizeof t, "%04d", c->anio % 10000); texto(&s, "\251day", t); }
        if (c->pista > 0) { k = abre(&s, "trkn"), k2 = abre(&s, "data"); p32(&s, 0), p32(&s, 0), p16(&s, 0), p16(&s, (unsigned)c->pista), p32(&s, 0); cierra(&s, k2), cierra(&s, k); }
        cierra(&s, ilst), cierra(&s, meta), cierra(&s, udta);
    }
    cierra(&s, moov);
    p32(&s, (uint32_t)(total + 8)), pon(&s, "mdat", 4);
    if (!s.mal) {
        size_t donde = s.n;
        for (uint32_t i = 0; i < nm; i++) { if (i % POR_TROZO == 0) e32(s.b + co + i / POR_TROZO * 4, (uint32_t)donde); donde += tam[i]; }
        o->cabecera = s.b, o->n_cabecera = s.n, o->audio = total;
        bien = 1;
    } else free(s.b), snprintf(error, ne, _("No queda memoria."));
fin:
    free(tam);
    if (!bien) m4a_libera(o);
    return bien;
}
void m4a_libera(m4a *o) { free(o->cabecera), free(o->tr); memset(o, 0, sizeof *o); }

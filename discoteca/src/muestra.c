#include "muestra.h"
#include "audio.h"
#include "cosas.h"
#include "hilo.h"
#include "jd.h"
#include "red.h"
#include <stdio.h>
#include <string.h>
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#include "minimp3.h"
#define CAMPO 160
#define CANAL 7                         /* del 0 al 6 son del kit */
#define TROZO 32                        /* cuadros de MP3 por búfer: 0,8 s a 44100 Hz */
#define SEGS 31
static hilo h;
static cerrojo c;
static volatile int corre, sigue, pide, estado;
static char q_art[CAMPO], q_tit[CAMPO];

static void en_url(char *o, size_t n, const char *s)
{
    size_t k = 0;
    for (; *s && k + 4 < n; s++) {
        unsigned char x = (unsigned char)*s;
        if ((x | 32) >= 'a' && (x | 32) <= 'z') o[k++] = (char)x;
        else if (x >= '0' && x <= '9') o[k++] = (char)x;
        else k += (size_t)snprintf(o + k, n - k, "%%%02X", x);
    }
    o[k] = 0;
}
static int busca(red *r, const char *a, const char *t, char *url, size_t n)
{
    char q[CAMPO * 2 + 40], e[1200], u[1400];
    int nota = 0;
    for (int v = 0; v < 2 && !nota && sigue; v++) {
        if (!v) snprintf(q, sizeof q, "artist:\"%s\" track:\"%s\"", a, t); else snprintf(q, sizeof q, "%s %s", a, t);
        en_url(e, sizeof e, q);
        snprintf(u, sizeof u, "https://api.deezer.com/search?limit=10&q=%s", e);
        int k = 0;
        jd_doc *d = jd_lee(red_pide(r, u, NULL, NULL, NULL, 400000, NULL, &k));
        const jd *l = jd_de(jd_raiz(d), "data");
        for (const jd *j = l ? l->hijo : NULL; j; j = j->sig) {
            const char *p = jd_s(j, "preview");
            int x = parecidos(jd_s(j, "title"), t), y = parecidos(jd_s(j, "artist.name"), a), s = x * 10 + y;
            if (x && y && p[0] && strlen(p) < n && s > nota) nota = s, copia(url, n, p);
        }
        jd_libera(d);
    }
    return nota;
}
static void suena(const uint8_t *m, size_t n)
{
    static mp3dec_t dec;
    static ndspWaveBuf b[64];
    size_t cabe = (size_t)SEGS * 48000 * 2, puesto = 0, ini = 0;
    int nb = 0, cuadros = 0, hz = 0, can = 0;
    int16_t *pcm = linearAlloc(cabe * 2);
    if (!pcm) { estado = MU_NO; return; }
    memset(b, 0, sizeof b);
    mp3dec_init(&dec);
    while (sigue) {
        mp3dec_frame_info_t f;
        int k = puesto + MINIMP3_MAX_SAMPLES_PER_FRAME <= cabe ? mp3dec_decode_frame(&dec, m, (int)n, pcm + puesto, &f) : 0;
        int fin = puesto + MINIMP3_MAX_SAMPLES_PER_FRAME > cabe || !f.frame_bytes;
        if (!fin) m += f.frame_bytes, n -= (size_t)f.frame_bytes;
        if (k && !hz) {
            float mix[12] = {.8f, .8f};
            hz = f.hz, can = f.channels;
            ndspChnReset(CANAL);
            ndspChnSetFormat(CANAL, can == 2 ? NDSP_FORMAT_STEREO_PCM16 : NDSP_FORMAT_MONO_PCM16);
            ndspChnSetInterp(CANAL, NDSP_INTERP_POLYPHASE);
            ndspChnSetRate(CANAL, (float)hz);
            ndspChnSetMix(CANAL, mix);
        }
        if (k) puesto += (size_t)k * (size_t)can, cuadros++;
        if (puesto > ini && nb < 64 && (cuadros == TROZO || fin)) {
            b[nb].data_pcm16 = pcm + ini;
            b[nb].nsamples = (u32)((puesto - ini) / (size_t)can);
            DSP_FlushDataCache(pcm + ini, (u32)((puesto - ini) * 2));
            ndspChnWaveBufAdd(CANAL, &b[nb++]);
            ini = puesto, cuadros = 0, estado = MU_SUENA;
        }
        if (fin) break;
    }
    if (!nb && sigue) estado = MU_NO;
    while (sigue && nb && b[nb - 1].status != NDSP_WBUF_DONE) duerme_ms(30);
    for (int i = 9; i >= 0 && nb && !sigue; i--) { float mix[12] = {.08f * i, .08f * i}; ndspChnSetMix(CANAL, mix); duerme_ms(12); }
    ndspChnWaveBufClear(CANAL);
    duerme_ms(20);                      /* que el DSP suelte la memoria */
    linearFree(pcm);
    if (estado == MU_SUENA) estado = MU_NADA;
}
static void trabaja(void *nada)
{
    (void)nada;
    red *r = red_nueva(&sigue);
    while (r && corre) {
        char a[CAMPO], t[CAMPO], u[600];
        echa(&c);
        int hay = pide;
        if (hay) pide = 0, sigue = corre, copia(a, sizeof a, q_art), copia(t, sizeof t, q_tit);
        quita(&c);
        if (!hay) { duerme_ms(30); continue; }
        size_t n = 0;
        int k = 0;
        char *m = busca(r, a, t, u, sizeof u) ? red_pide(r, u, NULL, NULL, NULL, 2 << 20, &n, &k) : NULL;
        if (m && sigue) suena((const uint8_t *)m, n);
        else if (sigue) estado = MU_NO;
        free(m);
    }
    red_libera(r);
}
void muestra_inicia(void) { cerrojo_inicia(&c); corre = 1; if (!hilo_abre(&h, trabaja, NULL, 96 * 1024, 2, -2)) corre = 0; }
void muestra_termina(void) { corre = sigue = 0; hilo_cierra(&h); }
void muestra_pon(const char *a, const char *t)
{
    if (!corre || !audio_ready()) { estado = MU_NO; return; }
    echa(&c);
    copia(q_art, sizeof q_art, a), copia(q_tit, sizeof q_tit, t);
    sigue = 0, pide = 1, estado = MU_BUSCA;
    quita(&c);
}
void muestra_para(void) { echa(&c); pide = 0, sigue = 0, estado = MU_NADA; quita(&c); }
int muestra_estado(void) { return estado; }

#include "portadas.h"
#include "cosas.h"
#include "hilo.h"
#include "red.h"
#include <stdio.h>
#include <string.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wshadow"
#include "stb_image.h"
#pragma GCC diagnostic pop
#define HUECOS 72
#define G 128
typedef struct { uint32_t clave, visto; int estado; char url[240]; uint8_t px[48 * 48 * 2]; } hueco;    /* 0 libre, 1 pedida, 2 lista, 3 no hay */
static hueco *hu;
static uint32_t reloj;
static uint8_t *gr[2];                  /* se dibuja una mientras se hace la otra */
static char g_url[240];
static uint32_t g_pide, g_hecha;
static volatile int g_cual, g_vez, g_bien;
static cerrojo c;
static volatile int corre;
static hilo h;

static uint32_t clave(const char *s) { uint32_t k = 2166136261u; for (; *s; s++) k = (k ^ (uint8_t)*s) * 16777619u; return k ? k : 1; }
static unsigned z(unsigned x, unsigned y) { return (x & 1) | (y & 1) << 1 | (x & 2) << 1 | (y & 2) << 2 | (x & 4) << 2 | (y & 4) << 3; }
static void encoge(uint8_t *o, int t, const uint8_t *d, int w, int a)   /* el cuadrado del centro, a t x t */
{
    int l = w < a ? w : a, ox = (w - l) / 2, oy = (a - l) / 2;
    for (int y = 0; y < t; y++) for (int x = 0; x < t; x++) {
        int x0 = x * l / t, x1 = (x + 1) * l / t, y0 = y * l / t, y1 = (y + 1) * l / t;
        unsigned s[3] = {0}, n = 0;
        if (x1 <= x0) x1 = x0 + 1;
        if (y1 <= y0) y1 = y0 + 1;
        for (int b = y0; b < y1; b++) for (int e = x0; e < x1; e++, n++) for (int k = 0; k < 3; k++) s[k] += d[((b + oy) * w + e + ox) * 3 + k];
        unsigned v = (s[0] / n >> 3) << 11 | (s[1] / n >> 2) << 5 | s[2] / n >> 3, i = (unsigned)((y >> 3) * (t >> 3) + (x >> 3)) * 64 + z(x & 7, y & 7);
        o[i * 2] = (uint8_t)v, o[i * 2 + 1] = (uint8_t)(v >> 8);
    }
}
static uint8_t *trae(red *r, const char *url, int lado, int *w, int *a)
{
    char u[300];
    const char *p = strstr(url, "=w");
    if (p && strstr(url, "googleusercontent")) snprintf(u, sizeof u, "%.*s=w%d-h%d-l90-rj", (int)(p - url), url, lado, lado);
    else copia(u, sizeof u, url);
    size_t n = 0;
    int q;
    char *t = red_pide(r, u, NULL, NULL, NULL, 400 * 1024, &n, &q);
    uint8_t *d = NULL;
    if (t && stbi_info_from_memory((uint8_t *)t, (int)n, w, a, &q) && *w <= 1200 && *a <= 1200) d = stbi_load_from_memory((uint8_t *)t, (int)n, w, a, &q, 3);
    free(t);
    return d;
}
static void trabaja(void *u)
{
    (void)u;
    red *r = red_nueva(&corre);
    while (r && corre) {
        char url[240] = "";
        int k = -1, w, a, grande = 0;
        echa(&c);
        if (g_pide && g_pide != g_hecha) copia(url, sizeof url, g_url), grande = 1;
        else {
            uint32_t m = 0;
            for (int i = 0; i < HUECOS; i++) if (hu[i].estado == 1 && hu[i].visto >= m) m = hu[i].visto, k = i;
            if (k >= 0) copia(url, sizeof url, hu[k].url);
        }
        quita(&c);
        if (!url[0]) { duerme_ms(60); continue; }
        uint32_t q = clave(url);
        uint8_t *d = trae(r, url, grande ? G : 48, &w, &a);
        if (!corre) { stbi_image_free(d); break; }
        if (grande) {
            int o = !g_cual;
            if (d) encoge(gr[o], G, d, w, a);
            echa(&c);
            g_hecha = q, g_bien = d != NULL;
            if (d) g_cual = o, g_vez++;
            quita(&c);
        } else {
            static uint8_t px[48 * 48 * 2];
            if (d) encoge(px, 48, d, w, a);
            echa(&c);
            if (hu[k].clave == q) { if (d) memcpy(hu[k].px, px, sizeof px); hu[k].estado = d ? 2 : 3; }
            quita(&c);
        }
        stbi_image_free(d);
    }
    red_libera(r);
}
void portadas_inicia(void)
{
    cerrojo_inicia(&c);
    hu = calloc(HUECOS, sizeof *hu);
    gr[0] = calloc(1, G * G * 2), gr[1] = calloc(1, G * G * 2);
    corre = hu && gr[0] && gr[1];
    if (corre && !hilo_abre(&h, trabaja, NULL, 64 * 1024, 6, 2)) corre = 0;
}
void portadas_termina(void) { corre = 0; hilo_cierra(&h); free(hu), free(gr[0]), free(gr[1]); hu = NULL; }
const uint8_t *portada_de(const char *url)
{
    const uint8_t *r = NULL;
    if (!corre || !url[0]) return NULL;
    uint32_t q = clave(url);
    int viejo = 0;
    echa(&c);
    reloj++;
    int i = 0;
    for (; i < HUECOS; i++) {
        if (hu[i].clave == q) break;
        if (hu[i].visto < hu[viejo].visto) viejo = i;
    }
    if (i == HUECOS) { i = viejo; hu[i].clave = q, hu[i].estado = 1; copia(hu[i].url, sizeof hu[i].url, url); }
    hu[i].visto = reloj;
    if (hu[i].estado == 2) r = hu[i].px;        /* solo se cambia cuando es la más vieja de 72: nunca estando a la vista */
    quita(&c);
    return r;
}
const uint8_t *portada_grande(const char *url, int *vez)
{
    const uint8_t *r = NULL;
    if (!corre || !url[0]) return NULL;
    uint32_t q = clave(url);
    echa(&c);
    if (g_pide != q) g_pide = q, copia(g_url, sizeof g_url, url);
    if (g_hecha == q && g_bien) r = gr[g_cual], *vez = g_vez;
    quita(&c);
    return r;
}

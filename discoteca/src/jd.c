#include "jd.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define BLOQUE 1000
#define HONDO 90
typedef struct bloque { struct bloque *sig; int n; jd j[BLOQUE]; } bloque;
struct jd_doc { char *t, *p; bloque *b; jd *r; int mal; };

static jd *nuevo(jd_doc *d)
{
    if (!d->b || d->b->n == BLOQUE) {
        bloque *b = malloc(sizeof *b);
        if (!b) { d->mal = 1; return NULL; }
        b->sig = d->b, b->n = 0, d->b = b;
    }
    jd *j = &d->b->j[d->b->n++];
    memset(j, 0, sizeof *j);
    return j;
}
static void blanco(jd_doc *d) { while (*d->p && (unsigned char)*d->p <= ' ') d->p++; }
static unsigned hex4(const char *p)
{
    unsigned v = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i];
        int h = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
        if (h < 0) return 0xFFFFFFFF;
        v = v << 4 | (unsigned)h;
    }
    return v;
}
static char *texto(jd_doc *d)           /* p en la comilla; el resultado nunca es más largo que lo leído */
{
    char *o = ++d->p, *w = o, *p = o;
    while (*p && *p != '"') {
        if (*p != '\\') { *w++ = *p++; continue; }
        char c = *++p;
        if (!c) break;
        p++;
        if (c == 'u') {
            unsigned v = hex4(p);
            if (v == 0xFFFFFFFF) { d->mal = 1; return o; }
            p += 4;
            if (v >= 0xD800 && v < 0xDC00 && p[0] == '\\' && p[1] == 'u') {
                unsigned b = hex4(p + 2);
                if (b >= 0xDC00 && b < 0xE000) v = 0x10000 + ((v - 0xD800) << 10) + (b - 0xDC00), p += 6;
            }
            if (v >= 0xD800 && v < 0xE000) v = '?';
            if (v < 32) v = ' ';
            if (v < 0x80) *w++ = (char)v;
            else if (v < 0x800) *w++ = (char)(0xC0 | v >> 6), *w++ = (char)(0x80 | (v & 63));
            else if (v < 0x10000) *w++ = (char)(0xE0 | v >> 12), *w++ = (char)(0x80 | (v >> 6 & 63)), *w++ = (char)(0x80 | (v & 63));
            else *w++ = (char)(0xF0 | v >> 18), *w++ = (char)(0x80 | (v >> 12 & 63)), *w++ = (char)(0x80 | (v >> 6 & 63)), *w++ = (char)(0x80 | (v & 63));
        } else *w++ = c == 'n' || c == 'r' || c == 't' || c == 'b' || c == 'f' ? ' ' : c;
    }
    if (*p != '"') { d->mal = 1; d->p = p; return o; }
    d->p = p + 1;
    *w = 0;
    return o;
}
static jd *valor(jd_doc *d, int hondo)
{
    blanco(d);
    jd *j = nuevo(d);
    if (!j || hondo > HONDO) { d->mal = 1; return NULL; }
    char c = *d->p;
    if (c == '"') { j->tipo = '"'; j->s = texto(d); return j; }
    if (c == '{' || c == '[') {
        char fin = c == '{' ? '}' : ']';
        jd **cola = &j->hijo;
        j->tipo = c;
        d->p++;
        blanco(d);
        if (*d->p == fin) { d->p++; return j; }
        while (!d->mal) {
            const char *k = NULL;
            if (c == '{') {
                blanco(d);
                if (*d->p != '"') break;
                k = texto(d);
                blanco(d);
                if (*d->p++ != ':') break;
            }
            jd *h = valor(d, hondo + 1);
            if (!h) break;
            h->clave = k;
            *cola = h, cola = &h->sig;
            blanco(d);
            if (*d->p == fin) { d->p++; return j; }
            if (*d->p++ != ',') break;
        }
        d->mal = 1;
        return NULL;
    }
    char *o = d->p;
    while (*d->p && !strchr(",]} \t\r\n", *d->p)) d->p++;
    if (d->p == o) { d->mal = 1; return NULL; }
    /* no se puede cerrar aquí con un cero (taparía la coma): los números se leen con strtoll, que para solo */
    j->s = o;
    return j;
}
jd_doc *jd_lee(char *t)
{
    jd_doc *d = t ? calloc(1, sizeof *d) : NULL;
    if (!d) { free(t); return NULL; }
    d->t = d->p = t;
    d->r = valor(d, 0);
    if (d->mal || !d->r) { jd_libera(d); return NULL; }
    return d;
}
void jd_libera(jd_doc *d)
{
    if (!d) return;
    while (d->b) { bloque *b = d->b->sig; free(d->b); d->b = b; }
    free(d->t);
    free(d);
}
const jd *jd_raiz(const jd_doc *d) { return d ? d->r : NULL; }
const jd *jd_de(const jd *j, const char *r)
{
    while (j && r && *r) {
        size_t n = strcspn(r, ".");
        const jd *h = j->hijo;
        if (j->tipo == '[') { for (int i = atoi(r); h && i > 0; i--) h = h->sig; }
        else while (h && (!h->clave || strncmp(h->clave, r, n) || h->clave[n])) h = h->sig;
        j = h;
        r += n;
        if (*r) r++;
    }
    return j;
}
const char *jd_s(const jd *j, const char *r) { j = jd_de(j, r); return j && j->tipo == '"' ? j->s : ""; }
long long jd_n(const jd *j, const char *r) { j = jd_de(j, r); return j && j->s ? strtoll(j->s, NULL, 10) : 0; }
int jd_busca(const jd *j, const char *k, int (*f)(const jd *, void *), void *u)
{
    if (!j) return 1;
    for (const jd *h = j->hijo; h; h = h->sig) {
        if (h->clave && !strcmp(h->clave, k)) { if (!f(h, u)) return 0; }
        else if (h->hijo && !jd_busca(h, k, f, u)) return 0;
    }
    return 1;
}

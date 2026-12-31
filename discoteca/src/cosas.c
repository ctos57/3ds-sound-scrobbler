#include "cosas.h"
#include <stdlib.h>
#include <string.h>
lista *lista_nueva(void) { return calloc(1, sizeof(lista)); }
cosa *lista_otra(lista *l)
{
    if (l->n == l->cabe) {
        int c = l->cabe ? l->cabe * 2 : 32;
        cosa *q = realloc(l->c, (size_t)c * sizeof *q);
        if (!q) return NULL;
        l->c = q, l->cabe = c;
    }
    return memset(&l->c[l->n++], 0, sizeof(cosa));
}
void lista_libera(lista *l) { if (l) free(l->c), free(l); }
void copia(char *o, size_t n, const char *s)
{
    size_t k = strlen(s);
    if (k >= n) { k = n - 1; while (k && ((unsigned char)s[k] & 0xC0) == 0x80) k--; }
    memmove(o, s, k);
    o[k] = 0;
}
static unsigned uno(const unsigned char **p)
{
    const unsigned char *s = *p;
    unsigned c = *s++;
    int k = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    if (k) c &= 0x3Fu >> k;
    while (k-- && (*s & 0xC0) == 0x80) c = c << 6 | (*s++ & 63);
    *p = s;
    return c;
}
/* un paréntesis que no distingue la canción: (feat. …), (Remastered 2011); no (Live) ni (… Remix) */
static int sobra(const unsigned char *p)
{
    static const char *const q[] = {"feat", "ft.", "with ", "con ", "remaster"};
    char t[80];
    size_t k = 0;
    while (*p && *p != ')' && *p != ']' && k + 1 < sizeof t) t[k++] = (char)(*p >= 'A' && *p <= 'Z' ? *p | 32 : *p), p++;
    t[k] = 0;
    for (int i = 0; i < 4; i++) if (!strncmp(t, q[i], strlen(q[i]))) return 1;
    return strstr(t, q[4]) != NULL;
}
void norma(char *o, size_t n, const char *s, int sp)
{
    /* U+00C0 a U+017F sin tilde; '.' lo que no se toca */
    static const char l1[] = "aaaaaaaceeeeiiiidnooooo.ouuuuyts" "aaaaaaaceeeeiiiidnooooo.ouuuuyty";
    static const char la[] = "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiiiijjkkklllllllllln" "nnnnnnnnoooooooorrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
    const unsigned char *p = (const unsigned char *)s;
    size_t k = 0;
    int hondo = 0;
    while (*p && k + 5 < n) {
        const unsigned char *a = p;
        unsigned c = uno(&p);
        if (sp && (c == '(' || c == '[') && (hondo || sp == 1 || sobra(p))) { if (k) { hondo++; continue; } }
        if (sp && (c == ')' || c == ']') && hondo) { hondo--; continue; }
        if (hondo) continue;
        if (c >= 0xC0 && c < 0x100) c = (unsigned char)l1[c - 0xC0];
        else if (c >= 0x100 && c < 0x180 && c - 0x100 < sizeof la - 1) c = (unsigned char)la[c - 0x100];
        if (c < 0x80) {
            if (c >= 'A' && c <= 'Z') c |= 32;
            if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) o[k++] = (char)c;
        } else if (c >= 0x370 && !(c >= 0x2000 && c < 0x2C00) && !(c >= 0x3000 && c < 0x3005)) while (a < p) o[k++] = (char)*a++;  /* otros alfabetos, tal cual */
    }
    o[k] = 0;
}
int parecidos(const char *a, const char *b)
{
    char x[200], y[200];
    norma(x, sizeof x, a, 0), norma(y, sizeof y, b, 0);
    if (!x[0] || !y[0]) return 0;
    if (!strcmp(x, y)) return 3;
    norma(x, sizeof x, a, 1), norma(y, sizeof y, b, 1);
    if (!strcmp(x, y)) return 2;
    return strstr(x, y) || strstr(y, x);
}

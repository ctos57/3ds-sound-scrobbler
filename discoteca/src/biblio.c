#include "biblio.h"
#include "idioma.h"
#include "hilo.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
static char raiz[64];
static uint32_t *lo;                    /* huellas de artista + título */
static volatile int n_lo, canciones, lista_ya;
static int cabe, juntas;                /* juntas: carpetas «Artista - Disco» en vez de Artista/Disco */
static cerrojo c;
static int hay;
static void inicia(void) { if (!hay) cerrojo_inicia(&c), hay = 1; }

uint32_t biblio_huella(const char *artista, const char *titulo)
{
    char a[200], t[200];
    uint32_t k = 2166136261u;
    /* el primero de «Uno & Otro» o «Uno, Otro»: la carpeta suele llevar solo ese */
    copia(a, sizeof a, artista);
    for (char *p = a; *p; p++) if (p != a && (!strncmp(p, ", ", 2) || !strncmp(p, " & ", 3) || !strncmp(p, " feat", 5) || !strncmp(p, " ft.", 4))) { *p = 0; break; }
    norma(t, sizeof t, titulo, 2);
    char b[200];
    norma(b, sizeof b, a, 0);
    for (const char *p = b; *p; p++) k = (k ^ (uint8_t)*p) * 16777619u;
    k = (k ^ '|') * 16777619u;
    for (const char *p = t; *p; p++) k = (k ^ (uint8_t)*p) * 16777619u;
    return k;
}
static void mete(uint32_t h)
{
    echa(&c);
    if (n_lo == cabe) { int m = cabe ? cabe * 2 : 1024; uint32_t *q = realloc(lo, (size_t)m * 4); if (q) lo = q, cabe = m; }
    if (n_lo < cabe) lo[n_lo++] = h;
    quita(&c);
}
int biblio_tengo(const char *a, const char *t) { return biblio_tengo_h(biblio_huella(a, t)); }
int biblio_tengo_h(uint32_t h)
{
    int r = 0;
    inicia();
    echa(&c);
    for (int i = 0; i < n_lo && !r; i++) r = lo[i] == h;
    quita(&c);
    return r;
}
void biblio_apunta(const char *a, const char *t) { inicia(); mete(biblio_huella(a, t)); canciones++; }
int biblio_lista(void) { return lista_ya; }
int biblio_canciones(void) { return canciones; }

static int es_musica(const char *n)
{
    const char *p = strrchr(n, '.');
    static const char *const e[] = {".mp3", ".m4a", ".aac", ".mp4", ".3gp"};
    if (!p || n[0] == '.') return 0;
    for (int i = 0; i < 5; i++) if (!strcasecmp(p, e[i])) return 1;
    return 0;
}
static const char *sin_numero(const char *n)    /* «03 - Título», «1-03 Título», «03. Título» */
{
    const char *p = n;
    if (p[0] >= '1' && p[0] <= '9' && p[1] == '-' && p[2] >= '0' && p[2] <= '9') p += 2;
    size_t k = strspn(p, "0123456789");
    if (k < 2 || k > 3) return n;
    const char *q = p + k;
    size_t s = strspn(q, " -._");
    return s && q[s] ? q + s : n;
}
static int es_dir(const char *ruta, const struct dirent *e)
{
    if (e->d_type == DT_DIR) return 1;
    if (e->d_type != DT_UNKNOWN) return 0;
    struct stat s;
    return !stat(ruta, &s) && S_ISDIR(s.st_mode);
}
static int planas, hondas;
static void recorre(const char *dir, const char *artista, int nivel, volatile int *sigue)
{
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while (*sigue && (e = readdir(d))) {
        char *p = malloc(700);
        if (!p) break;
        if (e->d_name[0] != '.' && snprintf(p, 700, "%s/%s", dir, e->d_name) < 700) {
            if (es_dir(p, e)) {
                char a[200];
                copia(a, sizeof a, nivel ? artista : e->d_name);
                if (nivel < 3) recorre(p, a, nivel + 1, sigue);
            } else if (es_musica(e->d_name)) {
                char t[300], a[200];
                copia(t, sizeof t, sin_numero(e->d_name));
                char *x = strrchr(t, '.');
                if (x) *x = 0;
                copia(a, sizeof a, artista);
                char *g = strstr(a, " - ");
                if (nivel == 1 && g) *g = 0, planas++;
                if (nivel == 2) hondas++;
                mete(biblio_huella(a, t));
                canciones++;
            }
        }
        free(p);
    }
    closedir(d);
}
void biblio_raiz_prueba(const char *r) { copia(raiz, sizeof raiz, r); }
void biblio_lee(volatile int *sigue)
{
    struct stat s;
    inicia();
    if (!raiz[0]) {
        /* Music es la que mira el parche de 3DS Sound */
        if (stat("sdmc:/Music", &s) && !stat("sdmc:/Música", &s)) strcpy(raiz, "sdmc:/Música");
        else strcpy(raiz, "sdmc:/Music");
    }
    mkdir(raiz, 0777);
    recorre(raiz, "", 0, sigue);
    juntas = planas > hondas;
    __sync_synchronize();
    lista_ya = *sigue;
}
const char *biblio_raiz(void) { const char *p = strchr(raiz, '/'); return p ? p + 1 : raiz; }

static void limpio(char *o, size_t n, const char *s)    /* apto para nombre de archivo en la tarjeta */
{
    char t[200];
    size_t k = 0;
    for (; *s && k + 1 < sizeof t; s++) {
        unsigned char ch = (unsigned char)*s;
        if (ch < 32 || ch == '"' || ch == '*' || ch == '?' || ch == '<' || ch == '>') continue;
        t[k++] = ch == '/' || ch == '\\' || ch == ':' || ch == '|' ? '-' : (char)ch;
    }
    t[k] = 0;
    copia(o, n, t);
    k = strlen(o);
    while (k && (o[k - 1] == ' ' || o[k - 1] == '.')) o[--k] = 0;
    size_t i = strspn(o, " .");
    memmove(o, o + i, k - i + 1);
    if (!o[0]) copia(o, n, _("Sin nombre"));
}
/* La carpeta de dir que se llama así, aunque cambien tildes, mayúsculas o signos; si no hay, la crea. */
static int carpeta(char *dir, size_t n, const char *nombre)
{
    char quiero[200], b[200], hallada[200] = "";
    norma(quiero, sizeof quiero, nombre, 0);
    DIR *d = opendir(dir);
    if (!d) return 0;
    for (struct dirent *e; quiero[0] && (e = readdir(d));) {
        if (e->d_name[0] == '.' || e->d_type == DT_REG) continue;
        norma(b, sizeof b, e->d_name, 0);
        if (strcmp(b, quiero)) continue;
        copia(hallada, sizeof hallada, e->d_name);
        if (!strcmp(e->d_name, nombre)) break;
    }
    closedir(d);
    size_t k = strlen(dir);
    if ((size_t)snprintf(dir + k, n - k, "/%s", hallada[0] ? hallada : nombre) >= n - k) return 0;
    struct stat s;
    if (!stat(dir, &s)) return S_ISDIR(s.st_mode);
    return !mkdir(dir, 0777);
}
static int cuantas(const char *dir)
{
    DIR *d = opendir(dir);
    int k = 0;
    if (!d) return 0;
    for (struct dirent *e; (e = readdir(d));) k += es_musica(e->d_name);
    closedir(d);
    return k;
}
static int cuantos_hay(const char *dir)         /* lo que sea; 1 si no se puede leer, para no borrar */
{
    DIR *d = opendir(dir);
    int k = 0;
    if (!d) return 1;
    for (struct dirent *e; (e = readdir(d));) k += strcmp(e->d_name, ".") && strcmp(e->d_name, "..");
    closedir(d);
    return k;
}
int biblio_ruta(const cosa *q, const char *artista_disco, char *o, size_t n)
{
    char a[100], d[100], t[100], ju[210], dir[400];
    limpio(a, sizeof a, artista_disco[0] ? artista_disco : q->artista);
    limpio(d, sizeof d, q->disco[0] ? q->disco : _("Sueltas"));
    limpio(t, sizeof t, q->titulo);
    for (int vez = 1; vez < 9; vez++) {
        char dd[120];
        copia(dir, sizeof dir, raiz);
        if (vez > 1) snprintf(dd, sizeof dd, "%s (%d)", d, vez); else copia(dd, sizeof dd, d);
        if (juntas) { snprintf(ju, sizeof ju, "%s - %s", a, dd); if (!carpeta(dir, sizeof dir, ju)) return 0; }
        else if (!carpeta(dir, sizeof dir, a) || !carpeta(dir, sizeof dir, dd)) return 0;
        if (cuantas(dir) < MAX_CARPETA) break;          /* si no, 3DS Sound no la enseñaría */
    }
    for (int i = 1; i < 50; i++) {
        char num[16] = "", rep[16] = "";
        struct stat s;
        if (q->pista > 0) snprintf(num, sizeof num, "%02d - ", q->pista);
        if (i > 1) snprintf(rep, sizeof rep, " (%d)", i);
        if ((size_t)snprintf(o, n, "%s/%s%s%s.m4a", dir, num, t, rep) >= n) return 0;
        if (stat(o, &s)) return 1;
    }
    return 0;
}
/* Hasta la 110 todo iba a «Sueltas»: al bajarla con su disco sobra aquella copia, que se llama justo así */
void biblio_quita_suelta(const cosa *q)
{
    char a[100], t[100], o[700];
    limpio(a, sizeof a, q->artista);
    limpio(t, sizeof t, q->titulo);
    snprintf(o, sizeof o, juntas ? "%s/%s - %s/%s.m4a" : "%s/%s/%s/%s.m4a", raiz, a, _("Sueltas"), t);
    if (remove(o)) return;
    for (int i = 0; i < (juntas ? 1 : 2); i++) { *strrchr(o, '/') = 0; if (cuantos_hay(o) || rmdir(o)) break; }
}

#include "cola.h"
#include "idioma.h"
#include "biblio.h"
#include "hilo.h"
#include "m4a.h"
#include "red.h"
#include "yt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#define TROZO (512 * 1024)
#define TOPE (60L * 1024 * 1024)
static descarga *q;
static int n, hechas;
static cerrojo c;
static volatile int corre;
static hilo h;
static char f_cola[80], f_tmp[80];

static void guarda(void)                /* con el cerrojo echado: las que faltan */
{
    char t[96];
    snprintf(t, sizeof t, "%s.new", f_cola);
    FILE *f = fopen(t, "wb");
    if (!f) return;
    int k = 0;
    for (int i = 0; i < n; i++) if (q[i].estado < D_HECHA) k += fwrite(&q[i].c, sizeof(cosa), 1, f) != 1;
    k += fclose(f) != 0;
    if (k) return;
    remove(f_cola);
    rename(t, f_cola);
}
static int igual(const descarga *a, const char *vid, uint32_t h) { return a->c.vid[0] && vid[0] ? !strcmp(a->c.vid, vid) : a->h == h; }
static void pon(int i, int e, int parte) { echa(&c); if (i < n) q[i].estado = (uint8_t)e, q[i].parte = parte; quita(&c); }

static uint8_t *baja(red *r, const char *url, long total, int i)
{
    if (total > TOPE) return NULL;
    uint8_t *d = malloc((size_t)total);
    long k = 0;
    int fallos = 0;
    while (d && corre && k < total) {
        char rango[48];
        size_t m = 0;
        long hasta = k + TROZO < total ? k + TROZO : total;
        int cod = 0;
        snprintf(rango, sizeof rango, "%ld-%ld", k, hasta - 1);
        char *t = red_pide(r, url, NULL, NULL, rango, TROZO + 16, &m, &cod);
        if (t && (long)m == hasta - k) { memcpy(d + k, t, m); k += (long)m; fallos = 0; }
        else {
            if (cod == 403 || cod == 410 || ++fallos > 5) { free(t); free(d); return NULL; }
            for (int w = 0; w < 20 * fallos && corre; w++) duerme_ms(50);
        }
        free(t);
        pon(i, D_BAJA, (int)(k * 100 / total));
    }
    if (!corre) { free(d); return NULL; }
    return d;
}
static int escribe(const uint8_t *d, const m4a *m, const char *ruta)
{
    FILE *f = fopen(f_tmp, "wb");
    if (!f) return 0;
    setvbuf(f, NULL, _IOFBF, 64 * 1024);
    int bien = fwrite(m->cabecera, 1, m->n_cabecera, f) == m->n_cabecera;
    for (int i = 0; i < m->n_tr && bien; i++) bien = fwrite(d + m->tr[i].de, 1, m->tr[i].n, f) == m->tr[i].n;
    if (fclose(f)) bien = 0;
    struct stat s;
    if (bien) bien = !stat(f_tmp, &s) && (size_t)s.st_size == m->n_cabecera + m->audio;
    if (bien) bien = !rename(f_tmp, ruta);
    if (!bien) remove(f_tmp);
    return bien;
}
static int una(red *r, int i, cosa *k, char *error, size_t ne)
{
    static lista *disco;                /* el último disco visto: al bajar uno entero no se pide cada vez */
    static char de[48];
    char url[RED_URL], artista_disco[128] = "", quien[128], como[160];
    copia(quien, sizeof quien, k->artista), copia(como, sizeof como, k->titulo);
    pon(i, D_BUSCA, 0);
    if (!k->vid[0] && !yt_encuentra(r, k, error, ne)) return 0;
    if (!k->ficha[0]) {                 /* las que dejó en la cola una versión vieja */
        cosa o = *k;
        char nada[160];
        if (yt_encuentra(r, &o, nada, sizeof nada) && !strcmp(o.vid, k->vid)) copia(k->ficha, sizeof k->ficha, o.ficha), copia(k->disco, sizeof k->disco, o.disco);
    }
    if (k->ficha[0]) {
        if (strcmp(de, k->ficha) || !disco) {
            char nada[160];
            lista_libera(disco);
            disco = NULL;
            for (int v = 0; v < 3 && !disco && corre; v++) disco = yt_disco(r, k->ficha, nada, sizeof nada);
            copia(de, sizeof de, disco ? k->ficha : "");
        }
        if (disco) {
            int m = -1, nota = 0;
            copia(artista_disco, sizeof artista_disco, disco->sub);
            for (int j = 0; j < disco->n; j++) {
                int p = !strcmp(disco->c[j].vid, k->vid) ? 9 : parecidos(disco->c[j].titulo, k->titulo);
                if (k->pista && k->pista == disco->c[j].pista) p += 2;
                if (p > nota) nota = p, m = j;
            }
            copia(k->disco, sizeof k->disco, disco->titulo);
            if (m >= 0) {
                k->pista = disco->c[m].pista, k->anio = disco->c[m].anio;
                if (!k->segs) k->segs = disco->c[m].segs;
            }
        }
    }
    long bytes = 0;
    int segs = 0;
    if (!yt_audio(r, k->vid, url, sizeof url, &bytes, &segs, error, ne)) return 0;
    if (k->segs && segs && abs(segs - k->segs) > 20) {  /* hay discos que enlazan el videoclip, con su intro: se busca la de verdad */
        cosa o = *k;
        o.vid[0] = 0;
        char nada[160];
        if (yt_encuentra(r, &o, nada, sizeof nada) && o.segs && abs(o.segs - k->segs) <= 20) {
            copia(k->vid, sizeof k->vid, o.vid);
            if (!yt_audio(r, k->vid, url, sizeof url, &bytes, &segs, error, ne)) return 0;
        }
    }
    pon(i, D_BAJA, 0);
    uint8_t *d = baja(r, url, bytes, i);
    if (!d) { snprintf(error, ne, bytes > TOPE ? _("Es demasiado larga.") : _("Se cortó la descarga.")); return 0; }
    m4a m;
    int bien = 0;
    if (m4a_rehace(d, (size_t)bytes, k, &m, error, ne)) {
        if (segs && abs(m.segs - segs) > 3) snprintf(error, ne, _("El audio ha llegado incompleto."));
        else if (corre) {
            char ruta[700];
            pon(i, D_GUARDA, 100);
            while (corre && !biblio_lista()) duerme_ms(50);
            if (corre) bien = biblio_ruta(k, artista_disco, ruta, sizeof ruta) && escribe(d, &m, ruta);
            if (corre && !bien) snprintf(error, ne, _("No se pudo escribir en la tarjeta. ¿Queda sitio?"));
        }
        m4a_libera(&m);
    }
    free(d);
    if (bien) {
        if (k->disco[0]) biblio_quita_suelta(k);
        biblio_apunta(quien, como);
        biblio_apunta(artista_disco[0] ? artista_disco : k->artista, k->titulo);
    }
    return bien;
}
static void trabaja(void *u)
{
    (void)u;
    red *r = red_nueva(&corre);
    while (r && corre) {
        int i = -1;
        cosa k;
        echa(&c);
        for (int j = 0; j < n; j++) if (q[j].estado == D_ESPERA) { i = j; k = q[j].c; q[j].estado = D_BUSCA; break; }
        quita(&c);
        if (i < 0) { duerme_ms(100); continue; }
        char e[160] = "";
        int bien = una(r, i, &k, e, sizeof e);
        echa(&c);
        if (corre) {
            q[i].estado = bien ? D_HECHA : D_FALLO;
            copia(q[i].error, sizeof q[i].error, bien ? "" : e);
            hechas += bien;
        } else q[i].estado = D_ESPERA;
        guarda();
        quita(&c);
    }
    red_libera(r);
}
void cola_inicia(const char *casa)
{
    cerrojo_inicia(&c);
    q = calloc(MAX_COLA, sizeof *q);
    snprintf(f_cola, sizeof f_cola, "%scola.bin", casa);
    snprintf(f_tmp, sizeof f_tmp, "%sdescarga.tmp", casa);
    remove(f_tmp);
    FILE *f = q ? fopen(f_cola, "rb") : NULL;
    if (f) {
        fseek(f, 0, SEEK_END);
        long t = ftell(f);
        rewind(f);
        if (t % (long)sizeof(cosa) == 0) while (n < MAX_COLA && fread(&q[n].c, sizeof(cosa), 1, f) == 1) q[n].h = biblio_huella(q[n].c.artista, q[n].c.titulo), n++;
        fclose(f);
    }
    corre = q != NULL;
    if (corre && !hilo_abre(&h, trabaja, NULL, 96 * 1024, 5, -2)) corre = 0;
}
void cola_termina(void)
{
    corre = 0;
    hilo_cierra(&h);
}
int cola_mete(const cosa *k)
{
    int r = 1;
    uint32_t h = biblio_huella(k->artista, k->titulo);
    echa(&c);
    for (int i = 0; i < n; i++) if (igual(&q[i], k->vid, h)) {
        if (q[i].estado == D_FALLO) q[i].estado = D_ESPERA, q[i].parte = 0, q[i].error[0] = 0, r = 2; else r = -1;
    }
    if (r == 1 && n == MAX_COLA) r = 0;
    if (r == 1) { memset(&q[n], 0, sizeof *q); q[n].h = h; q[n++].c = *k; guarda(); }
    if (r == 2) guarda(), r = 1;       /* una que falló se repite en su sitio */
    quita(&c);
    return r;
}
int cola_n(void) { return n; }
int cola_mira(int i, descarga *o) { echa(&c); int r = i >= 0 && i < n; if (r) *o = q[i]; quita(&c); return r; }
int cola_estado(const char *vid, uint32_t h)
{
    int r = -1;
    echa(&c);
    for (int i = 0; i < n; i++) if (igual(&q[i], vid, h)) r = q[i].estado;
    quita(&c);
    return r;
}
int cola_pendientes(void) { int r = 0; echa(&c); for (int i = 0; i < n; i++) r += q[i].estado < D_HECHA; quita(&c); return r; }
int cola_ahora(descarga *o)
{
    int r = 0;
    echa(&c);
    for (int i = 0; i < n && !r; i++) if (q[i].estado > D_ESPERA && q[i].estado < D_HECHA) *o = q[i], r = 1;
    quita(&c);
    return r;
}
static int ocupada(void) { for (int i = 0; i < n; i++) if (q[i].estado > D_ESPERA && q[i].estado < D_HECHA) return i; return -1; }
void cola_quita(int i)
{
    echa(&c);
    if (i >= 0 && i < n && q[i].estado == D_FALLO) q[i].estado = D_ESPERA;
    /* las de después de la que está en marcha se pueden mover; ella no, que su hilo la conoce por el número */
    else if (i >= 0 && i < n && q[i].estado == D_ESPERA && i > ocupada()) memmove(&q[i], &q[i + 1], (size_t)(n - i - 1) * sizeof *q), n--;
    guarda();
    quita(&c);
}
void cola_limpia(void)
{
    echa(&c);
    if (ocupada() < 0) { int k = 0; for (int i = 0; i < n; i++) if (q[i].estado < D_HECHA) q[k++] = q[i]; n = k; guarda(); }
    quita(&c);
}
int cola_terminadas(void) { return hechas; }

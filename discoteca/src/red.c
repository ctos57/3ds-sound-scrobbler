#include "red.h"
#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#ifdef __3DS__
#include <3ds.h>
#include <malloc.h>
#include <sys/socket.h>
static u32 *soc;
#define SOC_TAM 0x100000
#endif
struct red {
    CURL *c;
    volatile int *sigue;
    red_cae cae;
    void *quien;
    char error[CURL_ERROR_SIZE];
};
static char *ca;
static size_t ca_tam;
static volatile long desfase;           /* UTC menos el reloj de la consola, que va en hora local */
static volatile int con_hora;

int red_arranca(const char *ruta_ca)
{
#ifdef __3DS__
    soc = memalign(0x1000, SOC_TAM);
    if (!soc || R_FAILED(socInit(soc, SOC_TAM))) return 0;
#endif
    curl_global_init(CURL_GLOBAL_DEFAULT);
    FILE *f = fopen(ruta_ca, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    ca_tam = (size_t)ftell(f);
    rewind(f);
    ca = calloc(1, ca_tam + 1);
    if (ca) ca_tam = fread(ca, 1, ca_tam, f);
    fclose(f);
    return ca != NULL;
}

void red_termina(void)
{
    curl_global_cleanup();
    free(ca);
    ca = NULL;
#ifdef __3DS__
    socExit();
    free(soc);
    soc = NULL;
#endif
}

static size_t escribe(char *p, size_t s, size_t n, void *u)
{
    red *r = u;
    if (r->sigue && !*r->sigue) return 0;
    long k = 0;
    curl_easy_getinfo(r->c, CURLINFO_RESPONSE_CODE, &k);
    if (k >= 300) return s * n;         /* el cuerpo de un error no sirve */
    return r->cae(r->quien, (const uint8_t *)p, s * n) ? s * n : 0;
}

static size_t cabecera(char *p, size_t s, size_t n, void *u)
{
    (void)u;
    char l[64];
    size_t t = s * n;
    if (!con_hora && t > 6 && t < sizeof l + 6 && !strncasecmp(p, "date: ", 6)) {
        memcpy(l, p + 6, t - 6);
        l[t - 6] = 0;
        time_t d = curl_getdate(l, NULL);
        if (d > 0) desfase = (long)(d - time(NULL)), con_hora = 1;
    }
    return t;
}

static int avance(void *u, curl_off_t a, curl_off_t b, curl_off_t c, curl_off_t d)
{
    (void)a, (void)b, (void)c, (void)d;
    red *r = u;
    return r->sigue && !*r->sigue;
}

/* La consola da de serie un búfer de llegada pequeño, y con él la velocidad se queda en búfer entre ida y vuelta. */
static int bufer;
static volatile int sin_bufer;          /* tras una conexión que no llegó a nada, se prueba con el de serie */
static int al_abrir(void *u, curl_socket_t s, curlsocktype t)
{
    (void)u, (void)t;
#ifdef __3DS__
    /* 32 KB y no más: por encima de 64 no cabe en la ventana de TCP sin ampliar, y 256 se anunciaría como cero */
    int n = 32 * 1024;
    bufer = !sin_bufer && !setsockopt(s, SOL_SOCKET, SO_RCVBUF, &n, sizeof n) ? n : 0;
#else
    (void)s;
#endif
    return CURL_SOCKOPT_OK;
}
int red_bufer(void) { return bufer; }
int red_kbps(const red *r)
{
    curl_off_t v = 0;
    curl_easy_getinfo(r->c, CURLINFO_SPEED_DOWNLOAD_T, &v);
    return (int)(v * 8 / 1000);
}

red *red_nueva(volatile int *sigue)
{
    red *r = calloc(1, sizeof *r);
    if (!r || !(r->c = curl_easy_init())) { free(r); return NULL; }
    r->sigue = sigue;
    CURL *c = r->c;
    curl_easy_setopt(c, CURLOPT_USERAGENT, RED_UA);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, escribe);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, r);
    curl_easy_setopt(c, CURLOPT_HEADERFUNCTION, cabecera);
    curl_easy_setopt(c, CURLOPT_ERRORBUFFER, r->error);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_SOCKOPTFUNCTION, al_abrir);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(c, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V4);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 20L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 100L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 30L);
    curl_easy_setopt(c, CURLOPT_BUFFERSIZE, 32768L);
    curl_easy_setopt(c, CURLOPT_ACCEPT_ENCODING, "gzip");
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, avance);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, r);
    if (ca) {
        struct curl_blob b = {ca, ca_tam, CURL_BLOB_NOCOPY};
        curl_easy_setopt(c, CURLOPT_CAINFO_BLOB, &b);
    }
    return r;
}

void red_libera(red *r)
{
    if (!r) return;
    curl_easy_cleanup(r->c);
    free(r);
}

int red_baja(red *r, const char *url, red_cae cae, void *quien, char *final, size_t tam_final)
{
    r->cae = cae;
    r->quien = quien;
    r->error[0] = 0;
    curl_easy_setopt(r->c, CURLOPT_URL, url);
    CURLcode e;
    long k;
    for (int vez = 0;; vez++) {
        e = curl_easy_perform(r->c);
        k = 0;
        curl_easy_getinfo(r->c, CURLINFO_RESPONSE_CODE, &k);
        /* no llegó ni a contestar: otra vez, cambiando de búfer */
        if (vez || k || (r->sigue && !*r->sigue) || (e != CURLE_OPERATION_TIMEDOUT && e != CURLE_SSL_CONNECT_ERROR && e != CURLE_COULDNT_CONNECT)) break;
        sin_bufer = !sin_bufer;
        r->error[0] = 0;
    }
    if (final) {
        char *u = NULL;
        curl_easy_getinfo(r->c, CURLINFO_EFFECTIVE_URL, &u);
        snprintf(final, tam_final, "%s", u ? u : url);
    }
    if (e != CURLE_OK) {
        if (!r->error[0]) snprintf(r->error, sizeof r->error, "%s", curl_easy_strerror(e));
        return 0;
    }
    return k == 206 ? 200 : (int)k;
}

typedef struct { char *t; size_t n, cabe, tope; } saco;
static int al_saco(void *u, const uint8_t *d, size_t n)
{
    saco *s = u;
    if (s->n + n > s->tope) return 0;
    if (s->n + n + 1 > s->cabe) {
        size_t c = (s->n + n + 1) * 3 / 2;
        char *t = realloc(s->t, c);
        if (!t) return 0;
        s->t = t, s->cabe = c;
    }
    memcpy(s->t + s->n, d, n);
    s->n += n;
    s->t[s->n] = 0;
    return 1;
}

char *red_texto(red *r, const char *url, size_t tope, char *final, size_t tam_final, int *codigo)
{
    saco s = {.tope = tope};
    int k = red_baja(r, url, al_saco, &s, final, tam_final);
    if (codigo) *codigo = k;
    if (k != 200) { free(s.t); return NULL; }
    return s.t;
}

char *red_pide(red *r, const char *url, const char *cuerpo, const char *clave, const char *rango, size_t tope, size_t *n, int *codigo)
{
    struct curl_slist *l = NULL;
    char c[128];
    saco s = {.tope = tope};
    if (cuerpo) l = curl_slist_append(l, "Content-Type: application/json");
    l = curl_slist_append(l, "Accept: */*"), l = curl_slist_append(l, "Accept-Language: es;q=0.9"), l = curl_slist_append(l, "Connection: Keep-Alive");
    if (strstr(url, "/sw.js_data")) l = curl_slist_append(l, "Origin: https://www.youtube.com"), l = curl_slist_append(l, "Referer: https://www.youtube.com/");
    if (clave && clave[0]) { snprintf(c, sizeof c, "Authorization: Token %s", clave); l = curl_slist_append(l, c); }
    curl_easy_setopt(r->c, CURLOPT_HTTPHEADER, l);
    curl_easy_setopt(r->c, CURLOPT_RANGE, rango);
    if (cuerpo) curl_easy_setopt(r->c, CURLOPT_POSTFIELDSIZE, (long)strlen(cuerpo)), curl_easy_setopt(r->c, CURLOPT_POSTFIELDS, cuerpo), curl_easy_setopt(r->c, CURLOPT_POST, 1L);
    int k = red_baja(r, url, al_saco, &s, NULL, 0);
    curl_easy_setopt(r->c, CURLOPT_HTTPGET, 1L);        /* la conexión se queda como estaba */
    curl_easy_setopt(r->c, CURLOPT_HTTPHEADER, NULL);
    curl_easy_setopt(r->c, CURLOPT_RANGE, NULL);
    curl_slist_free_all(l);
    if (codigo) *codigo = k;
    if (n) *n = s.n;
    if (k != 200 || !s.t) { free(s.t); return NULL; }
    return s.t;
}

const char *red_fallo(const red *r) { return r->error; }
time_t red_utc(void) { return time(NULL) + desfase; }
time_t red_local(time_t utc) { return utc - desfase; }

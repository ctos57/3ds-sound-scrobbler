/* La red: una conexión por hilo (curl + mbedTLS), que se mantiene abierta entre petición y petición. */
#ifndef RED_H
#define RED_H
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#define RED_URL 2048
/* La misma de FourthTube: con «Mozilla/5.0» a secas, YouTube tomaba a la consola por un robot */
#define RED_UA "Mozilla/5.0 (Linux; Android 11; Pixel 3a) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/83.0.4103.101 Mobile Safari/537.36"
typedef struct red red;
typedef int (*red_cae)(void *quien, const uint8_t *datos, size_t n);  /* 0: deja de bajar */

int red_arranca(const char *ruta_ca);
void red_termina(void);
red *red_nueva(volatile int *sigue);    /* *sigue a 0 corta lo que esté bajando */
void red_libera(red *r);
/* 200: bien. 0: no se pudo conectar (red_fallo dice por qué). Otro: lo que respondió el servidor. */
int red_baja(red *r, const char *url, red_cae cae, void *quien, char *final, size_t tam_final);
char *red_texto(red *r, const char *url, size_t tope, char *final, size_t tam_final, int *codigo);  /* con free */
/* Lo mismo con cuerpo (POST en JSON), clave de ListenBrainz y rango de bytes; lo que no haga falta, NULL. */
char *red_pide(red *r, const char *url, const char *cuerpo, const char *clave, const char *rango, size_t tope, size_t *n, int *codigo);
const char *red_fallo(const red *r);
time_t red_utc(void);                   /* la hora de verdad, según los servidores */
time_t red_local(time_t utc);           /* esa hora en el reloj de la consola */
int red_bufer(void);                    /* el búfer de llegada que ha aceptado la consola */
int red_kbps(const red *r);             /* a qué velocidad vino lo último */
#endif

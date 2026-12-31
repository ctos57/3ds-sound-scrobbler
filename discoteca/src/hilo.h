/* Hilos, cerrojos y reloj: los de la consola o, en las pruebas de PC, los de POSIX. Las esperas largas van a sorbos
 * de unos milisegundos (duerme_ms) mirando si hay que parar: así cerrar siempre es rápido y no hay despertares perdidos. */
#ifndef HILO_H
#define HILO_H
#include <stdint.h>
#include <stdlib.h>
#ifdef __3DS__
#include <3ds.h>
typedef LightLock cerrojo;
#define cerrojo_inicia(c) LightLock_Init(c)
#define echa(c) LightLock_Lock(c)
#define quita(c) LightLock_Unlock(c)
typedef Thread hilo;
static inline void duerme_ms(int ms) { svcSleepThread(ms * 1000000LL); }
static inline int64_t ms_ahora(void) { return (int64_t)(svcGetSystemTick() / CPU_TICKS_PER_MSEC); }
/* prio: respecto a la del hilo principal, negativa es más urgente; nucleo -2: el de la aplicación */
static inline int hilo_abre(hilo *h, void (*f)(void *), void *a, size_t pila, int prio, int nucleo)
{
    s32 p = 0x30;
    svcGetThreadPriority(&p, CUR_THREAD_HANDLE);
    p += prio;
    if (p < 0x18) p = 0x18;
    if (p > 0x3F) p = 0x3F;
    *h = threadCreate(f, a, pila, p, nucleo, false);
    if (!*h && nucleo != -2) *h = threadCreate(f, a, pila, p, -2, false);
    return *h != NULL;
}
static inline void hilo_cierra(hilo *h)
{
    if (!*h) return;
    threadJoin(*h, U64_MAX);
    threadFree(*h);
    *h = NULL;
}
#else
#include <pthread.h>
#include <time.h>
typedef pthread_mutex_t cerrojo;
#define cerrojo_inicia(c) pthread_mutex_init(c, NULL)
#define echa(c) pthread_mutex_lock(c)
#define quita(c) pthread_mutex_unlock(c)
typedef struct { pthread_t t; int hay; } hilo;
static inline void duerme_ms(int ms) { struct timespec t = {ms / 1000, ms % 1000 * 1000000L}; nanosleep(&t, NULL); }
static inline int64_t ms_ahora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000LL + t.tv_nsec / 1000000; }
static inline int hilo_abre(hilo *h, void (*f)(void *), void *a, size_t pila, int prio, int nucleo)
{
    (void)pila, (void)prio, (void)nucleo;
    return h->hay = !pthread_create(&h->t, NULL, (void *(*)(void *))f, a);
}
static inline void hilo_cierra(hilo *h) { if (h->hay) pthread_join(h->t, NULL); h->hay = 0; }
#endif
#endif

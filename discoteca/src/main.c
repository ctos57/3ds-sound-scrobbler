/* Discoteca 3DS: ListenBrainz y descarga de música, con el aire de Nintendo 3DS Sound. */
#include <3ds.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "audio.h"
#include "biblio.h"
#include "cola.h"
#include "datos.h"
#include "ease.h"
#include "hilo.h"
#include "idioma.h"
#include "lb.h"
#include "muestra.h"
#include "popup.h"
#include "portadas.h"
#include "red.h"
#include "scroll.h"
#include "touch.h"
#include "widget.h"
#include "part_art.h"
#ifndef VERSION
#define VERSION 100
#endif
#define CASA "sdmc:/3ds/discoteca/"
u32 __stacksize__ = 96 * 1024;
extern int ui_wide_want;

#define FILA_H 44
#define ABAJO 211                       /* donde empieza la barra azul de abajo */
#define PEST_H 30
#define BARRA_X 306
#define HONDO 14
#define C3(r, g, b) C2D_Color32(r, g, b, 255)
enum { T_IZQ = 10000, T_DER, T_POP_IZQ, T_POP_DER, T_PEST = 10100 };
#define SONIDO 0x0004001000022500ULL    /* Nintendo 3DS Sound europeo */
enum { P_NADA, P_SALIR, P_AVISO, P_TODAS, P_OTRA };

typedef struct {
    peticion p;
    int num, cargando, actual, foto_n;  /* foto_n: con cuántas canciones en la tarjeta se miró «tengo» */
    lista *l;
    scroll_view v;
    uint32_t *h;                        /* huellas, para saber lo que ya está sin comparar textos cada vez */
    uint8_t *tengo;
    char titulo[160];
} pantalla;
static pantalla pila[HONDO];
static int np = 1;
#define YO (&pila[np - 1])
static u64 saliendo;                     /* fundido antes de cerrar o de volver a 3DS Sound */
static int hay_sonido;                  /* 3DS Sound está en la consola */
static int en_menu, en_ficha;           /* lo elegido en el menú y en la ficha */
static touch_state toque;
static int lapiz_x, lapiz_y, mio, en_barra, es_new, con_cursor;
static u64 ahora, abierta_en, inicio, rotulo_en, barras_en, aviso_en;
static int pop, pop_dos, pop_cierra;
static const char *pop_si = "";
static char aviso[160];                 /* una línea que sale un momento abajo */
static ui_popup pop_t;
static popup_guard guarda;
static popup_focus foco;
static u64 pop_en, pop_toque;
static float altura[72];                /* las barras del ecualizador, por donde van */

/* ---------------------------------------------------------------- pantallas */
static void suelta(pantalla *s) { lista_libera(s->l); free(s->h); free(s->tengo); s->l = NULL, s->h = NULL, s->tengo = NULL; }
static void pide(pantalla *s)
{
    suelta(s);
    s->v = (scroll_view){0};
    s->actual = 0;
    s->cargando = 1;
    s->num = datos_pide(&s->p);
    abierta_en = rotulo_en = ahora;
}
static void entra(const peticion *p, const char *titulo)
{
    if (np == HONDO) { suelta(&pila[1]); memmove(&pila[1], &pila[2], (HONDO - 2) * sizeof *pila); np--; }
    pantalla *s = &pila[np++];
    memset(s, 0, sizeof *s);
    s->p = *p;
    copia(s->titulo, sizeof s->titulo, titulo);
    en_ficha = 0;
    muestra_para();
    abierta_en = rotulo_en = barras_en = ahora;
    toque.target = -1;
    if (p->modo >= M_BUSCA) pide(s);
}
static void sale(void)
{
    muestra_para();
    suelta(YO);
    np--;
    abierta_en = rotulo_en = barras_en = ahora;
    toque.target = -1;
    if (YO->p.modo >= M_BUSCA && !YO->l) pide(YO);      /* se fue de ella antes de que llegara */
}
static void recibe(void)
{
    pantalla *s = YO;
    if (!s->cargando) return;
    lista *l = datos_recoge(s->num);
    if (!l) return;
    s->l = l;
    s->cargando = 0;
    s->foto_n = -1;
    s->h = calloc((size_t)l->n + 1, 4), s->tengo = calloc((size_t)l->n + 1, 1);
    for (int i = 0; s->h && i < l->n; i++) if (l->c[i].tipo == C_CANCION) s->h[i] = biblio_huella(l->c[i].artista, l->c[i].titulo);
    if (l->titulo[0] && s->p.modo == M_DISCO) copia(s->titulo, sizeof s->titulo, l->titulo);
    abierta_en = rotulo_en = ahora;
}
static void mira_tengo(pantalla *s)
{
    int k = biblio_canciones();
    if (!s->l || !s->h || !s->tengo || s->foto_n == k) return;
    s->foto_n = k;
    for (int i = 0; i < s->l->n; i++) s->tengo[i] = s->h[i] && biblio_tengo_h(s->h[i]);
}
static int cuantas(void) { return YO->p.modo == M_COLA ? cola_n() : YO->l ? YO->l->n : 0; }
static int con_pest(void) { return YO->p.modo == M_MAS || YO->p.modo == M_BUSCA; }

/* ---------------------------------------------------------------- ventana */
static void abre_ventana(int cual, const char *const t[], int n, int dos, const char *si)
{
    pop = cual, pop_dos = dos, pop_cierra = 0, pop_si = si;
    ui_popup_text(&pop_t, t, n);
    focus_open(&foco);
    guard_arm(&guarda, (hidKeysHeld() & KEY_TOUCH) != 0);
    pop_en = ahora;
    toque.target = -1;
    sfx(SFX_POPUP);
}
static void cierra_ventana(void)
{
    pop_cierra = 1;
    pop_en = ahora;
    guard_arm(&guarda, (hidKeysHeld() & KEY_TOUCH) != 0);
    guard_from(&guarda, ahora);
    toque.target = -1;
}
static void di(const char *t) { copia(aviso, sizeof aviso, t); aviso_en = ahora; }

/* ---------------------------------------------------------------- acciones */
static int teclado(char *o, size_t n, const char *pista)
{
#ifdef PRUEBA
    FILE *f = fopen("sdmc:/busca.txt", "r");
    if (f) { int si = fgets(o, (int)n, f) != NULL; fclose(f); o[strcspn(o, "\n")] = 0; return si; }
#endif
    static SwkbdState k;
    swkbdInit(&k, SWKBD_TYPE_NORMAL, 2, 80);
    swkbdSetHintText(&k, pista);
    swkbdSetInitialText(&k, o);
    swkbdSetButton(&k, SWKBD_BUTTON_LEFT, _("Cancelar"), false);
    swkbdSetButton(&k, SWKBD_BUTTON_RIGHT, _("Buscar"), true);
    swkbdSetValidation(&k, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    swkbdSetFeatures(&k, SWKBD_DEFAULT_QWERTY);
    return swkbdInputText(&k, o, n) == SWKBD_BUTTON_RIGHT;
}
static void busca(const char *que, int discos)
{
    peticion p = {.modo = M_BUSCA, .clase = discos};
    copia(p.que, sizeof p.que, que);
    char t[160];
    snprintf(t, sizeof t, _("«%.140s»"), que);
    entra(&p, t);
}
static void pregunta_busca(void)
{
    static char q[300];
    if (teclado(q, sizeof q, _("Canción, artista o disco"))) busca(q, 0);
    ahora = osGetTime();
}
static int estado_de(int i)             /* -1 nada; D_… de la cola; 100 ya en la tarjeta */
{
    pantalla *s = YO;
    if (!s->l || !s->h || !s->h[i]) return -1;
    int e = cola_estado(s->l->c[i].vid, s->h[i]);
    if (e >= 0 && e != D_HECHA) return e;
    return e == D_HECHA || (s->tengo && s->tengo[i]) ? 100 : -1;
}
static int cabe_mas(int mas)
{
    if (biblio_canciones() + cola_pendientes() + mas <= MAX_TOTAL) return 1;
    const char *const t[] = {_("Nintendo 3DS Sound solo enseña 3000 canciones, y con estas te pasarías."), _("Borra alguna antes de seguir.")};
    abre_ventana(P_AVISO, t, 2, 0, _("Aceptar"));
    return 0;
}
static void baja(const cosa *c)
{
    if (!cabe_mas(1)) return;
    int r = cola_mete(c);
    sfx(r == 1 ? SFX_CONFIRM : SFX_ERROR);
    di(r == 1 ? _("Añadida a las descargas") : r ? _("Ya está en las descargas") : _("La cola está llena"));
}
static int faltan(void)
{
    int k = 0;
    for (int i = 0; i < cuantas(); i++) k += YO->l->c[i].tipo == C_CANCION && (estado_de(i) == -1 || estado_de(i) == D_FALLO);
    return k;
}
static void baja_todas(void)
{
    int k = 0;
    for (int i = 0; i < cuantas(); i++) if (YO->l->c[i].tipo == C_CANCION && (estado_de(i) == -1 || estado_de(i) == D_FALLO)) k += cola_mete(&YO->l->c[i]) == 1;
    char t[80];
    snprintf(t, sizeof t, k == 1 ? _("%d canción a las descargas") : _("%d canciones a las descargas"), k);
    di(t);
    sfx(SFX_DONE);
}
static void pide_todas(void)
{
    int k = faltan();
    if (!k) { sfx(SFX_ERROR); di(_("Ya las tienes todas")); return; }
    if (!cabe_mas(k)) return;
    static char t[120];
    snprintf(t, sizeof t, k == 1 ? _("¿Bajar la canción que te falta?") : _("¿Bajar las %d canciones que te faltan?"), k);
    const char *v[] = {t, _("Unos 4 MB cada una.")};
    abre_ventana(P_TODAS, v, 2, 1, _("Bajar"));
}
static void ver_disco(const cosa *c)
{
    peticion p = {.modo = M_DISCO};
    p.de = *c;
    if (c->tipo != C_DISCO && !c->ficha[0] && !c->disco[0]) { sfx(SFX_ERROR); di(_("No se sabe de qué disco es")); return; }
    sfx(SFX_CONFIRM);
    entra(&p, c->tipo == C_DISCO ? c->titulo : c->disco);
}
static void menu(int i)
{
    const char *const t[] = {_("Últimas escuchas"), _("Lo más escuchado"), _("Para ti"), "", _("Descargas")};
    peticion p = {.modo = i == 0 ? M_ESCUCHAS : i == 1 ? M_MAS : i == 2 ? M_LISTAS : M_COLA, .periodo = LB_MES};
    sfx(SFX_CONFIRM);
    if (i == 3) pregunta_busca(); else entra(&p, t[i]);
}
static void ficha_hace(int i)
{
    const cosa *c = &YO->p.de;
    if (i == 0) {
        uint32_t h = biblio_huella(c->artista, c->titulo);
        int e = cola_estado(c->vid, h);
        if (biblio_tengo_h(h) && (e < 0 || e == D_HECHA)) {
            const char *const t[] = {_("Ya tienes esta canción en la tarjeta."), _("¿Bajarla otra vez?")};
            abre_ventana(P_OTRA, t, 2, 1, _("Bajar"));
        } else baja(c);
    } else if (i == 1) {
        if (muestra_estado() == MU_BUSCA || muestra_estado() == MU_SUENA) { sfx(SFX_BACK); muestra_para(); }
        else { sfx(SFX_CONFIRM); muestra_pon(c->artista, c->titulo); }
    } else if (i == 2) ver_disco(c);
    else { sfx(SFX_CONFIRM); busca(c->artista, 0); }
}
static void elige(int i)
{
    pantalla *s = YO;
    if (s->p.modo == M_MENU) { menu(i); return; }
    if (s->p.modo == M_FICHA) { ficha_hace(i); return; }
    if (i >= cuantas()) return;
    s->actual = i;
    if (s->p.modo == M_COLA) {
        descarga d;
        if (!cola_mira(i, &d)) return;
        if (d.estado == D_FALLO) { sfx(SFX_CONFIRM); cola_quita(i); di(_("Se vuelve a intentar")); }
        else if (d.estado == D_ESPERA) { sfx(SFX_DROP); cola_quita(i); di(_("Quitada de la cola")); }
        else sfx(SFX_ERROR);
        return;
    }
    const cosa c = s->l->c[i];
    if (c.tipo == C_DISCO) { ver_disco(&c); return; }
    sfx(SFX_CONFIRM);
    if (c.tipo == C_ARTISTA) { busca(c.titulo, 0); return; }
    peticion p = {.modo = c.tipo == C_LISTA ? M_LISTA : M_FICHA, .de = c};
    entra(&p, c.titulo);
}
static void pestana(int i)
{
    pantalla *s = YO;
    if (s->p.clase == i) return;
    sfx(SFX_MOVE);
    s->p.clase = i;
    pide(s);
}
static void periodo(int d)
{
    pantalla *s = YO;
    if (s->p.modo != M_MAS) { if (s->p.modo == M_BUSCA) pestana((s->p.clase + 1) % 2); return; }
    s->p.periodo = (s->p.periodo + d + LB_PERIODOS) % LB_PERIODOS;
    sfx(SFX_MOVE);
    barras_en = ahora;
    pide(s);
}
static void pide_salir(void)            /* START: a 3DS Sound, que al abrirse ve lo nuevo. Solo pregunta si algo se queda a medias */
{
    int k = cola_pendientes();
    if (!k) { sfx(SFX_BACK); muestra_para(); saliendo = ahora; return; }
    static char l[120];
    snprintf(l, sizeof l, k == 1 ? _("Queda %d descarga: seguirá la próxima vez.") : _("Quedan %d descargas: seguirán la próxima vez."), k);
    const char *t[] = {hay_sonido ? _("¿Volver a 3DS Sound?") : _("¿Cerrar Discoteca?"), l};
    abre_ventana(P_SALIR, t, 2, 1, hay_sonido ? _("Volver") : _("Cerrar"));
}
static const char *derecha(void)        /* lo que hace Y */
{
    int m = YO->p.modo;
    if (m == M_COLA) return cola_n() ? _("Limpiar") : NULL;
    if (m == M_MAS) return _("Periodo");
    if ((m == M_DISCO || m == M_LISTA) && cuantas()) return _("Todas");
    if (m == M_ESCUCHAS && !YO->cargando) return _("Refrescar");
    if (m >= M_BUSCA && YO->l && !YO->l->n) return _("Reintentar");
    return NULL;
}
static void hace_derecha(void)
{
    int m = YO->p.modo;
    if (!derecha()) return;
    if (m == M_COLA) { cola_limpia(); sfx(SFX_DROP); YO->v.cursor = 0; }
    else if (m == M_MAS) periodo(1);
    else if ((m == M_DISCO || m == M_LISTA) && cuantas()) pide_todas();
    else { sfx(SFX_CONFIRM); pide(YO); }
}

/* ---------------------------------------------------------------- medidas */
static rect menu_rect(int i) { return i < 3 ? (rect){10 + i * 102, 10, 96, 94} : (rect){10 + (i - 3) * 153, 112, 147, 88}; }
static rect ficha_rect(int i) { return (rect){14, 9 + i * 50, 292, 45}; }
static rect pest_rect(int i) { int n = YO->p.modo == M_MAS ? 3 : 2; float w = (308 - (n - 1) * 4) / n; return (rect){6 + i * (w + 4), 4, w, PEST_H - 6}; }
static scroll_shape forma(void) { return (scroll_shape){(size_t)cuantas(), 0, 0, FILA_H, 4, con_pest() ? PEST_H + 4 : 8, ABAJO, 8, SELECT_OUT}; }
static rect fila_rect(const scroll_shape *s, int i) { return (rect){8, scroll_y(s, &YO->v, (size_t)i), BARRA_X - 16, FILA_H}; }

static int blanco(int x, int y)
{
    if (pop) {
        if (pop_cierra) return -1;
        if (pop_dos) return ui_hit(ui_popup_button(1, 0), x, y) ? T_POP_IZQ : ui_hit(ui_popup_button(1, 1), x, y) ? T_POP_DER : -1;
        return ui_hit(ui_popup_button(0, 0), x, y) ? T_POP_DER : -1;
    }
    if (ui_tab_hit(0, x, y)) return T_IZQ;
    if (derecha() && ui_tab_hit(1, x, y)) return T_DER;
    if (y >= ABAJO) return -1;
    int m = YO->p.modo;
    if (m == M_MENU) { for (int i = 0; i < 5; i++) if (ui_hit(menu_rect(i), x, y)) return i; return -1; }
    if (m == M_FICHA) { for (int i = 0; i < 4; i++) if (ui_hit(ficha_rect(i), x, y)) return i; return -1; }
    if (con_pest() && y < PEST_H) { for (int i = 0; i < (m == M_MAS ? 3 : 2); i++) if (ui_hit(pest_rect(i), x, y)) return T_PEST + i; return -1; }
    scroll_shape s = forma();
    if (x < BARRA_X - 4) for (size_t i = 0; i < s.count; i++) if (ui_hit(fila_rect(&s, (int)i), x, y)) return (int)i;
    return -1;
}
static int pulsa(int t)                 /* 0: salir */
{
    if (t == T_POP_IZQ || t == T_POP_DER) {
        int era = pop;
        if (t == T_POP_DER && era == P_SALIR) { sfx(SFX_BACK); muestra_para(); saliendo = ahora; cierra_ventana(); return 1; }
        cierra_ventana();
        if (t == T_POP_DER && era == P_TODAS) baja_todas();
        else if (t == T_POP_DER && era == P_OTRA) baja(&YO->p.de);
        else sfx(SFX_BACK);
        return 1;
    }
    if (t == T_IZQ) { if (np > 1) sfx(SFX_BACK), sale(); else pide_salir(); }
    else if (t == T_DER) hace_derecha();
    else if (t >= T_PEST) pestana(t - T_PEST);
    else if (t >= 0) elige(t);
    return 1;
}

/* ---------------------------------------------------------------- entrada; 0: salir */
static int entrada(void)
{
    touchPosition t;
    hidScanInput();
    u32 pulsadas = hidKeysDown(), dura = hidKeysHeld(), sube = hidKeysUp(), rep = hidKeysDownRepeat();
#ifdef PRUEBA
    extern u32 guion(int *x, int *y, u32 *d, u32 *s);
    pulsadas |= guion(&lapiz_x, &lapiz_y, &dura, &sube), rep |= pulsadas;
    if (!(dura & KEY_TOUCH) || (hidKeysHeld() & KEY_TOUCH))
#endif
    if (dura & KEY_TOUCH) { hidTouchRead(&t); lapiz_x = t.px; lapiz_y = t.py; }
    int x = lapiz_x, y = lapiz_y;
    if (saliendo) return ahora - saliendo < 300;
    if (pulsadas & ~KEY_TOUCH) con_cursor = 1;
    if (pulsadas & KEY_TOUCH) con_cursor = 0;
    if (pop) {
        if (pulsadas & KEY_TOUCH) { pop_toque = ahora; touch_down(&toque, blanco(x, y), 0, 0, x, y, ahora); }
        else if (dura & KEY_TOUCH) touch_move(&toque, x, y, blanco(x, y) == toque.target);
        else if (sube & KEY_TOUCH) {
            int q = touch_up(&toque, blanco(x, y) == toque.target), vale = guard_takes(&guarda, pop_toque);
            guard_lift(&guarda);
            if (q >= 0 && vale) return pulsa(q);
        }
        if (pop_cierra) return 1;
        int k = pulsadas & KEY_A ? POPUP_KEY_A : pulsadas & (KEY_B | KEY_START) ? POPUP_KEY_B : pulsadas & KEY_LEFT ? POPUP_KEY_LEFT : pulsadas & KEY_RIGHT ? POPUP_KEY_RIGHT : -1;
        if (k < 0) return 1;
        int r = popup_key(&foco, pop_dos, k);
        return r < 0 ? 1 : pulsa(r || !pop_dos ? T_POP_DER : T_POP_IZQ);
    }
    if (pulsadas & KEY_START) { pide_salir(); return 1; }
    scroll_shape s = forma();
    scroll_view *v = &YO->v;
    int m = YO->p.modo, lista_hay = m == M_COLA || m >= M_BUSCA;
    if (pulsadas & KEY_TOUCH) {
        pop_toque = ahora;
        int q = blanco(x, y), en_lista = lista_hay && q >= 0 && q < T_IZQ;
        en_barra = lista_hay && x >= BARRA_X - 4 && y < ABAJO && (!con_pest() || y > PEST_H) && s.count;
        mio = lista_hay && (en_lista || (q < 0 && y < ABAJO) || en_barra);
        if (mio) v->selected = 0;
        touch_down(&toque, en_barra ? -1 : q, en_lista, en_lista && scroll_moving(v), x, y, ahora);
        if (mio) scroll_grab(&s, v, y, !en_barra);
        if (en_barra) scroll_thumb_to(&s, v, (float)y, s.inset, ABAJO - 8 - s.inset);
    } else if (dura & KEY_TOUCH) {
        touch_move(&toque, x, y, toque.target >= 0 && blanco(x, y) == toque.target);
        if (en_barra) scroll_thumb_to(&s, v, (float)y, s.inset, ABAJO - 8 - s.inset); else if (mio) scroll_drag(&s, v, y);
    } else if (sube & KEY_TOUCH) {
        int q = touch_up(&toque, toque.target >= 0 && blanco(x, y) == toque.target), arrastra = mio && scroll_release(v);
        mio = en_barra = 0;
        int vale = guard_takes(&guarda, pop_toque);
        guard_lift(&guarda);
        if (q >= 0 && !arrastra && vale) return pulsa(q);
        return 1;
    }
    if (pulsadas & KEY_B) return np > 1 ? pulsa(T_IZQ) : 1;
    if (pulsadas & KEY_Y) { hace_derecha(); return 1; }
    if (pulsadas & KEY_X && m != M_COLA) { sfx(SFX_CONFIRM); peticion p = {.modo = M_COLA}; entra(&p, _("Descargas")); return 1; }
    if (pulsadas & (KEY_L | KEY_ZL)) { periodo(-1); return 1; }
    if (pulsadas & (KEY_R | KEY_ZR)) { periodo(1); return 1; }
    if (m == M_MENU) {
        static const int8_t va[5][4] = {{0, 3, 0, 1}, {1, 3, 0, 2}, {2, 4, 1, 2}, {0, 3, 3, 4}, {2, 4, 3, 4}};  /* arriba, abajo, izquierda, derecha */
        int d = rep & KEY_UP ? 0 : rep & KEY_DOWN ? 1 : rep & KEY_LEFT ? 2 : rep & KEY_RIGHT ? 3 : -1;
        if (d >= 0 && va[en_menu][d] != en_menu) en_menu = va[en_menu][d], sfx(SFX_MOVE);
        if (pulsadas & KEY_A) menu(en_menu);
        return 1;
    }
    if (m == M_FICHA) {
        int d = rep & KEY_UP ? -1 : rep & KEY_DOWN ? 1 : 0;
        if (d && en_ficha + d >= 0 && en_ficha + d < 4) en_ficha += d, sfx(SFX_MOVE);
        if (pulsadas & KEY_A) ficha_hace(en_ficha);
        return 1;
    }
    if (con_pest() && pulsadas & (KEY_LEFT | KEY_RIGHT)) { int n = m == M_MAS ? 3 : 2; pestana((YO->p.clase + (pulsadas & KEY_RIGHT ? 1 : n - 1)) % n); return 1; }
    long d = rep & KEY_UP ? -1 : rep & KEY_DOWN ? 1 : rep & KEY_LEFT ? -4 : rep & KEY_RIGHT ? 4 : 0;
    if (d && s.count) { if (scroll_move(&s, v, v->selected ? d : 0)) { sfx(SFX_MOVE); YO->actual = (int)v->cursor; rotulo_en = ahora; } }
    else if (pulsadas & KEY_A && s.count) { if (v->selected) elige((int)v->cursor); else if (scroll_move(&s, v, 0)) sfx(SFX_MOVE), YO->actual = (int)v->cursor; }
    return 1;
}

/* ---------------------------------------------------------------- dibujo: arriba */
static const char *miles(int v)         /* 12.345 */
{
    static char s[6][16];
    static int k;
    const char *p = idioma == ID_EN ? "," : idioma == ID_FR ? " " : ".";
    k = (k + 1) % 6;
    if (v < 1000) snprintf(s[k], 16, "%d", v);
    else if (v < 1000000) snprintf(s[k], 16, "%d%s%03d", v / 1000, p, v % 1000);
    else snprintf(s[k], 16, "%d%s%03d%s%03d", v / 1000000, p, v / 1000 % 1000, p, v % 1000);
    return s[k];
}
static const char *hace(int64_t t)
{
    static char s[40];
    int64_t d = red_utc() - t;
    if (d < 90) return _("ahora mismo");
    if (d < 5400) snprintf(s, sizeof s, _("hace %d min"), (int)(d + 30) / 60);
    else if (d < 129600) snprintf(s, sizeof s, _("hace %d h"), (int)(d + 1800) / 3600);
    else snprintf(s, sizeof s, _("hace %d días"), (int)((d + 43200) / 86400));
    return s;
}
static void franja(const char *t)       /* el rótulo blanco que se desliza */
{
    const u32 a = C3(255, 255, 255), b = C3(232, 235, 238), tinta = C3(0x2C, 0x2C, 0x30);
    ui_rect(0, 30, 400, 26, a, a, b, b);
    ui_rect(0, 56, 400, 1, C3(150, 158, 168), C3(150, 158, 168), C3(150, 158, 168), C3(150, 158, 168));
    if (!t[0]) return;
    float w = ui_text_width(t, 15);
    if (w <= 376) { ui_text(t, 200, ui_baseline(30, 26, 15), 15, tinta, UI_CENTER); return; }
    char d[500];
    snprintf(d, sizeof d, "%s   *   ", t);
    float ciclo = ui_text_width(d, 15), x = 12 - fmodf(ahora - rotulo_en > 1500 ? (float)(ahora - rotulo_en - 1500) * .04f : 0, ciclo);
    for (; x < 400; x += ciclo) ui_text(d, roundf(x), ui_baseline(30, 26, 15), 15, tinta, UI_LEFT);
}
static void cabecera(const char *t, const char *der)
{
    const u32 a = C3(0x4E, 0x96, 0xF4), b = C3(0x26, 0x6A, 0xDA), l = C3(0x9C, 0xC6, 0xFB), s = C3(0x18, 0x4C, 0xA8);
    ui_rect(0, 0, 400, 29, a, a, b, b);
    ui_rect(0, 0, 400, 1, l, l, l, l);
    ui_rect(0, 29, 400, 1, s, s, s, s);
    ui_sprite(ART_T_NOTA, 9, 6);
    float w = der ? ui_text_width(der, 14) + 14 : 0;
    ui_text_fit(t, 34, ui_baseline(0, 30, 17), 356 - w, 17, C3(255, 255, 255), UI_LEFT, 0);
    if (der) ui_text(der, 391, ui_baseline(0, 30, 14), 14, C3(0xDC, 0xEA, 0xFF), UI_RIGHT);
}
static void pie(void)                   /* la barra oscura: conexión, pila, hora y descargas */
{
    static u8 pila_n = 5, enchufe;
    static u64 mirada;
    const u32 a = C3(0x4A, 0x40, 0x3C), b = C3(0x26, 0x1F, 0x1C), n = C3(0x12, 0x0E, 0x0C), g = C3(0xF2, 0xEE, 0xEA), o = C3(0x74, 0x6A, 0x66), z = C3(0x2E, 0xC4, 0xF0);
    if (ahora - mirada > 3000) { mirada = ahora; PTMU_GetBatteryLevel(&pila_n); PTMU_GetBatteryChargeState(&enchufe); }
    ui_rect(0, 220, 400, 20, a, a, b, b);
    ui_rect(0, 220, 400, 1, n, n, n, n);
    int f = osGetWifiStrength();
    for (int i = 0; i < 4; i++) { u32 c = i <= f ? g : o; float h = 3 + i * 3; ui_rect(12 + i * 5, 236 - h, 3, h, c, c, c, c); }
    ui_rect(44, 224, 25, 13, g, g, g, g), ui_rect(41, 228, 3, 5, g, g, g, g), ui_rect(46, 226, 21, 9, b, b, b, b);
    u32 q = pila_n <= 1 && !enchufe ? C3(0xF0, 0x50, 0x3C) : enchufe ? C3(0xF8, 0xB8, 0x30) : z;
    float w = 21.f * (pila_n > 5 ? 5 : pila_n) / 5;
    ui_rect(67 - w, 226, w, 9, q, q, q, q);
    ui_rect(78, 223, 1, 15, n, n, n, n);
    char t[120];
    time_t l = time(NULL);
    struct tm m;
    gmtime_r(&l, &m);
    snprintf(t, sizeof t, "%d:%02d", m.tm_hour, m.tm_min);
    ui_text(t, 88, ui_baseline(220, 20, 14), 14, g, UI_LEFT);
    descarga d;
    int k = cola_pendientes();
    if (ahora - aviso_en < 2600 && aviso[0]) copia(t, sizeof t, aviso);
    else if (cola_ahora(&d)) snprintf(t, sizeof t, k > 1 ? _("Bajando %d %%  \xC2\xB7  faltan %d") : _("Bajando %d %%"), d.parte, k);
    else if (cola_terminadas()) snprintf(t, sizeof t, cola_terminadas() == 1 ? _("%d canción nueva") : _("%d canciones nuevas"), cola_terminadas());
    else if (datos_total() >= 0) snprintf(t, sizeof t, _("%s escuchas"), miles(datos_total()));
    else t[0] = 0;
    ui_text_fit(t, 391, ui_baseline(220, 20, 14), 250, 14, g, UI_RIGHT, 0);
}
static void punto(float x, float y, u32 c)
{
    C2D_ImageTint t;
    C2D_PlainImageTint(&t, c, 1);
    ui_sprite_tinted(ART_PUNTO, x, y, 1, 1, &t);
}
/* El ecualizador: cada columna son tus escuchas de un día, un mes o un año. Naranja, el periodo de antes; magenta, el de ahora. */
static void ecualizador(int p)
{
    const lista *l = datos_actividad(p);
    const u32 a = C3(0x16, 0x18, 0x1A), b = C3(0x2A, 0x2E, 0x30), off = C3(0x37, 0x3D, 0x40);
    const u32 na = C3(0xF0, 0x5A, 0x1E), nb = C3(0xF8, 0x94, 0x3C), ma = C3(0xDA, 0x12, 0x6E), mb = C3(0xFA, 0x4C, 0x9C), ca = C3(0x12, 0x96, 0xC8), cb = C3(0x4C, 0xD4, 0xF4);
    enum { COLS = 64, FILS = 24 };
    ui_rect(0, 57, 400, 163, a, a, b, b);
    int n = l ? l->n_barras : 0, tope = 1;
    for (int i = 0; i < n; i++) if (l->barra[i] > tope) tope = l->barra[i];
    int ancho = n ? COLS / n : 1, sep = ancho > 2, ini = n ? (COLS - ancho * n) / 2 : 0;
    float sale = ease_out(ease_span(ahora, barras_en, 900));
    for (int c = 0; c < COLS; c++) {
        int i = n ? (c - ini) / ancho : -1, vale = n && c >= ini && i < n && (!sep || (c - ini) % ancho < ancho - 1);
        float meta;
        if (n) meta = vale && l->barra[i] ? 1 + (FILS - 3) * sqrtf((float)l->barra[i] / tope) * sale + .7f * sinf(ahora % 100000 * .004f + i * 1.7f) : 0;
        else meta = 2.5f + 2 * sinf(ahora % 100000 * .003f + c * .31f) + 1.2f * sinf(ahora % 100000 * .0047f - c * .17f);   /* mientras llega, una ola */
        altura[c] += (meta - altura[c]) * .22f;
        int h = (int)(altura[c] + .5f), antes = n && l->corte && i < l->corte;
        for (int f = 0; f < FILS; f++) {
            u32 k = off;
            if (f < h) k = !n || (!l->corte) ? (f + 1 >= h ? cb : ca) : antes ? (f + 1 >= h ? nb : na) : f + 1 >= h ? mb : ma;
            punto(8 + c * 6, 212 - f * 6, k);
        }
    }
}
static void rotulo_periodo(char *o, size_t n, int p)
{
    const char *const antes[] = {_("La pasada"), _("El anterior"), _("El anterior")}, *const este[] = {_("Esta semana"), _("Este mes"), _("Este año")};
    const lista *l = datos_actividad(p);
    int a = 0, b = 0;
    if (!l) { snprintf(o, n, "%s", _(lb_periodo[p])); return; }
    for (int i = 0; i < l->n_barras; i++) if (l->corte && i < l->corte) a += l->barra[i]; else b += l->barra[i];
    if (p == LB_SIEMPRE) snprintf(o, n, _("Un año por columna   *   desde %d"), l->total);
    else snprintf(o, n, "%s: %s   *   %s: %s", este[p], miles(b), antes[p], miles(a));
}
static void foto(const cosa *c, float x, float y)       /* la portada grande, con su marco */
{
    static C3D_Tex tex;
    static int hay, puesta;
    static const Tex3DS_SubTexture sub = {128, 128, 0, 1, 1, 0};
    int vez = 0;
    const uint8_t *p = portada_grande(c->foto, &vez);
    const u32 s = C2D_Color32(0, 0, 0, 50), m = C3(255, 255, 255), g = C3(0xE2, 0xE8, 0xEE);
    ui_rect(x - 2, y - 1, 134, 134, s, s, s, s);
    ui_rect(x - 3, y - 3, 134, 134, m, m, m, m);
    ui_rect(x, y, 128, 128, g, g, g, g);
    if (p) {
        if (!hay && C3D_TexInit(&tex, 128, 128, GPU_RGB565)) hay = 1, C3D_TexSetFilter(&tex, GPU_LINEAR, GPU_LINEAR);
        if (hay && puesta != vez) { memcpy(tex.data, p, 128 * 128 * 2); C3D_TexFlush(&tex); puesta = vez; }
        if (hay) {
            C2D_DrawParams d = {{x, y, 128, 128}, {0, 0}, 0, 0};
            ui_ground_image(&tex, &sub, &d, NULL);
            return;
        }
    }
    ui_sprite(c->tipo == C_ARTISTA ? ART_G_PERSONA : c->tipo == C_DISCO ? ART_G_DISCO : c->tipo == C_LISTA ? ART_G_LISTA : ART_G_NOTA, x + 28, y + 28);
}
static void fondo_claro(void) { const u32 a = C3(0xF4, 0xF7, 0xFA), b = C3(0xD3, 0xDC, 0xE5); ui_rect(0, 57, 400, 163, a, a, b, b); }
static const char *estado_txt(int e, const char *error)
{
    return e == 100 || e == D_HECHA ? _("En la tarjeta") : e == D_ESPERA ? _("En la cola") : e == D_BUSCA ? _("Buscándola…") : e == D_BAJA ? _("Bajando…") : e == D_GUARDA ? _("Guardando…") : e == D_FALLO ? (error && error[0] ? error : _("No se pudo bajar")) : NULL;
}
static void tarjeta(const cosa *c, int puesto, int estado, const char *error, int parte)
{
    static ui_block b;
    const u32 tinta = C3(0x26, 0x28, 0x2C), gris = C3(0x5C, 0x66, 0x72), azul = C3(0x1F, 0x60, 0xCC), rojo = C3(0xB8, 0x28, 0x1C);
    char t[200];
    fondo_claro();
    foto(c, 18, 74);
    float x = 164, w = 222, y = 72;
    ui_wrap(&b, c->titulo, w, 19, 15, estado >= 0 ? 2 : 3, estado >= 0 ? 44 : 66, 22);
    ui_block_draw(&b, x, y, tinta, UI_LEFT);
    y += ui_block_height(&b) + 5;
    if (c->tipo != C_ARTISTA && c->artista[0]) { ui_text_fit(c->artista, x, ui_baseline(y, 19, 15), w, 15, azul, UI_LEFT, 0); y += 20; }
    if (c->tipo == C_CANCION && c->disco[0]) { ui_text_fit(c->disco, x, ui_baseline(y, 18, 14), w, 14, gris, UI_LEFT, 0); y += 19; }
    t[0] = 0;
    if (c->veces) { if (puesto) snprintf(t, sizeof t, _("N.º %d   %s escuchas"), puesto, miles(c->veces)); else snprintf(t, sizeof t, _("%s escuchas"), miles(c->veces)); }
    else if (c->cuando) snprintf(t, sizeof t, "%s", hace(c->cuando));
    else {
        int k = 0;
        if (c->pista) k += snprintf(t + k, sizeof t - (size_t)k, _("Pista %d   "), c->pista);
        if (c->segs) k += snprintf(t + k, sizeof t - (size_t)k, "%d:%02d   ", c->segs / 60, c->segs % 60);
        if (c->anio) snprintf(t + k, sizeof t - (size_t)k, "%d", c->anio);
    }
    if (t[0]) { ui_text_fit(t, x, ui_baseline(y, 18, 14), w, 14, gris, UI_LEFT, 0); }
    const char *e = estado_txt(estado, error);
    if (!e) return;
    if (estado == D_BAJA) { ui_progress((rect){x, 190, w, PROGRESS_H}, parte / 100.f); return; }
    ui_sprite(estado == D_FALLO ? ART_R_MAL : estado == 100 || estado == D_HECHA ? ART_R_BIEN : ART_R_BAJA, x, 187);
    ui_wrap(&b, e, w - 22, 14, 11, 2, 30, 15);
    ui_block_draw(&b, x + 22, 195 - ui_block_height(&b) / 2, estado == D_FALLO ? rojo : azul, UI_LEFT);
}
static void dibuja_arriba(void)
{
    pantalla *s = YO;
    char t[400], u[200];
    int m = s->p.modo;
    if (m == M_MENU || m == M_MAS) {
        int p = m == M_MENU ? LB_MES : s->p.periodo;
        ecualizador(p);
        cabecera(m == M_MENU ? "Discoteca 3DS" : s->titulo, m == M_MENU ? (lb_usuario[0] ? lb_usuario : NULL) : _(lb_periodo[p]));
        rotulo_periodo(u, sizeof u, p);
        if (m == M_MENU) {
            char e[160];
            int k = datos_entrada(e, sizeof e);
            if (k == 2) snprintf(t, sizeof t, _("Para ver ListenBrainz, guarda tu clave en 3ds/discoteca/token.txt   *   Las descargas funcionan sin ella"));
            else if (k == 3) snprintf(t, sizeof t, _("Sin conexión con ListenBrainz   *   %s"), e);
            else if (!k) snprintf(t, sizeof t, _("Conectando con ListenBrainz…"));
            else if (biblio_lista()) snprintf(t, sizeof t, _("%s   *   %s canciones en la tarjeta"), u, miles(biblio_canciones()));
            else snprintf(t, sizeof t, _("%s   *   Mirando qué hay en la tarjeta"), u);
        } else if (s->l && s->l->distintos) {
            const char *q = s->p.clase == LB_CANCIONES ? _("%s   *   %s canciones distintas") : s->p.clase == 1 ? _("%s   *   %s discos distintos") : _("%s   *   %s artistas distintos");
            snprintf(t, sizeof t, q, u, miles(s->l->distintos));
        } else copia(t, sizeof t, u);
        franja(t);
        pie();
        return;
    }
    int n = cuantas(), i = s->v.selected ? (int)s->v.cursor : s->actual;
    if (i >= n) i = n ? n - 1 : 0;
    u[0] = 0;
    if (m == M_COLA) {
        descarga d;
        int k = cola_pendientes();
        if (cola_mira(i, &d)) tarjeta(&d.c, 0, d.estado, d.error, d.parte); else { cosa c = {0}; copia(c.titulo, sizeof c.titulo, _("No hay descargas")); tarjeta(&c, 0, -1, NULL, 0); }
        if (n) snprintf(t, sizeof t, _("%d por bajar   *   Se guardan en la carpeta %s   *   Toca una para quitarla o repetirla"), k, biblio_raiz());
        else snprintf(t, sizeof t, _("Lo que bajes irá a la carpeta %s"), biblio_raiz());
    } else if (m == M_FICHA) {
        uint32_t h = biblio_huella(s->p.de.artista, s->p.de.titulo);
        int e = cola_estado(s->p.de.vid, h);
        descarga d = {0};
        for (int k = 0; e >= 0 && k < cola_n(); k++) { descarga q; if (cola_mira(k, &q) && q.h == h) d = q; }
        if ((e < 0 || e == D_HECHA) && biblio_tengo_h(h)) e = 100;
        tarjeta(&s->p.de, 0, e, d.error, d.parte);
        snprintf(t, sizeof t, muestra_estado() == MU_SUENA ? _("Suena un trozo de %s   *   Muestra de Deezer") : "%s   *   %s", s->p.de.titulo, s->p.de.artista);
    } else {
        if (n) tarjeta(&s->l->c[i], 0, estado_de(i), NULL, 0); else fondo_claro();
        if (!n && s->cargando) { cosa c = {0}; c.tipo = C_CANCION; copia(c.titulo, sizeof c.titulo, _("Un momento…")); tarjeta(&c, 0, -1, NULL, 0); }
        if (m == M_DISCO && s->l && n) snprintf(t, sizeof t, faltan() ? _("%s   *   %d canciones") : _("%s   *   %d canciones   *   Las tienes todas"), s->l->sub, n);
        else if (m == M_BUSCA) snprintf(t, sizeof t, _("YouTube Music   *   L y R: canciones o discos"));
        else if (m == M_LISTA) snprintf(t, sizeof t, _("%s   *   %d canciones"), s->p.de.artista[0] ? s->p.de.artista : "ListenBrainz", n);
        else if (m == M_LISTAS) snprintf(t, sizeof t, _("Listas que te hace ListenBrainz   *   Elige una para ver sus canciones"));
        else snprintf(t, sizeof t, _("%s   *   Elige una canción para bajarla o ver su disco"), lb_usuario);
    }
    char der[24] = "";
    if (n > 1) snprintf(der, sizeof der, "%d / %d", i + 1, n);
    cabecera(m == M_FICHA ? _("Canción") : s->titulo, der[0] ? der : NULL);
    franja(t);
    pie();
}

/* ---------------------------------------------------------------- dibujo: abajo */
static void barra_azul(void)
{
    const u32 a = C3(0x4E, 0x96, 0xF4), b = C3(0x22, 0x62, 0xD2), l = C3(0xA8, 0xCE, 0xFC);
    ui_rect(0, ABAJO + 1, 320, 28, a, a, b, b);
    ui_rect(0, ABAJO, 320, 1, l, l, l, l);
}
static void fila(rect r, int abajo, int i)
{
    pantalla *s = YO;
    descarga d;
    cosa *c;
    int e;
    if (s->p.modo == M_COLA) { if (!cola_mira(i, &d)) return; c = &d.c, e = d.estado == D_HECHA ? 100 : d.estado; }
    else c = &s->l->c[i], e = estado_de(i);
    float b = abajo ? 1 : 0, x = r.x + 47, der = r.x + r.w - 9;
    u32 tinta = abajo ? PRESS_INK : TILE_INK, gris = abajo ? PRESS_INK : MUTED;
    ui_face_plain(FACE_SET, r, abajo ? UI_DOWN : 0);
    const uint8_t *f = s->p.modo == M_DISCO ? NULL : portada_de(c->foto);
    if (s->p.modo == M_DISCO) { char n[8]; snprintf(n, sizeof n, "%d", c->pista); ui_text(n, r.x + 24, ui_baseline(r.y, r.h, 17) + b, 17, gris, UI_CENTER); }
    else if (f) ui_icon(f, r.x + 7, r.y + 6 + b, 32);
    else ui_sprite(c->tipo == C_ARTISTA ? ART_B_PERSONA : c->tipo == C_DISCO ? ART_B_DISCO : c->tipo == C_LISTA ? ART_B_LISTA : ART_B_NOTA, r.x + 11, r.y + 10 + b);
    if (e >= 0) { ui_sprite(e == 100 ? ART_R_BIEN : e == D_FALLO ? ART_R_MAL : ART_R_BAJA, der - 16, roundf(r.y + 14 + b)); der -= 21; }
    char t[24] = "";
    if (c->veces) copia(t, sizeof t, miles(c->veces));
    else if (s->p.modo == M_COLA && d.estado == D_BAJA) snprintf(t, sizeof t, "%d %%", d.parte);
    else if (c->segs && s->p.modo != M_ESCUCHAS) snprintf(t, sizeof t, "%d:%02d", c->segs / 60, c->segs % 60);
    if (t[0]) { ui_text(t, der, ui_baseline(r.y, r.h, 13) + b, 13, gris, UI_RIGHT); der -= ui_text_width(t, 13) + 8; }
    const char *sub = s->p.modo == M_COLA && d.estado == D_FALLO ? d.error : c->tipo == C_ARTISTA ? "" : c->artista;
    if (!sub[0]) { ui_text_fit(c->titulo, x, ui_baseline(r.y, r.h, 15) + b, der - x, 15, tinta, UI_LEFT, 0); return; }
    ui_text_fit(c->titulo, x, ui_baseline(r.y + 4, 19, 15) + b, der - x, 15, tinta, UI_LEFT, 0);
    ui_text_fit(sub, x, ui_baseline(r.y + 23, 15, 12) + b, der - x, 12, gris, UI_LEFT, 0);
}
static void pestanas(int abajo)
{
    const char *const t[2][3] = {{_("Canciones"), _("Discos"), ""}, {_("Artistas"), _("Discos"), _("Canciones")}};
    int mas = YO->p.modo == M_MAS;
    const u32 a = UI_COLOR(SC(COL_BOT_BG_A)), z = C2D_Color32(0, 0, 0, 0), s = C2D_Color32(0x5A, 0x50, 0x40, 60);
    ui_rect(0, 0, 320, PEST_H, a, a, a, a);
    ui_rect(0, PEST_H, 320, 3, s, s, z, z);
    for (int i = 0; i < 2 + mas; i++) {
        rect r = pest_rect(i);
        if (YO->p.clase == i) {
            const u32 c = C3(0x44, 0x8C, 0xF0), d = C3(0x22, 0x62, 0xD2);
            ui_rect(r.x + 1, r.y, r.w - 2, r.h, c, c, d, d), ui_rect(r.x, r.y + 1, r.w, r.h - 2, c, c, d, d);
        } else {
            const u32 c = abajo == T_PEST + i ? C3(0xC6, 0xDA, 0xF4) : C3(0xFB, 0xF9, 0xF4), d = C3(0xD9, 0xD3, 0xC6);
            ui_rect(r.x + 1, r.y, r.w - 2, r.h, c, c, d, d), ui_rect(r.x, r.y + 1, r.w, r.h - 2, c, c, d, d);
        }
        ui_text(t[mas][i], r.x + r.w / 2, ui_baseline(r.y, r.h, 14), 14, YO->p.clase == i ? C3(255, 255, 255) : TILE_INK, UI_CENTER);
    }
}
static void dibuja_abajo(void)
{
    const char *const tm[] = {_("Escuchas"), _("Más oído"), _("Para ti"), _("Buscar música"), _("Descargas")};
    static const int im[] = {ART_M_ESCUCHAS, ART_M_BARRAS, ART_M_PARA_TI, ART_M_BUSCA, ART_M_BAJA};
    int bajo = touch_held(&toque, ahora), m = YO->p.modo;
    rect sel = {0};
    int radio = ROW_R;
    if (m == M_MENU) {
        for (int i = 0; i < 5; i++) {
            char t[40];
            copia(t, sizeof t, tm[i]);
            if (i == 4 && cola_pendientes()) snprintf(t, sizeof t, _("Descargas (%d)"), cola_pendientes());
            ui_tile(i < 3 ? FACE_TILE : FACE_DTILE, menu_rect(i), bajo == i ? UI_DOWN : 0, im[i], t, i < 3 ? 14 : 15, 17, 5, TILE_INK);
        }
        if (con_cursor) sel = menu_rect(en_menu), radio = 16;
    } else if (m == M_FICHA) {
        const cosa *c = &YO->p.de;
        char mas[180];
        snprintf(mas, sizeof mas, _("Más de %.140s"), c->artista);
        int mu = muestra_estado();
        const char *t[] = {_("Bajar esta canción"), mu == MU_BUSCA ? _("Buscando un trozo…") : mu == MU_SUENA ? _("Parar") : mu == MU_NO ? _("No hay trozo para escuchar") : _("Escuchar un trozo"), _("Ver el disco entero"), mas};
        const int ic[] = {ART_R_BAJA, ART_B_NOTA, ART_B_DISCO, ART_B_PERSONA};
        ui_go(ficha_rect(0), bajo == 0 ? UI_DOWN : 0, ART_DOWNLOAD, t[0]);
        for (int i = 1; i < 4; i++) ui_wide(FACE_WIDE, ficha_rect(i), bajo == i ? UI_DOWN : i == 2 && !c->disco[0] && !c->ficha[0] ? UI_OFF : 0, ic[i], t[i], 16, 10, TILE_INK);
        if (con_cursor) sel = ficha_rect(en_ficha), radio = 16;
    } else {
        scroll_shape s = forma();
        scroll_view *v = &YO->v;
        for (size_t i = 0; i < s.count; i++) {
            rect r = fila_rect(&s, (int)i);
            if (r.y + r.h <= 0 || r.y >= ABAJO) continue;
            fila(r, bajo == (int)i, (int)i);
        }
        if (s.count) {
            float en, tam;
            scroll_thumb(&s, v, &en, &tam);
            ui_scrollbar((rect){BARRA_X, s.inset, SCROLL_W, ABAJO - 8 - s.inset}, en, tam, en_barra);
        }
        if (YO->cargando) ui_loader(m == M_LISTA && !strcmp(YO->p.de.ficha, "radio") ? _("Preparando tu lista…") : _("Cargando…"), NULL, 0, 1);
        else if (!s.count) ui_info_box(NULL, m == M_COLA ? _("Busca una canción o entra en una lista, y lo que elijas aparecerá aquí.") : YO->l ? YO->l->error : "", NULL, con_pest() ? PEST_H : 0, 0);
        if (con_pest()) pestanas(bajo);
        if (v->selected && s.count) { sel = fila_rect(&s, (int)v->cursor); if (sel.y + sel.h > ABAJO + 4) sel.w = 0; }
    }
    barra_azul();
    const char *d = derecha(), *iz = np > 1 ? _("Volver") : hay_sonido ? "3DS Sound" : _("Salir");
    int q = bajo == T_IZQ ? 0 : bajo == T_DER ? 1 : -1;
    if (d) ui_bar_y(iz, d, q); else ui_bar(np > 1 ? UI_KEY_B : UI_KEY_START, iz, q == 0);
    if (sel.w > 0 && !pop) ui_select(sel, radio);
    if (pop) {
        float a = ease_span(ahora, pop_en, 200);
        if (pop_cierra) a = 1 - a;
        guard_from(&guarda, ahora);
        if (pop_cierra && a <= 0) { pop = P_NADA; return; }
        int h = pop_cierra ? -1 : bajo == T_POP_IZQ ? 0 : bajo == T_POP_DER ? 1 : -1;
        ui_popup_draw(&pop_t, pop_dos ? _("Cancelar") : NULL, pop_si, h, pop_dos && foco.ring ? foco.at : -1, a);
    }
}

/* ---------------------------------------------------------------- */
#ifdef PRUEBA
/* sdmc:/guion.txt: líneas «ms tecla» o «ms x y», para manejarla sola en el emulador */
u32 guion(int *x, int *y, u32 *dura, u32 *sube)
{
    static struct { int ms, x, y; u32 k; } g[200];
    static int n = -1, i, fase;
    if (n < 0) {
        n = 0;
        FILE *f = fopen("sdmc:/guion.txt", "r");
        char l[80], a[16];
        while (f && n < 200 && fgets(l, sizeof l, f)) {
            static const struct { const char *n; u32 k; } t[] = {{"A", KEY_A}, {"B", KEY_B}, {"X", KEY_X}, {"Y", KEY_Y}, {"L", KEY_L}, {"R", KEY_R}, {"arriba", KEY_DUP}, {"abajo", KEY_DDOWN}, {"izq", KEY_DLEFT}, {"der", KEY_DRIGHT}, {"start", KEY_START}};
            if (sscanf(l, "%d %d %d", &g[n].ms, &g[n].x, &g[n].y) == 3) n++;
            else if (sscanf(l, "%d %15s", &g[n].ms, a) == 2) { for (unsigned j = 0; j < 11; j++) if (!strcmp(a, t[j].n)) g[n].k = t[j].k; n++; }
        }
        if (f) fclose(f);
    }
    if (i >= n || (int)(ahora - inicio) < g[i].ms) return 0;
    if (g[i].k) return g[i++].k;
    *x = g[i].x, *y = g[i].y;
    if (!fase) { fase = 1; *dura |= KEY_TOUCH; return KEY_TOUCH; }
    if ((int)(ahora - inicio) < g[i].ms + 150) { *dura |= KEY_TOUCH; return 0; }
    fase = 0, i++;
    *sube |= KEY_TOUCH;
    return 0;
}
#endif
static volatile int lee_sigue = 1;
static void lee_biblio(void *u) { (void)u; biblio_lee(&lee_sigue); }

int main(void)
{
    static hilo h_biblio;
    bool n = false;
    u8 m = CFG_MODEL_3DS;
    osSetSpeedupEnable(true);
    APT_CheckNew3DS(&n);
    es_new = n;
    if (R_SUCCEEDED(cfguInit())) { CFGU_GetSystemModel(&m); cfguExit(); }
    if (!es_new) APT_SetAppCpuTimeLimit(50);
#ifndef SIN_ANCHO                       /* Azahar no enseña bien los 800 puntos */
    ui_wide_want = m != CFG_MODEL_2DS;
#endif
    romfsInit();
    if (R_SUCCEEDED(amInit())) {
        AM_TitleEntry e;
        u64 id = SONIDO;
        hay_sonido = R_SUCCEEDED(AM_GetTitleInfo(MEDIATYPE_NAND, 1, &id, &e));
        amExit();
    }
    idioma_lee();
    ptmuInit();
    mkdir("sdmc:/3ds", 0777);
    mkdir("sdmc:/3ds/discoteca", 0777);
    ui_part(&ART_APP_PART);
    ui_init();
    ui_look(0, ART_SCHEME_SAND, GLASS_SHARD, PATTERN_BUBBLES);
    audio_init();
    audio_menu(-1);
    hidSetRepeatParameters(22, 6);
    toque.target = -1;
    ahora = abierta_en = inicio = rotulo_en = barras_en = osGetTime();
    int con_red = red_arranca("romfs:/ca.pem");
    if (con_red) {
        datos_inicia();
        muestra_inicia();
        cola_inicia(CASA);
        portadas_inicia();
    }
    hilo_abre(&h_biblio, lee_biblio, NULL, 48 * 1024, 6, -2);
    if (!con_red) { const char *const t[] = {_("La consola no puede usar la red."), _("Comprueba el wifi y vuelve a abrir la aplicación.")}; abre_ventana(P_SALIR, t, 2, 0, _("Cerrar")); }
    int terminadas = 0;
    while (aptMainLoop()) {
        ahora = osGetTime();
        if (!entrada()) break;
        if (con_red) {
            recibe();
            mira_tengo(YO);
            int q = cola_terminadas();
            if (q != terminadas) { terminadas = q; if (!cola_pendientes()) sfx(SFX_DONE); }
            aptSetSleepAllowed(!cola_pendientes());     /* con la tapa cerrada se sigue bajando */
        }
        if (YO->p.modo == M_COLA || YO->p.modo >= M_BUSCA) {
            scroll_shape s = forma();
            if (YO->v.cursor >= s.count) YO->v.cursor = s.count ? s.count - 1 : 0, YO->v.selected = YO->v.selected && s.count;
            scroll_frame(&s, &YO->v);
        }
        ui_begin(ease_span(ahora, abierta_en, TRANSITION_MS));
        ui_black(saliendo ? ease_span(ahora, saliendo, 260) : 1 - ease_span(ahora, inicio, 400));
        do {
            ui_top();
            if (con_red) dibuja_arriba();
            ui_bottom();
            dibuja_abajo();
        } while (ui_next_eye());
        ui_end();
    }
    lee_sigue = 0;
    hilo_cierra(&h_biblio);
    if (con_red) {
        muestra_termina();
        cola_termina();
        portadas_termina();
        datos_termina();
        red_termina();
    }
    if (saliendo && hay_sonido) aptSetChainloader(SONIDO, MEDIATYPE_NAND);  /* el salto se hace al terminar */
    audio_exit();
    ui_exit();
    ptmuExit();
    romfsExit();
    return 0;
}

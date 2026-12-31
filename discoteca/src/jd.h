/* Un JSON entero en memoria, para buscar por él. Los textos se quedan en el propio texto leído, ya sin escapes. */
#ifndef JD_H
#define JD_H
typedef struct jd { const char *clave, *s; struct jd *hijo, *sig; char tipo; } jd;    /* tipo: { [ " 0 (número o palabra) */
typedef struct jd_doc jd_doc;
jd_doc *jd_lee(char *texto);                    /* se queda con el texto (de malloc); NULL si no es JSON */
void jd_libera(jd_doc *d);
const jd *jd_raiz(const jd_doc *d);
const jd *jd_de(const jd *j, const char *ruta); /* "a.b.0.c"; NULL si no está */
const char *jd_s(const jd *j, const char *ruta);/* "" si no está o es null */
long long jd_n(const jd *j, const char *ruta);
/* llama con cada valor que tenga esa clave, a cualquier hondura; si devuelve 0 se acaba */
int jd_busca(const jd *j, const char *clave, int (*f)(const jd *, void *), void *u);
#endif

#pragma once
/* Textos en el idioma de la consola: espanyol, frances o ingles (cualquier otro). */
enum { ID_EN, ID_ES, ID_FR };
typedef struct {
    /* Panel: con la letra de la consola, admite acentos */
    const char *titulo, *min, *apagar, *si, *no, *queda, *quedan, *elige, *volver, *abriendo;
    /* Mensajes de Luma: su letra solo tiene ASCII y no parte las lineas */
    const char *diag, *off, *en, *falta, *t_off, *t_nuevo, *t_sigue, *t_cambia, *no_abre;
} Textos;
extern const Textos textos[3];
extern const Textos *T;
int idioma_de(int cfg);   /* del numero de idioma de la consola a ID_* */

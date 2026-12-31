/* Escuchar un trozo antes de bajar: los 30 s que Deezer ofrece en abierto. */
#ifndef MUESTRA_H
#define MUESTRA_H
enum { MU_NADA, MU_BUSCA, MU_SUENA, MU_NO };
void muestra_inicia(void);
void muestra_termina(void);
void muestra_pon(const char *artista, const char *titulo);
void muestra_para(void);
int muestra_estado(void);
#endif

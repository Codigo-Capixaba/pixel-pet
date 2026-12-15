/* Balão arredondado das skins (balao=suave no skin.ini): só a conta e os pixels, sem janela nem fonte. */
#ifndef BALAO_H
#define BALAO_H

#include <wchar.h>
#include "pet.h"

#define BALAO_FONTE 48

typedef struct {
    int suave;
    unsigned fundo, borda, texto, destaque; /* 0xRRGGBB */
    int tem_destaque;
    float raio, borda_px, fonte_pt, destaque_px;
    wchar_t fonte[BALAO_FONTE];     /* vazio = Segoe UI */
    char fonte_arquivo[64];         /* ttf ou otf na pasta da skin */
} BalaoEstilo;

typedef struct {
    float x0, y0, x1, y1, raio, borda, barra;
    float rabo_x0, rabo_x1, ponta_x, ponta_y;
    float sombra_dy, sombra_blur, sombra_a;
    int espelha, rabo;
} BalaoGeo;

BalaoEstilo balao_padrao(void);
/* c = o que vem depois de "balao" na chave; valor inválido fica no que estava */
void balao_chave(BalaoEstilo *b, const char *c, const char *v);
/* janela w x h pra um texto tw x th que começa em (tx, ty); k = dpi / 96; esc = px por pixel do sprite */
BalaoGeo suave_geo(const BalaoEstilo *e, int tw, int th, int esc, float k, int rabo, int *w, int *h, int *tx, int *ty);
/* BGRA pré-multiplicado em px, do tamanho que o balao_geo deu */
void suave_pintar(unsigned *px, int w, int h, const BalaoGeo *g, const BalaoEstilo *e);
/* põe a cobertura cob (cw x ch, 0 a 255) na cor, em (x, y), cortada em w x h */
void suave_texto(unsigned *px, int w, int h, const unsigned char *cob, int cw, int ch, int x, int y, unsigned cor);
/* dx, dy = a boca em relação ao meio dos pés, em px da tela: a ponta do rabicho cai nela, do outro lado se não couber */
Ret balao_na_boca(Ret corpo, int dx, int dy, int bw, int bh, int esc, Ret tela, int *esquerda);

#endif

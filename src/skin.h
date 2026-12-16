/* Skin externa: um personagem em quadros PNG numa pasta do usuário (skins\<pasta>\skin.ini e uma subpasta por animação).
   O formato é o mesmo da variante do Davi; chave que este pet não usa é ignorada. Só leitura, nada sai da pasta. */
#ifndef SKIN_H
#define SKIN_H

#include <wchar.h>
#include "balao.h"

typedef enum {
    SK_PARADO, SK_PISCAR, SK_ANDAR, SK_SENTADO, SK_ESPREGUICAR, SK_PENSANDO, SK_TRABALHANDO, SK_PEGO, SK_CAINDO,
    SK_POUSO, SK_DORMINDO, SK_CAMA, SK_ALMOCO, SK_PULO, SK_ESCALANDO, SK_CORRENDO, SK_CHUTANDO, SK_ACENO, SK_CARTA,
    SK_SOCO, SK_OUVINDO, SK_COSTAS, SK_TERMINANDO, N_SK
} SkPapel;

#define SKIN_NOME 64
#define SKIN_INI_MAX (64 * 1024)

typedef struct {
    int tem;
    char pasta[SKIN_NOME], arquivo[SKIN_NOME];           /* arquivo com um número: "andar_%03d.png" */
    char fone_pasta[SKIN_NOME], fone_arquivo[SKIN_NOME]; /* a pose com fone; vazio = não tem */
    int quadros, inicio, largura, altura, chao, loop, espelha;
    int volta; /* no loop, o quadro onde recomeça depois do primeiro giro (0 = do começo); o que vem antes é a abertura */
    int assento; /* sentado na borda: a linha que apoia na superfície, com as pernas abaixo dela; -1 = apoia os pés */
} SkinPapel;

typedef struct {
    wchar_t nome[48];
    int altura_px; /* altura do personagem em pé no PNG */
    int grade;     /* o A de grade=LxA: altura que a skin pede, em meios pixels do sprite; 0 = a dos bichos HD */
    int fps;       /* 10 ou 20 */
    int ritmo;     /* de cada 10 decisões, quantas são de agir; 0 = o padrão */
    BalaoEstilo balao;
    int fala[2];   /* a boca no PNG do parado, onde encosta a ponta do balão arredondado; -1 = do lado do pet */
    SkinPapel p[N_SK];
} Skin;

/* ---------- parte pura ---------- */

/* manifesto UTF-8; papel com erro fica de fora e usa a reserva. 0 = não serve (sem [skin] válida ou sem parado) */
int skin_ler(const char *txt, Skin *k);
/* quem desenha o papel: ele, ou a reserva que existe (no fim, o parado) */
SkPapel skin_escolher(const Skin *k, SkPapel p);
/* o quadro depois de ms no papel: em volta no loop, parado no último sem ele */
int skin_quadro(const SkinPapel *p, int fps, unsigned long long ms);
/* "pasta\arquivo" do quadro; 0 = não coube ou não tem */
int skin_arquivo(const SkinPapel *p, int fone, int quadro, char *out, int max);

#define SKIN_ALT     19 /* altura em pé do Jinbe e do Shih Tzu, em pixels do sprite: a de quem não tem grade */
#define SKIN_ALT_MAX 96
/* altura em pé na tela, com esc px por pixel do sprite e pct% de ajuste da pessoa */
int skin_altura(const Skin *k, int esc, int pct);
/* quanto o maior quadro passa do meio pro lado e dos pés pra cima, com alt px em pé */
void skin_alcance(const Skin *k, int alt, int *lado, int *cima);
/* quanto o papel desce pra apoiar o assento, e o máximo que algum papel com assento pinta abaixo da superfície */
int skin_assento(const SkinPapel *p, int altura_px, int alt);
int skin_abaixo(const Skin *k, int alt);

/* ---------- leitura e desenho ---------- */

/* abre a skin da pasta e confere o primeiro quadro; NULL = não serve */
typedef struct SkinAberta SkinAberta;
SkinAberta *skin_abrir(const wchar_t *dir);
void skin_fechar(SkinAberta *s);
const Skin *skin_info(const SkinAberta *s);
const wchar_t *skin_pasta(const SkinAberta *s);
int skin_tem(const SkinAberta *s, SkPapel p); /* o papel mesmo, sem reserva */
/* desenha com os pés em (cx, pes) e alt px de altura em pé; novo = o pet acabou de entrar no estado (o papel sem loop
   recomeça); 0 = não deu (quem chama desenha o bicho de sempre) */
int skin_desenhar(SkinAberta *s, SkPapel p, int fone, int espelhar, int novo, unsigned long long agora_ms, int alt,
                  unsigned *dst, int dw, int dh, int cx, int pes);
int skin_desce(const SkinAberta *s); /* quanto o último desenho desceu pelo assento */
int skin_descendo(const SkinAberta *s); /* ainda falta descer ou subir: o próximo quadro não pode esperar */
/* o parado num ícone s x s (BGRA direto), cinza quando desligado */
int skin_icone(SkinAberta *s, unsigned *dst, int lado, int ligado);

#endif

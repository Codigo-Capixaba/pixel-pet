/* Sprites em alta definição (PNGs embutidos decodificados via GDI+ nativo do Windows).
   Quem não usa bicho HD não carrega nada em RAM; cada quadro é decodificado sob demanda e
   mantido já redimensionado na escala atual (esc), em BGRA pré-multiplicado (UpdateLayeredWindow). */
#ifndef HD_H
#define HD_H

#include <stddef.h>

/* Caixa lógica de um quadro HD em "unidades de sprite" (o pet pixel art é 20x16).
   24x20 = 2 unidades extras em cada lado e 4 no topo (orelhas, fone, pata alta), pés sempre na base. */
#define HD_UW 24
#define HD_UH 20
#define HD_SPR_W 20
#define HD_SPR_H 16
#define HD_N_POSES 20
#define HD_P_PARADO 0
#define HD_PNG_MAX 2048
/* poses que só bicho HD pode ter, depois das de bichos.h; sem elas, a rotina e os avisos usam as de sempre */
enum { HD_CAMA = HD_N_POSES, HD_ALMOCO, HD_CARTA, HD_SOCO, HD_ESPREGUICAR, HD_COSTAS, HD_N_TODAS };

/* Índice do bicho HD pelo nome (mesmo Bicho.nome de bichos.h), ou -1 se o bicho é pixel art. */
int  hd_id_por_nome(const wchar_t *nome);

/* Quantidade de quadros HD para (id, pose, fone); 0 se não houver (cai no pixel art). */
int  hd_nquadros(int id, int pose, int fone);

/* Quantos px um bicho ampliado (Bender) passa da altura dos outros HD; 0 nos demais e em quem não é HD. */
int  hd_sobra(int id, int esc);

/* Desenha o quadro (id, pose, idx, fone) em dst (dw x dh, BGRA pré-multiplicado), ancorado no
   retângulo do pet (x0, y0, 20*esc x 16*esc). giro: 0..3 quartos de volta horários.
   Retorna 1 se desenhou, 0 se falhou (chamador faz fallback pro pixel art). */
int  hd_desenhar(int id, int pose, int idx, int fone, int giro, int espelhar,
                 unsigned *dst, int dw, int dh, int x0, int y0, int esc);

/* Desenha o retrato HD (parado quadro 0) num ícone quadrado s x s (BGRA reto, não pré-multiplicado).
   ligado=0 aplica o mesmo cinza apagado da bandeja. Retorna 1 se desenhou. */
int  hd_desenhar_icone(int id, unsigned *dst, int s, int ligado);

/* Peças usadas também pelas skins externas (skin.c): PNG da memória em BGRA pré-multiplicado (malloc; NULL se não
   abriu), escala, mistura de um pixel e ícone a partir de um quadro qualquer. */
unsigned *hd_decodificar(const unsigned char *dados, unsigned len, int *ow, int *oh);
unsigned *hd_redimensionar(const unsigned *src, int sw, int sh, int dw, int dh);
unsigned  hd_misturar(unsigned dst, unsigned src);
int       hd_icone(const unsigned *raw, int sw, int sh, unsigned *dst, int s, int ligado);

/* Libera cache e encerra GDI+. */
void hd_soltar(void);   /* o cache desta thread; cada uma tem o seu */
void hd_encerrar(void); /* o cache e o GDI+, sem mais ninguém desenhando */

#endif

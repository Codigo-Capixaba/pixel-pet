#ifndef PET_H
#define PET_H

typedef struct { int l, t, r, b; } Ret;

/* área útil de cada monitor (sem a barra de tarefas), em pixels físicos */
#define MAX_TELAS 8
typedef struct { Ret r[MAX_TELAS]; int n; } Telas;

typedef enum {
    E_PARADO, E_ANDANDO, E_SENTADO, E_DORMINDO, E_PEGO, E_CAINDO, E_POUSO,
    E_PENSANDO, E_PULO, E_ACENO, E_TRABALHANDO, E_ESCALANDO, E_OUVINDO,
    E_CORRENDO, E_CHUTANDO
} Estado;

/* x,y = canto superior esquerdo do corpo na tela; w,h = tamanho do corpo já escalado. */
typedef struct {
    float x, y, vx, vy;
    int w, h, dir;
    Estado est;
    int ticks, tempo_estado, duracao;
    int trabalhando, musica;
    int bola, chutes, limite; /* bola ligada no menu; chutes até cansar */
} Pet;

typedef enum { BOLA_PARADA, BOLA_MOVENDO, BOLA_PEGA } EstadoBola;
typedef struct { float x, y, vx, vy; int d; EstadoBola est; } Bola;

/* som contínuo vira "música"; plim curto e pausa curta entre faixas não contam */
typedef struct { int com_som, silencio, ativo; } DetectorMusica;
#define LIMIAR_SOM      0.01f
#define LEITURAS_LIGA   3
#define LEITURAS_DESLIGA 5
#define DANCA_MIN 30  /* dancinha: 3 a 7 s, depois segue a vida de fone */
#define DANCA_VAR 40

#define GRAVIDADE   4.0f
#define VY_MAX      60.0f
#define VEL_ANDAR   2.0f
#define QUIQUE      0.6f  /* fração do vx que sobra ao bater na borda */
#define ATRITO_AR   0.99f
#define VEL_ESCALAR 4.0f
#define CHANCE_ESCALAR 40  /* % de vezes que encara a parede em vez de virar */
#define EMPURRAO_PAREDE 4.0f
#define VEL_CORRER  5.0f
#define CHANCE_BOLA 6     /* em 10: com bola ligada, quantas decisões viram brincadeira */
#define TEMPO_CHUTE 4
#define TEMPO_CORRIDA 300 /* desiste se não alcançar em 30 s */

#define BOLA_GRAVIDADE 2.5f
#define BOLA_QUIQUE    0.55f /* fração do vy que sobra ao bater no chão */
#define BOLA_PAREDE    0.8f
#define BOLA_ATRITO    0.9f  /* rolando no chão */

int  tela_em(const Telas *t, int x, int y); /* índice da tela que contém o ponto, ou -1 */

/* janelas em ordem z (de cima para baixo), como EnumWindows entrega. Retorna o y do chão. */
int  superficie_abaixo(int x_centro, int y_pes, const Ret *janelas, int n, const Telas *t);

void pet_init(Pet *p, int w, int h, float x, float y);
void pet_tick(Pet *p, int chao_y, const Telas *t, unsigned (*rnd)(void));
void pet_decidir(Pet *p, unsigned (*rnd)(void)); /* timer lento: próxima ação quando parado */
void pet_clique(Pet *p, unsigned (*rnd)(void));
void pet_pegar(Pet *p);
void pet_soltar(Pet *p, const Telas *t, float vx, float vy); /* velocidade do arremesso, px/tick */
void pet_dormir(Pet *p);
void pet_acordar(Pet *p);
void pet_set_trabalhando(Pet *p, int ativo);
void pet_set_musica(Pet *p, int ativo);
int  pet_com_fone(const Pet *p); /* música tocando: fone em qualquer pose */
int  detector_musica(DetectorMusica *d, float pico); /* uma leitura por segundo */
int  pet_precisa_timer(const Pet *p); /* 0 = pode parar o timer rápido */

void bola_init(Bola *b, int d, float x, float y);
void bola_tick(Bola *b, int chao_y, const Telas *t);
void bola_pegar(Bola *b);
void bola_soltar(Bola *b, const Telas *t, float vx, float vy);
int  bola_precisa_timer(const Bola *b);
/* no timer rápido, depois de pet_tick e bola_tick: corre atrás e chuta */
/* você mexeu na bola: larga o que está fazendo (menos o trabalho) e vai brincar */
void pet_chamar_pra_bola(Pet *p, unsigned (*rnd)(void));
void pet_com_bola(Pet *p, Bola *b, const Telas *t, unsigned (*rnd)(void));

#endif

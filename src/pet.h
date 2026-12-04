#ifndef PET_H
#define PET_H

typedef struct { int l, t, r, b; } Ret;

/* área útil de cada monitor (sem a barra de tarefas), em pixels físicos */
#define MAX_TELAS 8
typedef struct { Ret r[MAX_TELAS]; int n; } Telas;

typedef enum {
    E_PARADO, E_ANDANDO, E_SENTADO, E_DORMINDO, E_PEGO, E_CAINDO, E_POUSO,
    E_PENSANDO, E_PULO, E_ACENO, E_TRABALHANDO, E_ESCALANDO, E_OUVINDO,
    E_CORRENDO, E_CHUTANDO, E_SALTO, E_ARREMESSO
} Estado;

/* Arremesso na cesta enquanto você digita. Medidas em pixels do sprite, iguais às do SPR_CESTA
   (sprites.h): aro nas linhas 14-15, rede até a 22, chão embaixo da linha 43. */
#define CESTA_SW 24
#define CESTA_SH 44
#define CESTA_ARO_Y  14   /* linha de cima do aro */
#define CESTA_REDE_Y 23   /* primeira linha abaixo da rede */
#define CESTA_ARO_CX 10   /* meio da boca do aro com a cesta à direita; espelhada, CESTA_SW - 10 */
#define CESTA_DIST    4   /* do pet até a cesta */
#define G_ARREMESSO  2.5f /* gravidade da bola: arco mais solto que o pulo do pet */
#define CHANCE_CESTA  6   /* em 10 entram; o resto bate no aro (três erros seguidos, nunca) */

/* fases: chão (INICIO, MIRA, FESTA) a 10 fps; ar (VOO, REDE, ARO, QUEDA, VOLTA) a 30 fps */
enum { ARR_INICIO, ARR_MIRA, ARR_VOO, ARR_REDE, ARR_ARO, ARR_QUEDA, ARR_FESTA, ARR_VOLTA };
/* papel de cada quadro: os N_ARQ primeiros são os do P_ARREMESSO (o Basquete desenha os seus);
   bicho sem eles usa as poses que já tem. ARQ_GIRO..+3 = girado 0°, 90°, 180°, 270° (horário). */
enum { ARQ_MIRA, ARQ_SOBE, ARQ_GIRO, ARQ_FESTA = ARQ_GIRO + 4, ARQ_ERROU = ARQ_FESTA + 2, N_ARQ,
       ARQ_PARADO = N_ARQ, ARQ_POUSO };
enum { CESTA_NORMAL, CESTA_REDE, CESTA_TORTA, N_CESTA }; /* quadros do SPR_CESTA */

typedef struct {
    Ret r;             /* a cesta na tela (vale fora da fase INICIO) */
    int lado;          /* 1 = cesta à direita do pet, -1 = à esquerda */
    int fase, t, n;    /* fase, ticks nela, quanto dura */
    float x0;          /* de onde ele arremessa */
    float xe, ye;      /* onde o voo termina: na boca do aro (ou no aro, se vai errar) */
    float y_sai;       /* rede: ele desce de ye até aqui */
    int chao;          /* y dos pés no chão da cesta */
    int acerta, curto; /* este entra?; erro curto (aro da frente) ou longo (aro de trás, na tabela) */
    int erros;         /* erros seguidos */
    int pulos;         /* quiques que faltam na volta */
    int tocou;         /* tick em que quicou no chão (quadro amassado) */
    int sem_lugar;     /* não coube cesta aqui: espera a próxima decisão ou ele mudar de lugar */
} Arremesso;

/* digitação sem ler tecla: o main passa, uma vez por segundo, se houve entrada (GetLastInputInfo,
   teclado ou mouse) desde a leitura anterior e quanto o cursor andou (px lógicos) */
typedef struct { int seguidas, paradas, ativo; } DetectorDigitacao;
#define DIGITA_LIGA     2  /* leituras seguidas com entrada e o cursor parado: entra (1 a 2 s) */
#define DIGITA_DESLIGA  4  /* leituras seguidas sem digitar: sai (3 a 4 s depois da última) */
#define CURSOR_TREMIDA  6  /* px: até isso o mouse conta como parado */
#define CURSOR_LONGE   60  /* px numa leitura: está usando o mouse, sai na hora */

/* escada de plataformas do evento de escalar; topo de cada r[i] é a superfície */
#define MAX_PLAT 6
typedef struct {
    Ret r[MAX_PLAT];
    int viva[MAX_PLAT];
    int n, atual; /* atual: plataforma onde ele está, -1 = chão */
    int ativa, espera;
    int pulou; /* já saiu do chão: cada pouso precisa ser no próximo degrau */
    int revelada; /* só aparecem até aqui: a próxima surge quando ele pousa */
} Escada;

/* x,y = canto superior esquerdo do corpo na tela; w,h = tamanho do corpo já escalado. */
typedef struct {
    float x, y, vx, vy;
    int w, h, dir;
    Estado est;
    int ticks, tempo_estado, duracao;
    int trabalhando, musica;
    int bola, chutes, limite; /* bola ligada no menu; chutes até cansar */
    int plataformas; /* ligadas no menu */
    int andar, escalar, dancar; /* ações ligadas no menu (pet_init liga) */
    int sono_pendente; /* mandaram dormir lá no alto: dorme ao pousar */
    Escada escada;
    int digitando, arremessar; /* você digitando; arremessar ligado no menu (pet_init liga) */
    int desligado;             /* Desligar na bandeja: escondido, ignora digitação, Claude e música */
    Arremesso arr;
    /* chão embaixo de (x, y_pes) com janelas e tábuas; o main liga. NULL (testes) = chão contínuo */
    int (*chao_em)(int x, int y_pes);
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
#define CHANCE_ESCALAR 80  /* % de vezes que encara a parede em vez de virar */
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

/* 3 a 6 plataformas em zigue-zague subindo a partir dos pés do pet; 0 se não couberem 3 */
int  escada_gerar(Escada *e, const Pet *p, const Telas *t, unsigned (*rnd)(void));
int  escada_visivel(const Escada *e, int i);   /* viva e já revelada */
int  escada_vivas(const Escada *e, Ret *out); /* copia as visíveis, em ordem; devolve quantas */
/* pulo balístico que pousa no meio do alvo, com os pés passando 1 altura acima dele */
void pet_saltar_para(Pet *p, const Ret *alvo);

/* plataformas que o usuário cria pelo menu; slots fixos pra janela de cada uma não trocar de índice */
#define MAX_PLAT_USUARIO 4
typedef struct {
    Ret r[MAX_PLAT_USUARIO];
    int viva[MAX_PLAT_USUARIO], idade[MAX_PLAT_USUARIO], relogio;
} PlatUsuario;
int  plat_criar(PlatUsuario *u, int cx, int cy, const Pet *p, const Telas *t); /* devolve o slot; cheio = troca a mais antiga */
void plat_remover(PlatUsuario *u, int i);
void plat_mover(PlatUsuario *u, int i, int l, int topo, const Telas *t, Pet *p); /* pet em cima vai junto */
int  plat_vivas(const PlatUsuario *u, Ret *out);
int  pet_em_cima(const Pet *p, const Ret *r);

/* tábua clicada racha em pedaços que caem, pousam, esperam e somem com fade */
#define MAX_CACOS 25
#define CACOS_POR_TABUA 5
#define CACO_PARADO_TICKS 30 /* 1 s a 30 fps */
#define CACO_FADE_TICKS 15
typedef struct {
    float x, y, vx, vy;
    int w, h, sx; /* sx: deslocamento da fatia dentro da tábua, pra desenhar */
    int viva, pousou, parado, ordem;
} Caco;
typedef struct { Caco c[MAX_CACOS]; int relogio; } Cacos;
void cacos_quebrar(Cacos *k, const Ret *tabua, int px, unsigned (*rnd)(void)); /* px: tamanho do pixel do sprite */
void caco_tick(Caco *c, int chao_y, const Telas *t);
int  caco_alpha(const Caco *c); /* 255 até o fade começar */
int  cacos_ativos(const Cacos *k);

void pet_init(Pet *p, int w, int h, float x, float y);
void pet_tick(Pet *p, int chao_y, const Telas *t, unsigned (*rnd)(void));
void pet_decidir(Pet *p, const Telas *t, unsigned (*rnd)(void)); /* timer lento: próxima ação quando parado */
void escada_encerrar(Pet *p);               /* todas as plataformas somem */
void pet_plataforma_clicada(Pet *p, int i); /* some a i; se é a dele ou a próxima, acaba o evento */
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
int  pet_no_ar(const Pet *p);         /* caindo, saltando ou no voo do arremesso: física a 30 fps */

int  detector_digitacao(DetectorDigitacao *d, int entrada, int mexeu); /* uma leitura por segundo */
/* digitando vence o notebook e a bola; arrasto vence tudo; dormindo, acorda pela lógica do sono */
void pet_set_digitando(Pet *p, int ativo);
int  pet_cesta_visivel(const Pet *p);
int  cesta_quadro(const Pet *p);      /* CESTA_* */
int  arremesso_quadro(const Pet *p);  /* ARQ_* */

void pet_desligar(Pet *p);              /* larga trabalho, música, digitação e escada */
void pet_ligar(Pet *p, const Telas *t); /* volta caindo de onde estava */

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

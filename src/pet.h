#ifndef PET_H
#define PET_H

typedef struct { int l, t, r, b; } Ret;

/* área útil de cada monitor (sem a barra de tarefas), em pixels físicos */
#define MAX_TELAS 8
typedef struct { Ret r[MAX_TELAS]; int n; } Telas;

typedef enum {
    E_PARADO, E_ANDANDO, E_SENTADO, E_DORMINDO, E_PEGO, E_CAINDO, E_POUSO,
    E_PENSANDO, E_PULO, E_ACENO, E_TRABALHANDO, E_ESCALANDO, E_OUVINDO,
    E_CORRENDO, E_CHUTANDO, E_SALTO,
    /* vôlei: pega a bola, levanta, joga pro alto, corre e salta pro saque viagem */
    E_SEGURANDO, E_LANCANDO, E_APROXIMANDO, E_SAQUE,
    E_IMPULSO /* agacha pra saltar: entre a corrida e o E_SAQUE */
} Estado;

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
    int bola, chutes, limite; /* bola ligada no menu; chutes (ou saques) até cansar */
    int volei; /* a bola é de vôlei: em vez de chutar, saca */
    int bateu; /* no saque: tempo_estado+1 do golpe na bola, 0 = ainda não */
    int sacou; /* pousou de um saque: no fim do pouso volta pra bola */
    float cabeca_dx; /* centro da cabeça à frente do centro do corpo, px (de lado fica na ponta; o main põe) */
    int plataformas; /* ligadas no menu */
    int andar, escalar, dancar; /* ações ligadas no menu (pet_init liga) */
    int amigo; float amigo_x; /* boneco de um colega na tela: x do centro dele (main atualiza) */
    int seguindo; /* anda até o colega e acena; vale só durante o E_ANDANDO que começou assim */
    int sono_pendente; /* mandaram dormir lá no alto: dorme ao pousar */
    int na_tabua; Ret tabua; /* em cima de plataforma do usuário: não sai dela andando nem escala */
    Escada escada;
} Pet;

/* BOLA_NA_MAO: o pet segura; a física para e quem posiciona a bola é o pet_com_bola */
typedef enum { BOLA_PARADA, BOLA_MOVENDO, BOLA_PEGA, BOLA_NA_MAO } EstadoBola;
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

/* Vôlei. Do pegar ao pouso do saque o main roda o pet a 30 fps, junto com a bola, então os
   tempos abaixo são em ticks de 33 ms. Distâncias em frações do tamanho do pet. */
#define TEMPO_PEGAR      9   /* agachado pegando a bola do chão */
#define TEMPO_LEVANTAR   12  /* bola subindo até em cima da cabeça, e um respiro lá */
#define TEMPO_LANCAR     6   /* braços no alto depois de soltar a bola */
#define LANCE_ALTURA     3.0f /* x altura do pet: quanto a bola sobe acima das mãos */
#define LANCE_FRENTE     16   /* vx da bola = largura / isto: "um pouco pra frente" */
#define APROX_PASSO      14   /* corrida: largura / isto por tick */
#define SAQUE_ALTURA     0.9f /* x altura do pet: altura do salto */
#define SAQUE_FORCA      4    /* vx da bola no golpe = largura / isto (+ sorteio) */
#define TEMPO_IMPULSO    4    /* agachado antes de saltar */
#define TEMPO_SUBINDO    2    /* braços pro alto saindo do chão; depois arma o golpe */
#define TEMPO_CORTADA    4    /* braço esticado depois do golpe; depois desce na frente */
#define TEMPO_APROX_MAX  60   /* 2 s correndo sem achar o tempo do salto: desiste */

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
/* pet em cima vai junto; puxão rápido (vx,vy da tábua em px/tick) tira a tábua de baixo e ele cai */
#define PUXAO_RAPIDO 1.0f /* fração da largura do pet por tick */
void plat_mover(PlatUsuario *u, int i, int l, int topo, const Telas *t, Pet *p, float vx, float vy);
int  plat_vivas(const PlatUsuario *u, Ret *out);
int  pet_em_cima(const Pet *p, const Ret *r);
void pet_ver_tabua(Pet *p, const PlatUsuario *u); /* antes de pet_tick e pet_decidir */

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
int  pet_pensar(Pet *p, int ticks); /* pensa à toa por ticks; 0 se está ocupado (não interrompe) */
void pet_soltar(Pet *p, const Telas *t, float vx, float vy); /* velocidade do arremesso, px/tick */
void pet_dormir(Pet *p);
void pet_acordar(Pet *p);
void pet_set_trabalhando(Pet *p, int ativo);
void pet_set_musica(Pet *p, int ativo);
int  pet_com_fone(const Pet *p); /* música tocando: fone em qualquer pose */
int  detector_musica(DetectorMusica *d, float pico); /* uma leitura por segundo */
int  pet_precisa_timer(const Pet *p); /* 0 = pode parar o timer rápido */

/* ~/.claude/sessions/<pid>.json: o Claude Code grava o estado da própria sessão */
typedef struct { unsigned long pid; unsigned long long inicio; int ocupado; } SessaoClaude;
int  sessao_claude_ler(const char *json, SessaoClaude *s); /* 0 se faltar pid ou status */

void bola_init(Bola *b, int d, float x, float y);
void bola_tick(Bola *b, int chao_y, const Telas *t);
void bola_pegar(Bola *b);
void bola_soltar(Bola *b, const Telas *t, float vx, float vy);
int  bola_precisa_timer(const Bola *b);
/* no timer rápido, depois de pet_tick e bola_tick: corre atrás e chuta */
/* você mexeu na bola: larga o que está fazendo (menos o trabalho) e vai brincar */
void pet_chamar_pra_bola(Pet *p, unsigned (*rnd)(void));
void pet_com_bola(Pet *p, Bola *b, const Telas *t, unsigned (*rnd)(void));
int  pet_sacando(const Pet *p); /* do pegar ao fim do salto: o main roda o pet a 30 fps */

#endif

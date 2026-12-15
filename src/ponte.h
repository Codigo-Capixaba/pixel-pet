/* Terceira Ponte: as 4 fotos das câmeras da Ceturb e a situação do trânsito nos dois sentidos (Google Routes API),
   num widget com dois modos: o completo (5: fotos em coluna e a ponte em pé ao lado) e o de bolso (3: duas linhas).
   Aqui fica só a parte pura (tabela das câmeras, corpo do pedido, leitura do JSON, polyline, trechos, classes, textos,
   cota, agenda, geometria e clique), sem windows.h e testada em tests/test_pet.c; a rede fica em ponte_net.c e a
   janela no ponte_tela.c. */
#ifndef PONTE_H
#define PONTE_H

#include "pet.h"

#define PONTE_HOST      "https://terceiraponte.ceturb.es.gov.br"
#define PONTE_ROTAS_URL "https://routes.googleapis.com/directions/v2:computeRoutes"
#define PONTE_MASCARA   "routes.duration,routes.staticDuration,routes.distanceMeters," \
                        "routes.travelAdvisory.speedReadingIntervals,routes.polyline.encodedPolyline"
#define PONTE_FOTO_W    640 /* a foto é reduzida pra isso ao decodificar (vem 1920x1080) */
#define PONTE_FOTO_H    360
#define PONTE_DIST_MIN  3500 /* rota fora disso não é o caminho (ponte + acessos, ~4,1 km): descarta */
#define PONTE_DIST_MAX  5000

/* os sentidos: S = Vitória -> V. Velha, N = V. Velha -> Vitória */
enum { PONTE_S, PONTE_N, N_SENTIDOS };
/* a situação (de um trecho ou de um sentido); a ordem é a de "pior" */
enum { PONTE_SEM, PONTE_LIVRE, PONTE_LENTO, PONTE_AGARRADO };
extern const unsigned PONTE_COR[4]; /* 0xRRGGBB de cada situação */
const char *ponte_nome_classe(int classe); /* UTF-8, minúsculo: "livre", "lento", "agarrado", "sem dados" */

/* as câmeras, na ordem da coluna (de cima = Vitória pra baixo = Vila Velha), pelo KM e sentido escritos na imagem */
enum { PONTE_KM0_N, PONTE_KM0_S, PONTE_KM3_N, PONTE_KM3_S, N_PONTE_CAMS };
typedef struct {
    const char *api;     /* o nome em /api/imagem/ */
    const char *legenda; /* UTF-8 */
    int sentido;         /* PONTE_S ou PONTE_N: a mão que colore a borda */
    int trecho;          /* 0, 1 ou 2, na ordem do caminho daquele sentido */
    int espelhar;        /* olha pra V. Velha: espelhada, pra esquerda ser rumo V. Velha como no desenho */
} PonteCam;
/* espelha na horizontal, no lugar (cada linha de w px ao contrário) */
void ponte_espelhar(unsigned *px, int w, int h);
extern const PonteCam PONTE_CAMS[N_PONTE_CAMS];

/* o corpo JSON do computeRoutes de um sentido; devolve o tamanho (0 = não coube) */
int ponte_corpo(int sentido, char *out, int max);

/* ---------- a resposta do Google ---------- */
#define PONTE_IV_MAX   64
#define PONTE_POLY_MAX 4096
enum { PONTE_V_NORMAL, PONTE_V_SLOW, PONTE_V_JAM };
typedef struct { int i0, i1, v; } PonteIntervalo; /* pontos [i0, i1) da polyline, velocidade PONTE_V_* */
typedef struct {
    int dist_m, dur_s, static_s;
    int niv;
    PonteIntervalo iv[PONTE_IV_MAX];
    char poly[PONTE_POLY_MAX]; /* encodedPolyline, desescapada */
    char status[40];           /* {"error":{"status":...}}: o status do Google ("RESOURCE_EXHAUSTED"...) */
    int codigo;                /* error.code */
} PonteRota;
/* lê a resposta (scanner mínimo: desescapa \\ \/ \" e \uXXXX; proto3 omite zeros: startPolylinePointIndex ausente
   = 0, speed ausente = NORMAL) */
enum { PONTE_P_INVALIDO, PONTE_P_OK, PONTE_P_ERRO, PONTE_P_SEM_ROTA };
int ponte_parse(const char *json, PonteRota *r);
/* o valor texto da chave no nível de cima do objeto ({"token":"..."}); devolve o tamanho, 0 = não tem ou não cabe */
int ponte_json_texto(const char *json, const char *chave, char *out, int max);
/* token JWT bom pra ir num cabeçalho: só [A-Za-z0-9-_.], de 20 a PONTE_TOKEN_MAX - 1 bytes */
#define PONTE_TOKEN_MAX 2048
int ponte_token_ok(const char *t);

/* polyline codificada (E5) -> pontos; devolve quantos (-1 = inválida ou não cabe) */
int ponte_polyline(const char *enc, double *lat, double *lng, int max);
/* a situação de cada terço do caminho: distância acumulada (equiretangular com cos(lat)); cada intervalo vira um
   segmento de distância e conta os metros SLOW e TRAFFIC_JAM em cada terço. Vermelho se JAM >= 25% do terço; senão
   amarelo se SLOW + JAM >= 25%; senão verde. 0 = sem pontos */
int ponte_trechos(const double *lat, const double *lng, int n, const PonteIntervalo *iv, int niv, int trecho[3]);
/* o sentido: o pior entre o pior trecho e r = duration/staticDuration (>= 2,0 agarrado; >= 1,4 lento) */
int ponte_classe_sentido(const int trecho[3], int dur_s, int static_s);

/* o resultado de um sentido, já classificado */
typedef struct {
    int classe;    /* PONTE_SEM = sem dados */
    int trecho[3];
    int dur_s, dist_m;
} PonteSentido;
/* parse + polyline + trechos + classe; fora de PONTE_DIST_MIN..MAX descarta. Devolve PONTE_P_* (OK só com dados) */
int ponte_resolver(const char *json, PonteSentido *s, char *status, int max);

/* ---------- textos (UTF-8) ---------- */
/* "Livre nos dois sentidos", "Lento sentido Vitória", "Agarrado sentido V. Velha" (só o pior, quando diferentes),
   "sem dados"; devolve a classe da bolinha (a pior) */
int  ponte_cabecalho(int classe_s, int classe_n, char *out, int max);
/* "4 min" (max(1, (s + 30) / 60)); s <= 0: "--" */
void ponte_tempo(int dur_s, char *out, int max);
/* a legenda da câmera, só o nome: "↓ rumo V. Velha"; parada: " · câmera parada" no fim. Sem a situação: a foto pega
   as duas mãos. Devolve o tamanho do nome (0 = câmera inválida) */
int  ponte_legenda(int cam, int parada, char *out, int max);

/* ---------- cota do Google (no próprio pet) ---------- */
#define PONTE_COTA_MAX 150 /* consultas por dia; cada atualização = 2 */
typedef struct { int dia, n; } PonteCota; /* dia = AAAAMMDD local da última reserva */
/* cabe mais quantas hoje? Dia novo zera; relógio voltando (hoje < dia) não zera */
int  ponte_cota_pode(const PonteCota *c, int hoje, int quantas);
/* reserva (antes de enviar; falha também conta) */
void ponte_cota_usar(PonteCota *c, int hoje, int quantas);
/* 429 / RESOURCE_EXHAUSTED: nada mais até o dia seguinte */
void ponte_cota_esgotar(PonteCota *c, int hoje);

/* ---------- agenda: o que pedir agora ---------- */
#define PONTE_J_FOTOS 1
#define PONTE_J_ROTAS 2
#define PONTE_FOTOS_S     60 /* [ponte] fotos_s= (mínimo 30) */
#define PONTE_FOTOS_MIN_S 30
#define PONTE_GOOGLE_MIN  10 /* [ponte] google_min= (mínimo 10) */
typedef struct {
    int modo;                   /* 0 = widget fechado; 3 ou 5 */
    int pausa;                  /* pet oculto, sessão bloqueada ou usuário longe */
    unsigned long long agora;   /* ms */
    unsigned long long fotos_t, rotas_t; /* ms do último pedido; 0 = nunca */
    int fotos_s, google_min;    /* da config (os mínimos são aplicados aqui) */
    int fotos_falhas, rotas_falhas;
    int fotos_pedindo, rotas_pedindo;
} PonteAgenda;
/* ms até poder pedir de novo: o intervalo, ou o recuo das falhas (1, 2, 4... min até 1 h) se for maior */
unsigned long long ponte_espera_ms(int intervalo_s, int falhas);
/* PONTE_J_FOTOS (só no modo 5) | PONTE_J_ROTAS (modo 5 ou 3) */
int ponte_agenda(const PonteAgenda *a);

/* ---------- o widget ---------- */
/* em px na dpi dada. O layout inteiro (fontes inclusive) escala com a largura lógica (a 96 dpi); a faixa da borda
   (de redimensionar), o raio e o ✕ só com a dpi */
#define PONTE_LARG5      430
#define PONTE_LARG5_MIN  215 /* metade do padrão (diminuir mais) */
#define PONTE_LARG5_MAX  860
#define PONTE_LARG3      330
#define PONTE_LARG3_MIN  165
#define PONTE_LARG3_MAX  660
typedef struct {
    int modo, larg, w, h, raio, borda;
    int fonte, fonte_peq;   /* altura dos caracteres em px: linhas / legendas e nomes */
    Ret xis;
    /* modo 5 */
    Ret cab[2];             /* as duas linhas do cabeçalho */
    int sep_y, sep_h;       /* a linha embaixo do cabeçalho */
    Ret moldura[N_PONTE_CAMS], foto[N_PONTE_CAMS], legenda[N_PONTE_CAMS]; /* moldura = foto + a borda (neutra) */
    Ret nome_cima, nome_baixo;
    Ret lado[2], meio;      /* as laterais brancas e a linha cinza do meio */
    Ret mao[N_SENTIDOS];    /* [PONTE_S] à esquerda (rumo V. Velha), [PONTE_N] à direita (rumo Vitória) */
    int ponto_x, ponto_y[2], ponto_r; /* as câmeras (perto do topo e da base) */
    /* modo 3 */
    Ret titulo, linha[N_SENTIDOS];
    int barra_w, barra_h, barra_gap;
} PonteGeo;
/* modo 5 ou 3 (outro vale 5); a largura nos limites do modo e, no 5, reduzida até a altura caber em alt_max
   (alt_max <= 0: sem limite) */
PonteGeo ponte_geo(int dpi, int modo, int largura, int alt_max);
/* o terço k (0..2) da mão, de cima pra baixo na ordem geográfica: rumo V. Velha começa em cima; rumo Vitória
   começa embaixo */
Ret  ponte_trecho_ret(const PonteGeo *g, int sentido, int trecho);
/* o que está no ponto: CAM_W_FORA, CAM_W_CORPO, CAM_W_FECHAR (com hover) ou CAM_W_BORDA | lados (camera.h) */
int  ponte_em(const PonteGeo *g, int x, int y, int hover);
/* arrastou a borda: a nova largura lógica, mantendo a proporção (a borda lateral manda na largura, a de cima/baixo
   na altura; no canto, a que mudou mais), nos limites do modo e cabendo em area; puxando a esquerda ou o topo, o
   lado oposto fica parado. lados = 0: só aplica os limites */
int  ponte_redim(int dpi, int modo, int larg0, int x0, int y0, int lados, int dx, int dy, Ret area, int *x, int *y);
/* soltou o botão: 1 = foi um clique (começou no corpo e andou até 4 px): alterna 5 <-> 3. Borda e ✕ nunca */
int  ponte_soltou(int em, int dx, int dy);
/* recorte "cover": o pedaço da foto (sw x sh) que preenche dw x dh sem distorcer, centrado */
Ret  ponte_recorte(int sw, int sh, int dw, int dh);

#endif

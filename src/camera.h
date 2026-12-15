/* Câmeras: a foto ao vivo de uma câmera pública do Clima ao Vivo, num widget e na "janela de casa" (o pet vai até
   uma janela com cortinas e fica de costas olhando a foto). Aqui fica só a parte pura (achar a URL assinada da foto
   na página, validade dela, geometria da janela e do widget, cortinas, onde pôr a janela, as fases do evento e quando
   ele pode ser sorteado), sem windows.h e testada em tests/test_pet.c; a rede fica em camera_net.c e os widgets no
   camera_tela.c. Só a foto (JPEG); o vídeo HLS fica de fora. */
#ifndef CAMERA_H
#define CAMERA_H

#include "pet.h"

#define CAM_HOST      "https://cavsnapshots.s3.amazonaws.com/" /* a foto só vem daqui */
#define CAM_URL_MAX   1024
#define CAM_FOLGA_S   120  /* a URL assinada vale até faltar isto pra ela vencer */
#define CAM_PARADA_S  600  /* foto com Last-Modified mais velho que isto: "câmera parada" */
#define CAM_FOTO_W    384  /* a foto da câmera (o JPEG de agora) */
#define CAM_FOTO_H    216

/* a ordem é a do menu e a do rodízio da janela de casa. As da Windy (link fixo, sem chave, JPEG 1920x1080 que muda a
   cada ~10 min) chegam reduzidas a no máximo CAM_HD_W x CAM_HD_H */
enum { CAM_VITORIA, CAM_NOROESTE, CAM_JABOUR, N_CAMERAS };
#define CAM_HD_W 1280
#define CAM_HD_H 720
typedef struct {
    int id;
    const char *nome;     /* UTF-8, no menu */
    const char *curto;    /* UTF-8, na linha de baixo do widget */
    const char *pagina;   /* a página pública da câmera (traz a URL assinada da foto); NULL = link fixo em foto */
    const char *marcador; /* pedaço do caminho da foto no S3 que só essa câmera tem */
    const char *foto;     /* link fixo da foto (Windy); NULL = pela página */
    const char *credito;  /* no rodapé (os termos da Windy pedem atribuição); NULL = sem */
    const char *secao;    /* seção do config.ini com x, y e largura do widget */
    int atualiza_s;       /* com o widget aberto, pede foto nova a cada isso (a foto da Windy muda a cada ~10 min) */
    int parada_s;         /* Last-Modified mais velho que isso: "câmera parada" */
    int larg_min, larg_max, larg_padrao; /* largura lógica da foto no widget (a 96 dpi) */
} Camera;
extern const Camera CAMERAS[N_CAMERAS];
/* a câmera da vez no rodízio da janela de casa: a partir de inicio, a primeira que não está em tentadas (bits 1 << k,
   as que já falharam neste evento); -1 = todas falharam */
int  cam_rodizio(int inicio, unsigned tentadas);
/* a foto HD reduzida pra caber em max_w x max_h sem mudar a proporção (nunca aumenta); 0 = tamanho inválido */
int  cam_reduzir(int w, int h, int max_w, int max_h, int *rw, int *rh);

/* a URL da foto na página: o texto entre aspas que tem o marcador logo depois de CAM_HOST, já desescapado
   (cam_desescapar). Sem controle, branco, aspas, < > nem \ e no máximo max - 1 bytes; a primeira que passa (outras
   câmeras na mesma página não têm o marcador). Devolve o tamanho; 0 = não achou */
int  cam_extrair_url(const char *html, const char *marcador, char *out, int max);
/* no lugar: & e &amp; viram &, \/ vira / e \\ vira \ (então \\u0026 não vira &). Devolve o tamanho */
int  cam_desescapar(char *s);
/* quando a URL assinada vence (X-Amz-Date + X-Amz-Expires), em segundos UTC desde 1970; 0 = não dá pra saber */
long long cam_url_expira(const char *url);
/* ainda dá pra usar: falta mais que folga segundos pra vencer */
int  cam_url_vale(long long expira, long long agora, int folga);
/* cabeçalho Last-Modified ("Mon, 14 Dec 2026 16:55:07 GMT") em segundos UTC; 0 = inválido */
long long cam_last_modified(const char *v);
/* foto parada há mais de CAM_PARADA_S (Last-Modified conhecido) */
int  cam_foto_parada(long long last_modified, long long agora);
/* o mesmo com o limite da câmera (CAMERAS[camera].parada_s) */
int  cam_parada(int camera, long long last_modified, long long agora);

/* ---------- janela de casa ---------- */
/* em px, com a origem no canto de cima da janela. cel = escala do pet. O vidro é a foto inteira (sem divisória) mais
   o maço de cada cortina aberta dos lados, pra elas não taparem a foto; foto = o miolo do vidro;
   em volta, contorno de 1 cel e moldura de 2 cel; embaixo, o parapeito, 1 cel mais largo de cada lado e 3 cel de
   altura. pes_y = topo do parapeito (o main põe essa linha na metade da altura do pet, que fica de pé no chão) */
#define CAM_CONTORNO 0xB9A888
#define CAM_MOLDURA  0xE8DCC8
#define CAM_CORTINA  0xC2603F
#define CAM_LISTRA   0xA84F33
typedef struct {
    int cel, w, h;
    Ret vidro, foto, moldura, parapeito; /* moldura = o retângulo de fora do contorno (sem o parapeito) */
    int pes_y;
} CamGeo;
CamGeo cam_janela_geo(int foto_w, int foto_h, int cel);
/* largura em px de cada cortina, a partir da borda do vidro. abertura 0 = fechadas (esq + dir cobrem o vidro todo,
   mesmo com largura ímpar); 1000 = abertas, cada uma no seu maço (o vão entre o vidro e a foto; sem foto, 15% do
   vidro, no mínimo 2 cel); no meio, linear */
void cam_cortinas(const CamGeo *g, int abertura, int *esq, int *dir);
/* cor do pano a x px da borda da cortina: listra escura a cada 3 cel */
unsigned cam_listra(int x, int cel);
/* onde pôr a janela no segmento de chão [seg_l, seg_r): do lado do pet com mais espaço, com o ponto de chegada (1/3
   do vidro, do lado de onde o pet vem) a uma largura de pet dele, sempre dentro do segmento. 0 = não cabe. x = canto
   esquerdo da janela; alvo_cx = onde o centro do pet fica */
int  cam_posicionar(int pet_cx, int pet_w, const CamGeo *g, int seg_l, int seg_r, int *x, int *alvo_cx);

/* fases do evento: aparece (fade 0,3 s), as cortinas abrem (1,2 s), o pet tem até 10 s pra chegar, olha 20 s, as
   cortinas fecham (1,2 s a partir de onde estiverem) e a janela some (fade 0,3 s). O pet sair da janela antes da hora
   fecha as cortinas */
typedef enum { CAM_INATIVO, CAM_ENTRANDO, CAM_ABRINDO, CAM_ABERTA, CAM_OLHANDO, CAM_FECHANDO, CAM_SAINDO } CamFase;
#define CAM_FADE_MS     300
#define CAM_CORTINA_MS  1200
#define CAM_CHEGAR_MS   10000
#define CAM_OLHAR_MS    20000
typedef struct {
    CamFase fase;
    long long t0;   /* ms em que a fase começou */
    int abertura;   /* 0..1000 */
    int de;         /* abertura (ou alpha, saindo) no começo da fase */
    int alpha;      /* 0..255 da janela inteira */
} CamEvento;
void cam_ev_iniciar(CamEvento *e, long long agora);
/* um passo: chegou = o pet está na janela; saiu = o pet foi embora (clique, arrasto, aviso...). 1 = mudou algo */
int  cam_ev_passo(CamEvento *e, long long agora, int chegou, int saiu);
int  cam_ev_precisa_timer(const CamEvento *e); /* 1 nas transições (fades e cortinas) */
/* ms (no relógio do evento) do próximo prazo enquanto espera o pet ou olha; 0 = nenhum */
long long cam_ev_prazo(const CamEvento *e);

/* condições pra sortear a janela (todas no momento do sorteio). O Claude trabalhando não impede:
   o pet larga o notebook, olha a janela e volta a digitar */
typedef struct {
    int ligada;        /* [pet] janela=1 */
    int evento;        /* já tem uma janela (ou um pedido de foto pra ela) em andamento */
    int livre;         /* rotina livre (nem noite nem almoço) */
    int oculto, pergunta, resposta, arrasto, jogo;
    int presente;      /* mexeu no PC nos últimos PRESENTE_S */
    int esperando, sentar_fixo, tabua, escada; /* do pet */
} CamCtx;
int  cam_pode_sortear(const CamCtx *c);
/* "Olhar a janela" do menu (ação manual): só o que impede de fato — outro evento, o pet oculto, arrastado, na tábua
   ou na escada. Ignora [pet] janela=, a rotina, a presença e o resto (o estado do pet o main confere depois) */
int  cam_pode_manual(const CamCtx *c);
/* segundos até a próxima janela: uniforme entre 5 e 40 min (r = sorteio); cada falha seguida dobra, até 2 h */
#define CAM_MIN_S  (5 * 60)
#define CAM_MAX_S  (40 * 60)
#define CAM_TETO_S (2 * 60 * 60)
int  cam_intervalo_s(unsigned r, int falhas);

/* ---------- widget ---------- */
/* em px na dpi dada: a foto em cima (largura lógica a 96 dpi, 16:9), a linha de baixo com o nome e a hora, o ✕ no
   canto da foto. A linha, as margens e a faixa da borda (de redimensionar) só escalam com a dpi */
#define CAM_LARG_MIN 208           /* foto 208x117 a 96 dpi */
#define CAM_LARG_MAX (4 * CAM_LARG_MIN)
typedef struct {
    int w, h, raio, larg, borda; /* larg = a largura lógica usada (nos limites); borda = a faixa de redimensionar */
    Ret foto, linha, xis;
} CamWidgetGeo;
CamWidgetGeo cam_widget_geo(int dpi, int largura);
/* o mesmo nos limites da câmera (larg_min, larg_max); cam_widget_geo = a da Enseada */
CamWidgetGeo cam_widget_geo_cam(int camera, int dpi, int largura);
/* fora, corpo (arrasta), ✕, ou a borda: CAM_W_BORDA | os lados (canto = dois lados) */
enum { CAM_W_FORA, CAM_W_CORPO, CAM_W_FECHAR, CAM_W_BORDA = 16 };
enum { CAM_LADO_ESQ = 1, CAM_LADO_DIR = 2, CAM_LADO_CIMA = 4, CAM_LADO_BAIXO = 8 };
/* o que está no ponto (x, y da janela): o ✕ só existe com o mouse em cima (hover). Na faixa da borda, o lado; perto
   da ponta de um lado (2 faixas) já é o canto */
int  cam_widget_em(const CamWidgetGeo *g, int x, int y, int hover);
/* arrastou os lados (bits CAM_LADO_*) dx, dy px a partir da janela (x0, y0) de largura lógica larg0: a nova largura
   lógica, mantendo 16:9 (a borda lateral manda na largura, a de cima/baixo na altura; no canto, a que mudou mais),
   entre CAM_LARG_MIN e CAM_LARG_MAX e com a janela inteira cabendo em area. Puxando a esquerda ou o topo, o lado
   oposto fica parado (x, y mudam). lados = 0: só aplica os limites */
int  cam_widget_redim(int dpi, int larg0, int x0, int y0, int lados, int dx, int dy, Ret area, int *x, int *y);
/* o mesmo nos limites da câmera; cam_widget_redim = a da Enseada */
int  cam_widget_redim_cam(int camera, int dpi, int larg0, int x0, int y0, int lados, int dx, int dy, Ret area, int *x,
                          int *y);
/* a janela (x, y, w, h) gravada ainda está numa tela: o centro dela em alguma; monitor que sumiu = 0 */
int  cam_pos_valida(const Telas *t, int x, int y, int w, int h);
/* traz a janela inteira pra dentro da tela onde está o centro (ou da mais próxima) */
void cam_prender(const Telas *t, int *x, int *y, int w, int h);

#endif

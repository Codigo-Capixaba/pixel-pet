#ifndef PET_H
#define PET_H

#include <stddef.h> /* wchar_t, pro texto dos balões */

typedef struct { int l, t, r, b; } Ret;
#define MAX_PLAT_USUARIO 4

/* área útil de cada monitor (sem a barra de tarefas), em pixels físicos; dpi de cada um (0 = não sei) */
#define MAX_TELAS 8
typedef struct { Ret r[MAX_TELAS]; int n; int dpi[MAX_TELAS]; } Telas;

/* E_ARREMESSO é a ação enquanto você digita: a cesta ou o raio, conforme Pet.acao. E_VOANDO é o voo
   de quem sobe voando (SUBIDA_VOO) no lugar da escada de plataformas */
typedef enum {
    E_PARADO, E_ANDANDO, E_SENTADO, E_DORMINDO, E_PEGO, E_CAINDO, E_POUSO,
    E_PENSANDO, E_PULO, E_ACENO, E_TRABALHANDO, E_ESCALANDO, E_OUVINDO,
    E_CORRENDO, E_CHUTANDO, E_SALTO, E_ARREMESSO, E_VOANDO,
    /* vôlei: pega a bola, levanta, joga pro alto, corre e salta pro saque viagem */
    E_SEGURANDO, E_LANCANDO, E_APROXIMANDO, E_SAQUE,
    E_IMPULSO, /* agacha pra saltar: entre a corrida e o E_SAQUE */
    E_JANELA,  /* de costas na janela de casa, olhando a foto; fica até pet_sair_janela ou um clique */
    E_ALMOCO,  /* sentado comendo, até pet_rotina ou um clique */
    E_STANDBY  /* quica pela tela como o logo do DVD, mudando de cor a cada batida, até um clique */
} Estado;

/* o que cada bicho faz enquanto você digita (Bicho.acao no bichos.h); 0 = cesta, o padrão */
enum { ACAO_CESTA, ACAO_RAIO, ACAO_ARROTO };
/* como cada bicho sobe no evento das plataformas (Bicho.subida no bichos.h); 0 = escada, o padrão */
enum { SUBIDA_ESCADA, SUBIDA_VOO };
/* efeitos de personalidade por bicho (Bicho.efeitos no bichos.h); 0 = padrão */
enum { EF_FUMACA = 1, EF_SONO_BINARIO = 2, EF_CLIQUE_BORDAO = 4 };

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
    int sem_lugar;     /* não coube cesta (ou o raio) aqui: espera a próxima decisão ou ele mudar de lugar */
} Arremesso;

/* Raio de energia enquanto você digita (bicho com ACAO_RAIO). Medidas em pixels do sprite: no quadro
   da mira a mão esticada encosta na borda do quadro, com a palma na linha RAIO_MAO_Y; o raio sai do
   pixel logo depois dela (coluna 20, ou -1 virado pra esquerda). */
#define RAIO_MAO_Y    10
#define RAIO_ALCANCE  80  /* até onde ele vai, se a tela deixar; senão explode na borda */
#define RAIO_MIN      24  /* menos espaço que isso dos dois lados: não atira daqui */
#define RAIO_VEL       5  /* pixels por tick, a 30 fps */
#define RAIO_CORPO    18  /* comprimento do raio atrás da ponta */
#define RAIO_EXPLOSAO 15  /* ticks da chuva de faíscas no fim */
#define RAIO_TICKS_CARGA 10 /* ticks (10 fps) erguendo a manopla e carregando a bola */
#define RAIO_RECUO     2  /* pixels que o tranco empurra ele pra trás (só se o chão continua) */
/* janela do raio em pixels do sprite: RAIO_ATRAS antes da boca (a bola da carga cobre a palma), o
   percurso e a explosão; RAIO_CIMA acima da linha da mão e RAIO_BAIXO abaixo, até a linha dos pés:
   as faíscas que caem param no chão dele (não descem por cima da barra de tarefas) */
#define RAIO_ATRAS     4
#define RAIO_EXPL_R   10
#define RAIO_CIMA     10
#define RAIO_BAIXO     5  /* 16 linhas do corpo - 1 - RAIO_MAO_Y */
#define RAIO_GW (RAIO_ATRAS + RAIO_ALCANCE + RAIO_EXPL_R + 1)
#define RAIO_GH (RAIO_CIMA + 1 + RAIO_BAIXO)

/* fases: INICIO, CARGA e PAUSA no chão a 10 fps; DISPARO (raio voando e explodindo) a 30 fps; LUTA é a
   luta com o Tór (Luta, abaixo), que só vem pelo Lutar agora do menu; WAKANDA é a Chegada em Wakanda
   (Wakanda, abaixo) e MARTELO a Cena do martelo (Martelo, abaixo), que só vêm pelo item de cada uma no menu:
   digitando, é sempre o raio */
enum { RAIO_INICIO, RAIO_CARGA, RAIO_DISPARO, RAIO_PAUSA, RAIO_LUTA, RAIO_WAKANDA, RAIO_MARTELO };
/* a cena pedida no menu (Pet.luta_pedida e Raio.cena): nenhuma, a luta com o Tór, a Chegada em Wakanda ou a
   Cena do martelo */
enum { CENA_NENHUMA, CENA_LUTA, CENA_WAKANDA, CENA_MARTELO };
/* papel de cada quadro: os N_RQ primeiros são os do P_RAIO (bichos.h); RQ_PARADO usa a pose parada */
enum { RQ_ERGUE, RQ_MIRA, RQ_MIRA_ACESO, RQ_DISPARO, RQ_TRANCO, RQ_PAUSA, N_RQ, RQ_PARADO = N_RQ };

typedef struct {
    int fase, t, n;      /* fase, ticks nela, quanto dura */
    int lado;            /* 1 = atira pra direita, -1 = pra esquerda */
    int boca_x, boca_y;  /* canto de cima, à esquerda, do primeiro pixel do raio, em px de tela */
    int alcance;         /* pixels do sprite até a explosão: RAIO_ALCANCE, ou até a borda da tela */
    int voo;             /* ticks até a ponta chegar no fim */
    int recuo, recuado;  /* pixels que o tranco empurra neste disparo; quanto ele está pra trás */
    int tiros;           /* disparos desde que começou a digitar: o primeiro sempre fala */
    unsigned semente;    /* das faíscas deste disparo */
    int bordao;          /* -1 calado; senão um sorteio (o main tira o resto pela quantidade de bordões) */
    int manual;          /* cena pedida no menu (Lutar agora: a luta, ou o raio quando ela não cabe): não
                            larga ao parar de digitar nem com a opção da digitação desmarcada */
    int cena;            /* CENA_*: qual cena o pedido manual tenta no primeiro tick (sem lugar, o raio) */
    int acerto, acerto_x; /* 1 = o raio para num outro pet (x de tela dele) e explode ali; 2 = já avisado */
} Raio;

/* Arroto de fogo enquanto você digita ou pelo menu (bicho com ACAO_ARROTO, ex.: Bender).
   Tudo no chão a 10 fps: INICIO (escolhe lado livre), CHAMA (pose P_ARREMESSO + bordão), PAUSA. */
enum { ARR_FOGO_INICIO, ARR_FOGO_CHAMA, ARR_FOGO_PAUSA };
#define ARROTO_T_INICIO  4  /* 0,4 s preparando */
#define ARROTO_T_CHAMA  18  /* 1,8 s soltando fogo */
#define ARROTO_T_PAUSA  24  /* 2,4 s pós-arroto manual */
#define ARROTO_T_ESPERA 50  /* 5,0 s entre arrotos enquanto digita */
typedef struct {
    int fase, t, n;
    int lado;    /* 1 = fogo pra direita, -1 = pra esquerda */
    int bordao;  /* -1 calado; senão sorteio em Bicho.bordoes[] */
    int manual;  /* pedido no menu "Arrotar fogo": termina após 1 arroto */
} Arroto;

/* Luta com o Tór (bicho com ACAO_RAIO): só sob demanda, pelo Lutar agora do menu (digitando, o Domm só
   dispara o raio). O Tór chega voando (atravessando o outro monitor, se há dois lado a lado; senão pelo lado da
   tela com mais espaço), para no ar e fala; ergue o martelo cheio de raios, caem raios nas telas inteiras e
   ele avança; o Domm levanta um dedo e a cabeça do martelo para na ponta dele, com o Tór
   congelado atrás, segurando; os raios seguem estalando no contato enquanto o Domm fala; acabou a fala,
   apagam, e um peteleco joga o Tór girando pra fora da tela (de volta pelo outro monitor, na travessia); o
   Domm faz pose de triunfo e volta ao
   normal. Medidas em pixels do sprite; o Tór tem o quadro do tamanho do bicho (20x16). */
#define LUTA_LONGE   28  /* do Domm até o Tór parado no ar, falando */
#define LUTA_ACIMA   12  /* parado no ar, o topo do quadro do Tór fica isso acima do topo do Domm */
/* contato: a face da cabeça do martelo (coluna TOR_FACE do quadro do Tór avançando, linhas TOR_MARTELO_Y
   +-1) encosta na ponta do indicador do Domm (coluna DEDO_X do quadro do dedo, linha DEDO_Y), com os
   dois quadros colados; virado pra esquerda, os dois espelham */
#define TOR_FACE      19
#define TOR_MARTELO_Y 11
#define DEDO_X        19 /* o contorno do dedo, na borda do quadro */
#define DEDO_Y         2
#define LUTA_PERTO_Y (TOR_MARTELO_Y - DEDO_Y) /* congelado, o topo do Tór fica isso acima do topo do Domm */
#define LUTA_BALAO   20  /* altura guardada acima do Tór pro balão (3 linhas no tamanho pequeno) */
/* grade dos efeitos (raios do martelo, faíscas do contato, rastro), em volta do quadro do Tór, sempre
   com ele virado pra direita (o main espelha): LUTA_MX dos lados, LUTA_MY acima, LUTA_MB abaixo */
#define LUTA_MX      10
#define LUTA_MY       7
#define LUTA_MB       3
#define LUTA_GW (LUTA_MX + 20 + LUTA_MX)
#define LUTA_GH (LUTA_MY + 16 + LUTA_MB)
/* duração das fases, em ticks: as falas, o martelo erguido e o triunfo a 10 fps; os voos e o impacto a
   30 fps (pet_30fps). A chegada e o peteleco dependem da distância. */
#define LUTA_T_FALA_TOR  40  /* 4 s: a frase dele é a mais comprida */
#define LUTA_T_ERGUE     10  /* 1 s */
#define LUTA_T_INVESTIDA 30  /* 1 s com os raios do céu: paira de martelo erguido e, nos últimos LUTA_T_AVANCO, avança */
#define LUTA_T_AVANCO    12  /* 0,4 s acelerando até o dedo */
#define LUTA_T_IMPACTO   15  /* 0,5 s, com o tremor nos 8 primeiros ticks */
#define LUTA_T_FALA_DOMM 36  /* 3,6 s */
#define LUTA_T_TRIUNFO   10  /* 1 s */
#define LUTA_T_CHEGADA_MIN 18 /* recuo (um monitor): entra pela borda da tela do Domm, 0,6 a 1,3 s (30 fps) */
#define LUTA_T_CHEGADA_MAX 40
#define LUTA_T_PETELECO_MAX 30 /* recuo: 1 s, some antes disso, rápido como um peteleco */
/* Travessia (dois monitores lado a lado, mesmo dpi): o Tór nasce fora da borda mais distante do outro
   monitor, cruza esse monitor inteiro, passa a divisa e para ao lado do Domm; no peteleco volta girando
   pelo mesmo caminho e some depois daquela borda. Duração pela distância: 2 a 2,5 s na ida (uns 2.500 px
   dão 2,2 s), 1,5 a 2 s na volta. O caminho fica sempre dentro da união das áreas de trabalho dos dois. */
#define LUTA_T_CRUZA_MIN  60
#define LUTA_T_CRUZA_MAX  75
#define LUTA_T_VOLTA_MIN  45
#define LUTA_T_VOLTA_MAX  60
#define LUTA_ARCO_IDA     16 /* arco leve da ida, em pixels do sprite (reduz se não couber) */
#define LUTA_ARCO_VOLTA   30 /* a volta é um lançamento: arco maior */
/* rede de segurança do main (vigiar_luta): a cena dura uns 13 s com um monitor e 14,5 a 15,5 s na travessia,
   no máximo ~22,5 s (bola rolando e os timers no passo de 15,625 ms do Windows); passou disso em tempo de
   relógio, aborta e limpa tudo */
#define LUTA_MAX_MS 25000

/* Raios do céu na investida: uma janela por cima da área de trabalho inteira (os dois monitores), com
   raios azuis e brancos descendo do topo de cada tela, recortados e com galhos, aparecendo e sumindo.
   Sem tinta de fundo e sem clarão: só os traços (finos, menos de 5% de qualquer pedaço da tela), e o
   desenho troca no máximo a cada TROVAO_TROCA_MS (o main conta o tempo), nunca a cada quadro. Somem no
   contato martelo-dedo, onde fica só o brilho local que já existia. */
#define TROVAO_TROCA_MS  100  /* entre um desenho e o próximo: 100 ms mais um tick (100 a 141 ms) */
#define TROVAO_CICLO       4  /* cada raio: desce, inteiro, apagando, some (em desenhos) */
#define TROVAO_FAIXA      96  /* uma faixa (um raio por vez) a cada 96 pixels do sprite de largura */
#define TROVAO_MAX_RAIOS  24
#define TROVAO_MAX_PX (3840 * 2160) /* janela maior que isso: só os monitores da cena, ou só o do Domm */
enum { TROVAO_DESCE, TROVAO_INTEIRO, TROVAO_APAGA, TROVAO_FORA };
enum { LT_CHEGADA, LT_FALA_TOR, LT_ERGUE, LT_INVESTIDA, LT_IMPACTO, LT_FALA_DOMM, LT_PETELECO, LT_TRIUNFO, N_LT };
/* quadros do Tór (TOR_Q no bichos.h, nessa ordem) */
enum { TQ_VOO, TQ_VOO2, TQ_FALA, TQ_ERGUE, TQ_ERGUE2, TQ_AVANCO, TQ_CONGELADO, TQ_ARREMESSADO, TQ_ARREMESSADO2, N_TQ };
/* quadros do Domm: os N_LQ primeiros são os do P_LUTA (bichos.h); LQ_BRACOS = braços cruzados do raio */
enum { LQ_DEDO, LQ_PETELECO, LQ_TRIUNFO, N_LQ, LQ_BRACOS = N_LQ };
enum { BALAO_NENHUM, BALAO_TOR, BALAO_DOMM }; /* quem está falando */

/* Caminho de um voo da travessia, pela fração e (0 a 1) do caminho em x: x vai de x0 a x1; a altura base
   é ya até a fração ea e yb a partir de eb, com uma curva suave entre as duas; o arco sobe arco px no meio */
typedef struct { float x0, x1, ya, yb, ea, eb, arco; } Trajeto;

typedef struct {
    int fase, t, n;       /* LT_*, ticks nela, quanto dura */
    int lado;             /* 1 = o Tór está à direita do Domm (e vem por esse lado), -1 = à esquerda */
    Ret tela;             /* área de trabalho do monitor do Domm */
    Ret palco[2];         /* onde a cena pode aparecer: o monitor do Domm e, na travessia, o outro; o main
                             corta a janela da luta na união deles */
    int npalco;
    int travessia;        /* 1 = o Tór vem do outro monitor (palco[1]) e volta pra ele */
    int dx, dy;           /* onde o Domm estava quando a luta começou (se ele mudar de lugar, ela acaba) */
    float tx, ty;         /* canto de cima, à esquerda, do quadro do Tór, em px de tela */
    float x0, y0, x1, y1; /* de onde até onde ele voa nesta fase */
    float vx, vy;         /* arremessado pelo peteleco (recuo) */
    Trajeto ida, volta;   /* a chegada (nos dois modos) e o peteleco da travessia */
    int n_ida, n_volta;   /* duração da chegada e do peteleco, em ticks (30 fps) */
    Ret ceu;              /* área dos raios da investida (vazia = sem raios) */
    Telas telas;          /* os monitores de quando a luta começou: os raios só descem dentro deles */
    unsigned semente;     /* dos raios e faíscas desta luta */
} Luta;

/* Chegada em Wakanda (bicho com ACAO_RAIO), só pelo item do menu (ou WM_COMMAND IDM_WAKANDA): um feixe de
   arco-íris cai longe do Domm (no meio do outro monitor, com dois lado a lado; senão na borda oposta do
   monitor dele), com impacto e raios do céu nos dois monitores; o Grut, o Tór de machado e o Roque aparecem no
   chão, virados pro Domm; o feixe some e, na pausa, o Roque dá um tiro pra cima e o Grut estica o galho; o
   Tór ergue o machado (raios do céu de novo), voa rente por cima do Domm (que se cobre com a capa), passa um
   pouco e volta pro grupo num arco alto; um feixe mais largo desce e leva os três pra cima. Sem balões. Os
   atores têm o quadro do tamanho do bicho (20x16); medidas em pixels do sprite. */
#define WK_IMPACTO_W  64 /* o impacto no chão (IMPACTO_Q no bichos.h): 64x12, base na última linha */
#define WK_IMPACTO_H  12
#define WK_FEIXE_W    64 /* largura da janela do feixe: a do impacto */
#define WK_ESTICA_CHEGA 2 /* cada coluna do FEIXE_REF (20) vira 2 na chegada (40 px de sprite) e 3 na saída (60) */
#define WK_ESTICA_SAI   3
#define WK_MARGEM      4 /* recuo: do impacto até a borda do monitor */
#define WK_LONGE      40 /* recuo: do impacto até o Domm, no mínimo */
#define WK_RENTE       2 /* na passagem, os pés do Tór passam isso acima da cabeça do Domm */
#define WK_ALEM       28 /* o Tór passa do Domm e para a isso dele (encolhe se o monitor acabar) */
#define WK_ARCO_VOLTA 48 /* a volta pro grupo é um arco alto (encolhe se não couber) */
#define WK_PULO        3 /* o pulinho do Tór com o machado erguido (1 a 3 pixels) */
#define WK_CAPA_PERTO 32 /* o Domm ergue a capa com o Tór a menos disso dele (passou e foi embora, baixa) */
#define WK_TROVAO_FAIXA 64 /* raios do céu mais juntos que os da luta (TROVAO_FAIXA) */
/* fases: as do feixe, dos voos e da subida a 30 fps; a pausa, o machado erguido e o pouso a 10 fps */
enum { WK_DESCE, WK_CHEGOU, WK_SOME, WK_PAUSA, WK_ERGUE, WK_IDA, WK_VOLTA, WK_POUSO, WK_DESCE2, WK_CHEGOU2, WK_SOBE,
       WK_SOME2, N_WK };
#define WK_T_DESCE   18 /* 0,6 s: o feixe desce até o chão */
#define WK_T_CHEGOU  30 /* 1 s: impacto e raios do céu; os três aparecem na metade */
#define WK_T_SOME    18 /* 0,6 s: o feixe afina e some */
#define WK_T_PAUSA   15 /* 1,5 s (10 fps): o tiro do Roque e o galho do Grut */
#define WK_T_ERGUE   12 /* 1,2 s (10 fps): machado erguido, raios do céu */
#define WK_T_IDA_MIN 54 /* 1,8 a 2,5 s, pela distância */
#define WK_T_IDA_MAX 75
#define WK_T_VOLTA   45 /* 1,5 s */
#define WK_T_POUSO   10 /* 1 s (10 fps) */
#define WK_T_DESCE2  18
#define WK_T_CHEGOU2 18
#define WK_T_SOBE    45 /* 1,5 s: os três sobem dentro do feixe, um depois do outro, e somem no alto */
#define WK_T_SOME2   18
/* rede de segurança do main (vigiar_luta): a cena dura 12,5 a 13,2 s, no máximo ~19,1 s (bola rolando e os
   timers no passo de 15,625 ms); passou disso em tempo de relógio, aborta e limpa tudo */
#define WAKANDA_MAX_MS 23000
/* os atores (uma janela pra cada) e os quadros de cada um (TORM_Q, ROQUE_Q e GRUT_Q no bichos.h, nessa ordem) */
enum { WKA_GRUT, WKA_TOR, WKA_ROQUE, N_WKA };
enum { TMQ_POUSADO, TMQ_ERGUE, TMQ_ERGUE2, TMQ_VOO, TMQ_VOO2, N_TMQ };
enum { ROQ_PARADO, ROQ_TIRO, ROQ_TIRO2, N_ROQ };
enum { GRQ_PARADO, GRQ_GALHO, GRQ_GALHO2, N_GRQ };

/* Caminho de um voo do Tór pela fração e (0 a 1) do caminho em x: x vai de x0 a x1; a altura base vai de ya
   pra yb entre as frações a0 e a1 e de yb pra yc entre b0 e b1 (curvas suaves), menos o arco (parábola) */
typedef struct { float x0, x1, ya, yb, yc, a0, a1, b0, b1, arco; } Rota;

typedef struct {
    int fase, t, n;       /* WK_*, ticks nela, quanto dura */
    int lado;             /* 1 = o grupo está à direita do Domm, -1 = à esquerda */
    int travessia;        /* 1 = o feixe cai no outro monitor (palco[1]); 0 = na borda do monitor do Domm */
    Ret tela;             /* área de trabalho do monitor do Domm */
    Ret palco[2];         /* onde a cena pode aparecer (o main corta as janelas na união) */
    int npalco;
    Ret alvo;             /* o monitor onde o feixe cai (o grupo fica no chão dele) */
    int dx, dy;           /* onde o Domm estava quando a cena começou (se ele mudar de lugar, ela acaba) */
    int fx, chao;         /* o meio do feixe (x de tela) e o chão do grupo (o fundo da área de trabalho) */
    Rota ida, volta;      /* a investida rente ao Domm e a volta pro grupo */
    int n_ida, n_volta;
    int capa;             /* o Domm está com a capa erguida */
    Ret ceu;              /* área dos raios do céu (vazia = sem raios) */
    Telas telas;          /* os monitores de quando a cena começou */
    unsigned semente;
} Wakanda;

/* Cena do martelo (bicho com ACAO_RAIO), só pelo item do menu (ou WM_COMMAND IDM_MARTELO): longe do Domm (no outro
   monitor, com dois lado a lado; senão na ponta oposta do monitor dele), um portal roxo abre e saem o Tanus e o Tór
   brigando; um soco joga o Tór num arco (o martelo voa da mão dele e cai mais longe) e o Tanus o prende no chão,
   empurrando o cabo do machado; o martelo treme no chão, levanta girando, acerta o queixo do Tanus (que solta o Tór)
   e volta num arco alto pra mão do Capitão Estrela, que chega correndo; o Tór, sentado: "Eu sabia!". O Capitão
   avança, troca golpes com o Tanus e ergue o martelo (raios do céu nos monitores, alguns no Tanus); um soco do Tanus
   o joga pra trás, ele recua correndo pra perto do Tór, que levanta, e o feixe da Wakanda leva os dois pra cima; o
   Tanus ri pro Domm e volta pelo portal, que fecha. O Domm assiste de braços cruzados (o RQ_PAUSA do P_RAIO), virado
   pra cena. Atores com o tamanho de pixel do bicho; o Tanus 30x24, o Capitão 24x16, o martelo 8x8, o portal 24x28
   (bases na última linha = chão). Medidas em pixels do sprite. */
#define TANUS_W    30
#define TANUS_H    24
#define CAP_W      24
#define MARTELO_T   8
#define PORTAL_W   24
#define PORTAL_H   28
/* As posições vão num eixo u que cresce pra longe do Domm (pixels do sprite, u = 0 na borda de perto da cena): cada
   valor é a borda do quadro mais perto do Domm. Na travessia o miolo da cena (0 a MT_U_FIM) fica centrado no outro
   monitor; no recuo, MT_U_FIM encosta (com MT_MARGEM) na borda do monitor do Domm do lado com mais espaço. */
#define MT_U_CAP        0  /* o Capitão pega o martelo aqui (e chega correndo de MT_CORRIDA mais perto do Domm) */
#define MT_CORRIDA     40
#define MT_U_MARTELO    6  /* o martelo caído */
#define MT_U_TANUS     45  /* o Tanus prendendo o Tór, virado pro Domm */
#define MT_ENCAIXE_X   23  /* o quadro do Tór preso fica 23 colunas à frente do quadro do Tanus e 8 linhas abaixo do */
#define MT_ENCAIXE_Y    8  /* topo dele (os dois no mesmo chão): a base da luva encosta na ponta do cabo do machado */
#define MT_TOR_W       20  /* o quadro do Tór (o do bicho, SPR_W do sprites.h) */
#define MT_U_TOR (MT_U_TANUS + TANUS_W - MT_ENCAIXE_X - MT_TOR_W) /* 32: o Tór caído, sentado e de pé */
#define MT_U_GOLPE     69  /* o Tanus depois do martelo (jogado pra trás) e na troca de golpes */
#define MT_U_SAI_TANUS 66  /* saindo do portal, o Tanus vem até aqui e o Tór (de frente pra ele) até MT_U_SAI_TOR */
#define MT_U_SAI_TOR   50
#define MT_U_PORTAL    86
#define MT_U_ENTRA     80  /* o Tanus some no portal aqui (e aparece daqui, no começo) */
#define MT_U_ENTRA_TOR 84
#define MT_U_FIM      110  /* a borda de fora do portal */
#define MT_U_CAP_TROCA 47  /* o Capitão na troca de golpes, colado no Tanus */
#define MT_U_CAP_EMPURRADO 36 /* até onde o soco joga o Capitão */
#define MT_U_CAP_FEIXE  8  /* o Capitão ao lado do Tór, no feixe */
#define MT_LONGE       16  /* recuo: do Domm até onde o Capitão aparece correndo, no mínimo */
#define MT_MARGEM       4  /* recuo: de MT_U_FIM até a borda do monitor */
#define MT_ARCO_TOR    24  /* o Tór jogado pelo soco */
#define MT_ARCO_SOLTA  36  /* o martelo saindo da mão do Tór */
#define MT_ARCO_VOA    12  /* o martelo indo pro Tanus */
#define MT_ARCO_VOLTA  40  /* a volta pra mão do Capitão: arco alto */
#define MT_RECUO_GOLPE 24  /* o Tanus jogado pra trás pelo martelo (MT_U_GOLPE - MT_U_TANUS) */
#define MT_SOBE_ATRASO  5  /* no feixe o Tór sobe primeiro e o Capitão logo depois */
/* fases: as dos voos, das corridas, do portal e do feixe a 30 fps; o empurrão, o martelo tremendo, o "Eu sabia!", a
   troca de golpes, os raios e a risada a 10 fps */
enum { MT_ABRE, MT_SAEM, MT_SOCO, MT_ARCO, MT_PRENDE, MT_EMPURRA, MT_TREME, MT_VOA, MT_VOLTA, MT_SABIA, MT_AVANCA, MT_TROCA,
       MT_RAIO, MT_EMPURRAO, MT_RECUA, MT_DESCE, MT_CHEGA, MT_SOBE, MT_SOME, MT_RI, MT_ENTRA, MT_FECHA, N_MT };
#define MT_T_ABRE     18 /* 0,6 s: o portal abre (ABRE1..3) */
#define MT_T_SAEM     12 /* 0,4 s: o Tanus e o Tór saem do portal, se atracando */
#define MT_T_SOCO     12 /* 0,4 s: o Tanus arma e solta o soco */
#define MT_T_ARCO     21 /* 0,7 s: o Tór voa num arco e cai; o martelo voa mais longe */
#define MT_T_PRENDE   12 /* 0,4 s: o Tanus avança até o Tór */
#define MT_T_EMPURRA  25 /* 2,5 s (10 fps): o Tanus prende o Tór no chão */
#define MT_T_TREME     8 /* 0,8 s (10 fps): o martelo treme e solta faíscas */
#define MT_T_VOA      18 /* 0,6 s: o martelo levanta girando e acerta o Tanus */
#define MT_T_VOLTA    27 /* 0,9 s: o Tanus vai pra trás; o martelo volta num arco e o Capitão chega correndo */
#define MT_T_SABIA    23 /* 2,3 s (10 fps): o Capitão com o martelo; o Tór surpreso e, sentado, "Eu sabia!" (2 s) */
#define MT_SABIA_FALA  3 /* o balão aparece neste tick da fase e fica até o fim dela */
#define MT_T_AVANCA   15 /* 0,5 s: o Capitão corre até o Tanus */
#define MT_T_TROCA    20 /* 2 s (10 fps): troca de golpes */
#define MT_T_RAIO     12 /* 1,2 s (10 fps): o martelo erguido, raios do céu */
#define MT_T_EMPURRAO 18 /* 0,6 s: o soco do Tanus joga o Capitão pra trás */
#define MT_T_RECUA    18 /* 0,6 s: o Capitão recua correndo; o Tór levanta */
#define MT_T_DESCE    15 /* 0,5 s: o feixe desce */
#define MT_T_CHEGA    15 /* 0,5 s: impacto */
#define MT_T_SOBE     36 /* 1,2 s: os dois sobem no feixe e somem no alto */
#define MT_T_SOME     15 /* 0,5 s: o feixe afina e some */
#define MT_T_RI       15 /* 1,5 s (10 fps): o Tanus ri, virado pro Domm */
#define MT_T_ENTRA    12 /* 0,4 s: o Tanus entra no portal */
#define MT_T_FECHA    18 /* 0,6 s: o portal fecha (ABRE3..1) e some */
/* rede de segurança do main (vigiar_luta): a cena dura uns 19,7 s; no máximo ~28,2 s (bola rolando e os timers no
   passo de 15,625 ms); passou disso em tempo de relógio, aborta e limpa tudo */
#define MARTELO_MAX_MS 32000
/* os atores (uma janela pra cada, nesta ordem de baixo pra cima), as folhas de quadros (MarteloAtor.folha) e os
   quadros de cada folha: TANUS_Q, TORC_Q, CAP_Q, MARTELO_Q e PORTAL_Q no bichos.h, nessa ordem; o Tór no ar usa o
   TOR_Q (TQ_*) da luta e de pé o TORM_Q (TMQ_*) da Wakanda */
enum { MTA_PORTAL, MTA_TOR, MTA_TANUS, MTA_CAP, MTA_MARTELO, N_MTA };
enum { MTF_TOR, MTF_TORC, MTF_TORM, MTF_TANUS, MTF_CAP, MTF_MARTELO, MTF_PORTAL };
enum { TNQ_PARADO, TNQ_EMPURRA1, TNQ_EMPURRA2, TNQ_ATINGIDO, TNQ_SOCO1, TNQ_SOCO2, TNQ_DEFENDE, TNQ_RI, N_TNQ };
enum { TCQ_PRESO1, TCQ_PRESO2, TCQ_SURPRESO, TCQ_SABIA, N_TCQ };
enum { CPQ_PARADO, CPQ_PEGA, CPQ_MARTELO1, CPQ_MARTELO2, CPQ_RAIO1, CPQ_RAIO2, CPQ_ESCUDO, CPQ_EMPURRADO, CPQ_CORRE1, CPQ_CORRE2,
       N_CPQ };
enum { MTQ_CHAO1, MTQ_CHAO2, MTQ_GIRA1, MTQ_GIRA2, MTQ_GIRA3, MTQ_GIRA4, N_MTQ };
enum { PTQ_ABRE1, PTQ_ABRE2, PTQ_ABRE3, PTQ_PORTAL1, PTQ_PORTAL2, N_PTQ };
/* o martelo, no CPQ_PEGA, fica na mão erguida do Capitão: o MTQ_GIRA1 com o canto aqui no quadro dele (virado pra
   direita); o queixo do Tanus atingido (o estalo do TNQ_ATINGIDO) é onde o martelo bate */
#define MT_MAO_X   17
#define MT_MAO_Y    0
#define MT_QUEIXO_X 16
#define MT_QUEIXO_Y 12

typedef struct {
    int fase, t, n;       /* MT_*, ticks nela, quanto dura */
    int lado;             /* 1 = a cena à direita do Domm, -1 = à esquerda */
    int travessia;        /* 1 = no outro monitor (palco[1]); 0 = na ponta oposta do monitor do Domm */
    Ret tela;             /* área de trabalho do monitor do Domm */
    Ret palco[2];         /* onde a cena pode aparecer (o main corta as janelas na união) */
    int npalco;
    Ret alvo;             /* o monitor da cena (o chão dela é o fundo da área de trabalho dele) */
    int dx, dy;           /* onde o Domm estava quando a cena começou (se ele mudar de lugar, ela acaba) */
    int x0, chao;         /* x de tela do u = 0 e o chão da cena */
    int tempo;            /* desde o começo, em 1/30 s (o empurrão e as corridas alternam os quadros por ele) */
    Ret ceu;              /* área dos raios do céu (vazia = sem raios) */
    Telas telas;          /* os monitores de quando a cena começou */
    unsigned semente;
} Martelo;
/* um ator agora: o quadro na tela (r, sem cortar; girado, o desenho é 16x20 em volta do mesmo meio), a folha (MTF_*)
   e o quadro nela, quartos de volta no sentido horário (só o Tór arremessado) e se está virado pra esquerda */
typedef struct { Ret r; int folha, quadro, giro, espelhar; } MarteloAtor;

/* balão em várias linhas: quebra nos espaços sem passar de max_w (uma palavra maior que isso fica
   sozinha na linha); largura(s, n, ctx) mede n letras. Devolve quantas linhas (no máximo max). */
#define BALAO_MAX_LINHAS 8
#define BALAO_LARGURA  180 /* px lógicos (96 dpi): largura máxima do texto dos balões da luta */
typedef struct { int ini, n; } LinhaBalao;
int balao_quebrar(const wchar_t *txt, int max_w, int (*largura)(const wchar_t *s, int n, void *ctx), void *ctx,
                  LinhaBalao *linhas, int max);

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

/* Voo no lugar da escada (SUBIDA_VOO): decola na pose de voo (a da escalada), sobe até uma altura que
   cabe no monitor, paira derivando de lado e desce flutuando, sem gravidade, até o chão de baixo (chão,
   janela ou tábua do usuário). Tudo a 30 fps, tudo dentro do monitor de onde decolou. Medidas em
   pixels do sprite. */
#define VOO_SOBE_MIN   64  /* sobe 4 a 8 alturas dele, se o monitor deixar */
#define VOO_SOBE_VAR   64
#define VOO_SOBE_MENOS 32  /* menos que 2 alturas livres acima: não voa daqui (anda, como a escada que não cabe) */
#define VOO_FOLGA      16  /* no alto, a cabeça fica ao menos 1 altura abaixo do topo do monitor */
#define VOO_VEL_SOBE    2  /* por tick, em média: decola devagar e freia no alto */
#define VOO_PAIRA_MIN  45  /* 1,5 a 3 s pairando */
#define VOO_PAIRA_VAR  46
#define VOO_DERIVA     40  /* pairando, deriva de 20 a 40 pro lado */
#define VOO_VEL_DESCE   1  /* descendo, por tick, constante: flutua, não cai */
/* Solto do arrasto no ar (pet_soltar_arrasto), quem voa não cai: com impulso, desliza na direção do arremesso
   (VOO_DESLIZA, sem gravidade, sem sair das áreas de trabalho) até o arrasto apagar o impulso; paira 3 a 10 s
   onde parou e desce como no voo de sempre. Solto encostado no chão (até 1 pixel do sprite acima dele),
   fica ali. Vale com as Plataformas desligadas: elas só mandam na subida sozinho. */
#define TICKS_30FPS(ms)   ((ms) * 3 / 100)
#define VOO_SOLTO_MIN_MS  3000 /* pairando depois de solto: 3 a 10 s, sorteado a cada soltura */
#define VOO_SOLTO_VAR_MS  7000
#define VOO_DESLIZA_VEL_MIN   1 /* impulso (pixels do sprite por tick) abaixo disso: paira direto, sem deslizar */
#define VOO_DESLIZA_VEL_CHEIA 16 /* daqui pra cima, o deslize mais longo */
#define VOO_DESLIZA_MIN   9    /* ticks até parar: 0,3 s (impulso fraco) a 0,6 s (forte) */
#define VOO_DESLIZA_MAX   18
enum { VOO_SOBE, VOO_PAIRA, VOO_DESCE, VOO_DESLIZA };
typedef struct {
    int fase, t, n;         /* VOO_*, ticks nela, quanto dura (a descida vai até o chão) */
    float x0, y0, x1, y1;   /* de onde e pra onde na fase (pairando, y0 é a altura do voo) */
    Ret tela;               /* o monitor de onde decolou (ou onde o deslize parou): a deriva não sai dele */
    int solto;              /* veio do arrasto (pet_soltar_arrasto), não da subida sozinho */
    float vx, vy;           /* deslizando: o impulso do arremesso (px/tick), que o arrasto apaga em n ticks */
} Voo;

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
    int seguindo; /* só no E_ANDANDO que começou assim: 1 visita o colega e acena, 3 caça (pega-pega), 4 foge de quem caça */
    int pega_pega; /* há outro pet nesta tela (um vizinho): visitar pode virar pega-pega (o main liga) */
    int pegou;     /* alcançou quem caçava: o main avisa o vizinho e zera */
    /* janela de casa: o main liga janela_pode no sorteio e a próxima decisão vira o pedido (pediu_janela);
       indo_janela = andando até janela_x (centro do pet na chegada) */
    int janela_pode, pediu_janela, indo_janela;
    float janela_x;
    int indo_escalar; float escalar_x; /* "Escalar" do menu: andando até escalar_x (o x do corpo na borda) */
    int sentar_fixo;                   /* "Sentar" do menu: fica até o clique, o arrasto ou "Levantar" */
    float standby_vx, standby_vy;      /* E_STANDBY: px de tela por tick de 30 fps */
    int standby_matiz;                 /* E_STANDBY: giro de matiz do corpo em graus; qualquer mudar() zera */
    Ret standby_obst[MAX_PLAT_USUARIO]; int standby_nobst; /* E_STANDBY: plataformas do usuário em que ele bate (pet_ver_tabua) */
    int sono_pendente; /* mandaram dormir lá no alto: dorme ao pousar */
    int cama;          /* E_DORMINDO na cama da rotina; qualquer mudar() zera */
    int na_tabua; Ret tabua; /* em cima de plataforma do usuário: não sai dela andando nem escala */
    Escada escada;
    int digitando, arremessar; /* você digitando; arremessar ligado no menu (pet_init liga) */
    int desligado;             /* Desligar na bandeja: escondido, ignora digitação, Claude e música */
    int acao;                  /* ACAO_*: do bicho escolhido (o main passa com pet_set_acao) */
    int luta_pedida;           /* CENA_*: cena pedida no menu no ar (voo, queda, pulo); começa ao pousar */
    int ritmo;                 /* de cada 10 decisões, quantas são fazer alguma coisa; 0 = RITMO_PADRAO */
    int subida;                /* SUBIDA_*: do bicho escolhido (o main passa com pet_set_subida) */
    Voo voo;
    Arremesso arr;
    Raio raio;
    Arroto arroto;
    Luta luta;
    struct { int ticks; Ret ceu; Telas telas; unsigned semente; } tempestade; /* raios do céu avulsos (teste do menu) */
    Wakanda wk;
    Martelo mt;
    /* chão embaixo de (x, y_pes) com janelas e tábuas; o main liga. NULL (testes) = chão contínuo */
    int (*chao_em)(int x, int y_pes);
    int (*na_frente)(int lado, int x_ini, int y); /* x de tela do primeiro outro pet que uma linha horizontal encontra a partir de x_ini (lado 1 ou -1); -1 se nenhum */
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
#define STANDBY_VEL 2         /* pixels do sprite por tick, em cada eixo */
#define STANDBY_MATIZ_PASSO 60 /* graus de matiz a cada batida na borda */
#define VEL_CACA    3.0f /* quem caça é mais rápido que quem foge */
#define VEL_FUGA    2.2f
#define QUIQUE      0.6f  /* fração do vx que sobra ao bater na borda */
#define ATRITO_AR   0.99f
#define VEL_ESCALAR 4.0f
#define RITMO_PADRAO   8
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
void escada_encerrar(Pet *p);               /* acaba o evento de subir: as tábuas somem; voando, ele desce */
void pet_plataforma_clicada(Pet *p, int i); /* some a i; se é a dele ou a próxima, acaba o evento */
void pet_clique(Pet *p, unsigned (*rnd)(void));
void pet_pegar(Pet *p);
/* anda até alvo_cx por no máximo JANELA_TICKS e fica de costas (E_JANELA); parede ou tempo, desiste.
   0 = ocupado, na escada ou na tábua */
#define JANELA_TICKS 100
/* rotina do dia: de noite vai pra cama (E_DORMINDO com Pet.cama) e ao meio-dia almoça (E_ALMOCO), depois de
   ROTINA_OCIOSO_S sem ninguém mexer nele */
typedef enum { ROT_LIVRE, ROT_NOITE, ROT_ALMOCO } Rotina;
#define ROTINA_OCIOSO_S 60
Rotina rotina_do_horario(int h, int m); /* hora inválida = livre */
int  pet_rotina(Pet *p, Rotina r, int seg_sem_mexer, int dormiu_manual); /* 1 = mudou de estado */
int  pet_ir_janela(Pet *p, float alvo_cx);
void pet_sair_janela(Pet *p);
void pet_parar(Pet *p); /* andando ou atrás da bola: para onde está */
/* "Escalar" do menu: anda até a borda mais perto da tela em que está e sobe; 0 = no ar, ocupado ou numa tábua */
int  pet_ir_escalar(Pet *p, const Telas *t);
void pet_sentar(Pet *p, int ativo); /* "Sentar" / "Levantar" do menu */
void pet_standby(Pet *p, int ativo, const Telas *t, unsigned (*rnd)(void)); /* "Standby (DVD)" do menu */
int  pet_em_standby(const Pet *p);
int  pet_avisar(Pet *p, int pulo); /* aceno (ou pulo) de um aviso; 0 = ocupado, só o balão */
int  pet_pensar(Pet *p, int ticks); /* pensa à toa por ticks; 0 se está ocupado (não interrompe) */
/* o que o menu força à mão, pra teste */
enum { FORCA_PARADO, FORCA_ANDAR, FORCA_PULAR, FORCA_ACENAR, FORCA_PENSAR, FORCA_OUVIR, FORCA_DANCAR, FORCA_CAIR, FORCA_ESCADA, FORCA_VOO,
       FORCA_TRABALHAR, FORCA_ALMOCO, FORCA_CAMA, FORCA_BOLA, FORCA_ARREMESSAR, FORCA_CORRER, FORCA_SALTAR, FORCA_RAIO, FORCA_TEMPESTADE, N_FORCAS };
int  pet_forcar(Pet *p, int qual, const Telas *t, unsigned (*rnd)(void)); /* 0 = ocupado ou não coube */
void pet_soltar(Pet *p, const Telas *t, float vx, float vy); /* velocidade do arremesso, px/tick */
/* o usuário soltou o arrasto: quem voa (SUBIDA_VOO) desliza com o impulso, paira 3 a 10 s e desce flutuando
   (encostado no chão, fica); os outros caem, como no pet_soltar */
void pet_soltar_arrasto(Pet *p, const Telas *t, float vx, float vy, unsigned (*rnd)(void));
/* Plataformas no menu: desligou, as tábuas somem e o voo da subida sozinho desce; o de quem foi solto do
   arrasto segue */
void pet_set_plataformas(Pet *p, int ligadas);
void pet_dormir(Pet *p);
void pet_acordar(Pet *p);
void pet_set_trabalhando(Pet *p, int ativo);
void pet_set_musica(Pet *p, int ativo);
int  pet_com_fone(const Pet *p); /* música tocando: fone em qualquer pose */
int  detector_musica(DetectorMusica *d, float pico); /* uma leitura por segundo */
int  pet_precisa_timer(const Pet *p); /* 0 = pode parar o timer rápido */
int  pet_no_ar(const Pet *p);         /* caindo, saltando, voando ou no voo do arremesso */
int  pet_30fps(const Pet *p);         /* no ar ou com o raio voando: física e desenho a 30 fps */

int  detector_digitacao(DetectorDigitacao *d, int entrada, int mexeu); /* uma leitura por segundo */
/* digitando vence o notebook e a bola; arrasto vence tudo; dormindo, acorda pela lógica do sono */
void pet_set_digitando(Pet *p, int ativo);
int  pet_cesta_visivel(const Pet *p);
int  cesta_quadro(const Pet *p);      /* CESTA_* */
int  arremesso_quadro(const Pet *p);  /* ARQ_* */
/* trocou de bicho: com outra ação no meio dela, ele larga (cai onde está) e recomeça ao pousar */
void pet_set_acao(Pet *p, int acao);
/* trocou de bicho: quem sobe voando nunca tem tábuas (sumem, se havia); quem não voa, no meio do voo, cai */
void pet_set_subida(Pet *p, int subida);
/* 1 uma vez só, quando o raio chega no outro pet que ele acerta (o main avisa o vizinho) */
int  pet_raio_acertou(Pet *p);
int  pet_raio_visivel(const Pet *p);  /* a bola na mão (carga) ou o raio e a explosão (disparo) */
int  raio_quadro(const Pet *p);       /* RQ_* */
int  pet_bordao(const Pet *p);        /* -1, ou o sorteio do bordão do disparo atual */
/* a janela do raio na tela; gw = colunas usadas da grade (pixels do sprite) */
Ret  raio_janela(const Pet *p, int *gw);
/* desenha o quadro atual numa grade RAIO_GW x RAIO_GH (uma letra por pixel do sprite, '.' vazio),
   sempre atirando pra direita: com lado -1 o main espelha. Letras: Q miolo, E verde, e brilho, q apagando */
void raio_desenhar(const Pet *p, char g[RAIO_GH][RAIO_GW]);

int  pet_tempestade(Pet *p, const Telas *t, unsigned (*rnd)(void)); /* 3 s de raios do céu sem cena; 0 = sem área */
int  pet_em_luta(const Pet *p);       /* a luta pedida no menu, do Tór chegando ao fim do triunfo */
int  pet_luta_visivel(const Pet *p);  /* o Tór está em cena: a janela da luta existe (some no triunfo) */
int  luta_quadro_domm(const Pet *p);  /* LQ_* */
/* TQ_*; giro = quartos de volta no sentido horário (arremessado); espelhar = virado pra esquerda */
int  luta_quadro_tor(const Pet *p, int *giro, int *espelhar);
Ret  luta_tor(const Pet *p);          /* o quadro do Tór (20x16) na tela, sem cortar */
Ret  luta_grade(const Pet *p);        /* a grade dos efeitos (LUTA_GW x LUTA_GH) na tela, sem cortar */
/* desenha os efeitos do quadro atual na grade (letras do PAL_TOR, '.' vazio), com o Tór virado pra
   direita: espelhar como o Tór. Z azul, z azul claro, W branco */
void luta_desenhar(const Pet *p, char g[LUTA_GH][LUTA_GW]);
/* BALAO_*; (ax, ay) = ponto em cima da cabeça de quem fala; afasta = pra que lado o balão se abre
   (pro lado oposto do outro, pra não cobrir a cara dele) */
int  luta_balao(const Pet *p, int *ax, int *ay, int *afasta);
int  luta_tremor(const Pet *p);       /* deslocamento de lado no tremor do impacto, em pixels do sprite */
void luta_abortar(Pet *p);            /* rede de segurança: sai da luta já, sem recomeçar o arremesso */
/* o Tór na posição do tick t da chegada (LT_CHEGADA) ou do peteleco (LT_PETELECO) desta luta, sem mexer nela:
   os testes e a prévia percorrem o caminho inteiro */
void luta_pos(const Pet *p, int fase, int t, float *x, float *y);
int  luta_no_palco(const Luta *l, float x, float y, int w, int h, int folga); /* o retângulo dentro da união do palco */
/* o mesmo pra qualquer palco (n monitores) */
int  no_palco(const Ret *palco, int n, float x, float y, int w, int h, int folga);

int  pet_em_wakanda(const Pet *p);      /* a Chegada em Wakanda pedida no menu, do feixe descendo ao fim */
int  pet_wakanda_visivel(const Pet *p); /* os três atores em cena: as janelas deles existem */
int  pet_feixe_visivel(const Pet *p);   /* o feixe (chegada, ou a saída; ou o da Cena do martelo): a janela dele existe */
/* ator a (WKA_*): 1 se aparece agora, com o quadro (20x16) na tela sem cortar, o quadro (TMQ_*, ROQ_* ou
   GRQ_*) e se está virado pra esquerda (o main espelha o quadro e a grade dos efeitos) */
int  wakanda_ator(const Pet *p, int a, Ret *r, int *quadro, int *espelhar);
Ret  wakanda_grade(const Pet *p, int a); /* a grade dos efeitos do ator (LUTA_GW x LUTA_GH) na tela, sem cortar */
/* os efeitos do ator a na grade (letras da paleta dele, '.' vazio), com o ator virado pra direita: raios no
   machado, vento do voo, o tiro do Roque e o galho comprido do Grut (trecho repetido e ponta, do bichos.h) */
void wakanda_efeitos(const Pet *p, int a, char g[LUTA_GH][LUTA_GW], const char *const *trecho, const char *const *ponta);
int  wakanda_galho(const Pet *p);        /* -1 sem a ponta; senão quantos trechos o galho tem além do quadro */
int  wakanda_quadro_domm(const Pet *p);  /* -1 = a pose normal; 0 ou 1 = os quadros do P_CAPA */
int  wakanda_capa_espelhar(const Pet *p); /* a capa tremula pro lado do vento do Tór */
int  wakanda_pulo(const Pet *p);         /* pixels do pulinho do Tór com o machado erguido */
/* o Tór no tick t da ida (WK_IDA) ou da volta (WK_VOLTA), sem mexer na cena: os testes percorrem o caminho */
void wakanda_pos(const Pet *p, int fase, int t, float *x, float *y);
Ret  wakanda_tor(const Pet *p);          /* o quadro do Tór agora (20x16) na tela */
/* a janela do feixe: WK_FEIXE_W x gh pixels do sprite, do topo do monitor do alvo até o chão do grupo */
Ret  feixe_janela(const Pet *p, int *gw, int *gh);
/* desenha o feixe do quadro atual na grade gw x gh (letras do PAL_FEIXE, '.' vazio): as colunas do ref (20x16)
   esticadas, rolando; o impacto (os quadros IMPACTO_Q) embaixo */
void feixe_desenhar(const Pet *p, const char *const *ref, const char *const (*impacto)[WK_IMPACTO_H], char *g, int gw, int gh);
void wakanda_abortar(Pet *p);            /* rede de segurança: sai da cena já, sem recomeçar o arremesso */

int  pet_em_martelo(const Pet *p);       /* a Cena do martelo pedida no menu, do portal abrindo até ele fechar */
int  pet_martelo_visivel(const Pet *p);  /* algum ator da cena em cena: as janelas deles existem */
/* ator a (MTA_*): 1 se aparece agora (m preenchido); 0 fora da cena ou fora de quadro nesta fase */
int  martelo_ator(const Pet *p, int a, MarteloAtor *m);
/* o balão do Tór sentado ("Eu sabia!"): 1 enquanto aparece, com (ax, ay) em cima da cabeça dele e o lado pra onde
   ele abre (afasta: 1 = direita) */
int  martelo_balao(const Pet *p, int *ax, int *ay, int *afasta);
/* o x de tela da borda esquerda de um quadro de w pixels do sprite com a borda de perto em u (eixo da cena) */
int  martelo_x(const Pet *p, float u, int w);
void martelo_abortar(Pet *p);            /* rede de segurança: sai da cena já, sem recomeçar o arremesso */

int  pet_trovao_visivel(const Pet *p); /* raios do céu: a investida da luta, o impacto e o machado erguido da Wakanda, ou
                                          o martelo erguido do Capitão */
Ret  trovao_area(const Pet *p);        /* a janela dos raios na tela (bbox das áreas de trabalho, ou menos) */
void trovao_grade(const Pet *p, int *gw, int *gh); /* tamanho da grade: uma letra por pixel do sprite */
/* desenha o desenho número troca (0, 1, 2... um a cada TROVAO_TROCA_MS) na grade gw x gh que cobre a
   trovao_area: W branco, Z azul, z azul claro, '.' vazio. Só dentro das áreas de trabalho. */
void trovao_desenhar(const Pet *p, int troca, char *g, int gw, int gh);

/* Lutar agora (menu da bandeja): o único jeito de a luta acontecer (digitando é só o raio). Na hora, sem
   digitar e mesmo com a ação da digitação desligada; só pra quem tem o raio, ligado e fora de uma cena de
   raio ou luta. No ar desce e luta ao pousar; dormindo acorda e luta; sem lugar pra cena, o raio. 1 = aceitou */
int  pet_pode_lutar_agora(const Pet *p);
int  pet_lutar_agora(Pet *p, const Telas *t, unsigned (*rnd)(void));
int  pet_lutando_a_mao(const Pet *p);  /* cena pedida no menu (ou esperando pousar): o sono sozinho espera */
/* Chegada em Wakanda (menu da bandeja): igual ao Lutar agora (no ar, ao pousar; dormindo, acorda; sem lugar
   nem pro recuo, o raio). As duas cenas nunca juntas: com uma em cena ou pendente, a outra fica cinza */
int  pet_pode_wakanda(const Pet *p);
int  pet_wakanda_agora(Pet *p, const Telas *t, unsigned (*rnd)(void));
/* Cena do martelo (menu da bandeja): igual às outras duas; as três nunca juntas */
int  pet_pode_martelo(const Pet *p);
int  pet_martelo_agora(Pet *p, const Telas *t, unsigned (*rnd)(void));
/* Arroto de fogo (bicho com ACAO_ARROTO): chama ativa e disparo sob demanda no menu */
int  pet_arroto_chama(const Pet *p);
int  pet_pode_arroto_agora(const Pet *p);
int  pet_arroto_agora(Pet *p, const Telas *t, unsigned (*rnd)(void));

void pet_desligar(Pet *p);              /* larga trabalho, música, digitação e escada */
void pet_ligar(Pet *p, const Telas *t); /* volta caindo de onde estava */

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
/* pega-pega: o main dá amigo/amigo_x (quem caça ou foge). 1 se mudou de estado */
int  pet_cacar(Pet *p);
int  pet_fugir(Pet *p);
int  pet_cacando(const Pet *p);
int  pet_sacando(const Pet *p); /* do pegar ao fim do salto: o main roda o pet a 30 fps */

/* onde abrir um cartão bw x bh: à direita do corpo, ou à esquerda se não couber; sempre dentro da tela. A base fica na
   altura do topo da cabeça (3/8 do corpo) */
Ret  posicao_balao(Ret corpo, int bw, int bh, int folga, Ret tela);

#endif

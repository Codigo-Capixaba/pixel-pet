/* Avisos no balão de fala: sessão do Claude que terminou, pausa, recados, lembretes, reuniões, e-mails, tempo e
   versículos. Lógica pura, sem Win32 (testada em tests/test_pet.c); avisos_tela.c lê os arquivos e desenha.
   Textos em UTF-8. */
#ifndef AVISOS_H
#define AVISOS_H

#include "pet.h"

/* a ordem é a prioridade: o de cima passa na frente na fila */
typedef enum {
    AV_REUNIAO_0,  /* "Começou: X" */
    AV_REUNIAO_3,  /* "Em 3 min: X" */
    AV_RESPOSTA,   /* do agente de IA; ref != 0: o clique abre a resposta inteira */
    AV_LEMBRETE,
    AV_EMAIL,
    AV_RECADO,     /* arquivo deixado em recados\ por outro programa */
    AV_REUNIAO_60, /* "Reunião em 1h: X às 10:30" */
    AV_CHUVA,
    AV_FIM,        /* "<sessão> terminou!" */
    AV_PAUSA,
    AV_AR,
    AV_VERSICULO,
    N_AVISOS
} TipoAviso;

typedef struct {
    Rotina rot;
    int ocupado;    /* no ar, na mão ou numa cena: o balão espera */
    int presente;   /* o usuário mexeu no PC nos últimos PRESENTE_S */
    int reuniao;    /* numa chamada ou reunião: o que não é urgente espera */
    int tela_cheia; /* jogo, vídeo ou apresentação: tudo espera */
} CtxAviso;
#define PRESENTE_S 120

#define AVISO_TXT   2048 /* bytes */
#define AVISO_NOMES 3
#define AVISO_NOME  64
typedef struct {
    TipoAviso tipo;
    long long expira; /* relógio dos avisos (s): sai da fila se não apareceu até lá; 0 = nunca */
    long long ref;    /* reuniões: início (s) */
    int n;            /* FIM: quantas sessões juntou; VERSICULO: ver versiculos_tela.c */
    char nomes[AVISO_NOMES][AVISO_NOME];
    char texto[AVISO_TXT];
} Aviso;

#define FILA_MAX 16
typedef struct { Aviso a[FILA_MAX]; int n; } Fila;

int  aviso_pode(TipoAviso t, const CtxAviso *c); /* 1 = pode aparecer agora; 0 = espera na fila */
int  aviso_preempta(TipoAviso novo, TipoAviso exibido); /* 1 = tira o exibido do balão (ele volta pra fila) */
/* junta os nomes de outro FIM (mesma sessão não repete) e refaz o texto */
void aviso_juntar_fim(Aviso *d, const Aviso *a);
/* FIM junta os nomes num aviso só; cheia: sai o de menor prioridade, se for menor que o novo. 0 = não coube */
int  fila_por(Fila *f, const Aviso *a);
int  fila_proximo(const Fila *f, const CtxAviso *c); /* prioridade, depois chegada; -1 = nenhum pode agora */
void fila_tirar(Fila *f, int i, Aviso *out); /* out pode ser NULL */
int  fila_expirar(Fila *f, long long agora); /* quantos saíram */
long long aviso_fecha(const Aviso *a, long long agora); /* quando o balão fecha sozinho; 0 = só com o clique */

/* copia até n caracteres (code points) de s, o "…" incluso se cortou (e cabe em max - 1 bytes). Devolve os bytes */
int  truncar_cp(const char *s, int n, char *out, int max);

int  contar_codepoints(const char *s); /* UTF-8 */
int  utf8_valido(const char *s, int n);

/* "A terminou!", "A e B terminaram!", "A, B e C terminaram!", "A, B e mais 3 terminaram!"; n = total */
#define FIM_NOME     24
#define FIM_SEM_NOME "Uma sessão"
#define FIM_MIN_S    20 /* turno mais curto que isso não avisa */
void texto_terminou(const char nomes[][AVISO_NOME], int n, char *out, int max);

/* depois de PAUSA_CICLO_S de PC em uso. Zera com o PC parado por PAUSA_OCIOSO_S, no almoço e de noite;
   ciclo_s e ocioso_s em 0 = os padrões */
#define PAUSA_CICLO_S  5400
#define PAUSA_OCIOSO_S 300
#define PAUSA_TEXTO    "Hora de uma pausa: água e alongamento \xe2\x98\xba"
typedef struct { long long inicio; int iniciado, ciclo_s, ocioso_s; } Pausa;
int  pausa_tick(Pausa *p, long long agora_s, long long ocioso_s, Rotina r); /* 1 = hora da pausa (e recomeça) */

/* valor da chave no objeto JSON, em UTF-8: string com os escapes resolvidos; número, true, false e null como estão.
   Corta em max - 1 bytes sem partir caractere. -1 = sem a chave */
int  json_texto(const char *json, const char *chave, char *out, int max);

long long dias_civis(int a, int m, int d); /* dias desde 01/01/1970 */
void civil_de_dias(long long z, int *a, int *m, int *d);
int  data_valida(int a, int m, int d);

/* recados\*.txt, UTF-8: a primeira linha com texto é o título; depois até RECADO_LINHAS linhas (o resto vira "…").
   Devolve quantas linhas tem o corpo; -1 = vazio ou UTF-8 inválido */
#define RECADO_LINHAS  12
#define RECADO_COLUNAS 100
#define RECADO_TITULO  40
int  ler_recado(const char *txt, char *out, int max);

#endif

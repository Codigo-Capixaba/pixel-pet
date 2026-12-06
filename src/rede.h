#ifndef REDE_H
#define REDE_H

#include <stddef.h>
#include "pet.h"

/* Mensagem entre pets (docs/rede.md). Tamanho fixo, nada de string, tudo validado na entrada. */
#define REDE_VERSAO   1
#define REDE_TAM_MSG  22
#define REDE_REL_MAX  10000 /* x_rel e y_rel: fração da tela em 1/10000 */
#define REDE_V_MAX    64    /* px/tick, com sinal */

typedef enum { REDE_ESTADO, REDE_BOLA, REDE_TCHAU, REDE_N_TIPOS } RedeTipo;
/* só estes saem do processo; trabalhando e ouvindo música não (revelariam o que a pessoa faz) */
typedef enum {
    RA_PARADO, RA_ANDANDO, RA_SENTADO, RA_DORMINDO, RA_DANCANDO, RA_ACENANDO, RA_CORRENDO, RA_CHUTANDO,
    RA_PEGO, RA_NO_AR, RA_N
} RedeAcao;

typedef struct {
    int tipo, bicho, acao, x_rel, y_rel, vx, vy;
    unsigned seq, ts_ms;
} RedeMsg;

/* única porta de saída do estado do pet: trabalhando e ouvindo música viram parado, de propósito */
int rede_acao_do_estado(Estado e);

int rede_codificar(const RedeMsg *m, unsigned char out[REDE_TAM_MSG]); /* 0 se a mensagem for inválida */
/* 0 se o tamanho, a versão ou qualquer campo estiver fora do permitido; nunca lê além de n */
int rede_decodificar(const unsigned char *buf, size_t n, int n_bichos, RedeMsg *out);

/* um por peer: descarta repetida, velha e excesso de taxa */
typedef struct {
    unsigned ultimo_seq;
    int visto;
    float fichas;
    unsigned ultima_ficha_ms;
} RedePeer;
#define REDE_MSG_POR_S 60 /* arrastar o pet manda ~20/s: sobra folga */

void rede_peer_init(RedePeer *p);
int  rede_peer_aceita(RedePeer *p, const RedeMsg *m, unsigned agora_ms);

/* Convite: ws://host[:porta]/?sala=<32 hex minúsculos> (ou wss://). ws sem TLS só pra a própria máquina. */
#define REDE_MAX_PEERS 4
typedef struct { int seguro, porta; char host[254]; char sala[33]; } RedeConvite;
int rede_convite_ler(const char *txt, RedeConvite *c); /* 0 se qualquer parte fugir do formato */
/* relay no formato do convite, sem a parte ?sala=; rnd vira o código da sala */
int rede_convite_montar(const char *relay, const unsigned char rnd[16], char *out, size_t n);

#endif

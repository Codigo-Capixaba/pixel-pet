#ifndef REDE_H
#define REDE_H

#include <stddef.h>
#include "pet.h"

/* Mensagem entre pets (docs/rede.md). Tamanho fixo, nada de string, tudo validado na entrada. */
#define REDE_VERSAO   1
#define REDE_TAM_MSG  22
#define REDE_TAM_MAC  16 /* HMAC-SHA256 cortado */
#define REDE_TAM_PACOTE (REDE_TAM_MSG + REDE_TAM_MAC)
#define REDE_REL_MAX  10000 /* x_rel e y_rel: fração da tela em 1/10000 */
#define REDE_V_MAX    64    /* px/tick, com sinal */

typedef enum { REDE_ESTADO, REDE_BOLA, REDE_TCHAU, REDE_TIRO, REDE_N_TIPOS } RedeTipo;
/* tiro: x_rel,y_rel = pés de quem atirou; vx,vy = velocidade inicial (unidades da bomba); acao = vento + 10 */
#define REDE_ACAO_TIRO_N 21
/* só estes saem do processo; trabalhando e ouvindo música não (revelariam o que a pessoa faz) */
typedef enum {
    RA_PARADO, RA_ANDANDO, RA_SENTADO, RA_DORMINDO, RA_DANCANDO, RA_ACENANDO, RA_CORRENDO, RA_CHUTANDO,
    RA_PEGO, RA_NO_AR, RA_N
} RedeAcao;

typedef struct {
    int tipo, slot, bicho, acao, x_rel, y_rel, vx, vy; /* slot: o de quem mandou, dentro da parte autenticada */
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

/* Convite: ws://host[:porta]/?sala=<32 hex>#<32 hex do segredo> (ou wss://). ws sem TLS só pra a própria máquina. */
#define REDE_MAX_PEERS 4
/* segredo: só quem tem o convite, o relay não (vai depois do #, que nunca vai pra rede) */
typedef struct { int seguro, porta; char host[254]; char sala[33]; char segredo[33]; unsigned char chave[16]; } RedeConvite;
int rede_convite_ler(const char *txt, RedeConvite *c); /* 0 se qualquer parte fugir do formato */
/* relay no formato do convite, sem a parte ?sala=; os dois blocos aleatórios viram a sala e o segredo */
int rede_convite_montar(const char *relay, const unsigned char rnd_sala[16], const unsigned char rnd_segredo[16], char *out, size_t n);

/* Bola: a velocidade vai em 1/16 de diâmetro da bola por tick, então não depende do tamanho do pet de cada um */
int   rede_vel_codificar(float px_por_tick, int diametro);
float rede_vel_decodificar(int unidades, int diametro);

/* Autenticação: HMAC-SHA256(segredo, sala || mensagem), 16 bytes. O relay repassa mas não forja. */
void rede_hmac_sha256(const unsigned char *chave, size_t nc, const unsigned char *dados, size_t n, unsigned char out[32]); /* n <= 192 */
void rede_selar(const RedeConvite *c, const unsigned char msg[REDE_TAM_MSG], unsigned char pacote[REDE_TAM_PACOTE]);
int  rede_abrir(const RedeConvite *c, const unsigned char *pacote, size_t n, unsigned char msg[REDE_TAM_MSG]); /* 0 se o selo não bate */

/* Relay embutido (rede_srv.c): a parte sem socket, pra testar. WebSocket RFC 6455, só o que o pet usa. */
void rede_sha1(const unsigned char *dados, size_t n, unsigned char out[20]);
void rede_ws_aceite(const char chave[24], char out[29]); /* Sec-WebSocket-Accept de uma Sec-WebSocket-Key */
/* 1 se é exatamente `GET /?sala=<sala> HTTP/1.1` com upgrade de WebSocket v13 e chave válida; copia a chave */
int  rede_ws_pedido(const char *req, size_t n, const char sala[33], char chave[25]);
typedef struct { int op; size_t len; unsigned char mascara[4]; } RedeWsQuadro;
#define REDE_WS_BIN 2
#define REDE_WS_FECHAR 8
#define REDE_WS_PING 9
#define REDE_WS_PONG 10
/* cabeçalho de quadro vindo do cliente: -1 inválido (fragmentado, sem máscara, grande, op desconhecido),
   0 faltam bytes, senão o tamanho do cabeçalho (6). Só aceita payload de até 125 bytes. */
int  rede_ws_cabecalho(const unsigned char *b, size_t n, RedeWsQuadro *q);
void rede_ws_desmascarar(unsigned char *dados, size_t n, const unsigned char mascara[4]);
size_t rede_ws_quadro_servidor(int op, const unsigned char *dados, size_t n, unsigned char *out); /* n <= 125 */
int  rede_ip_privado(unsigned ip); /* IPv4 em ordem de host: 10/8, 172.16/12, 192.168/16 ou 127/8 */

#endif

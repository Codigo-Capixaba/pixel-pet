#ifndef BOMBA_H
#define BOMBA_H

#include "rede.h"

/* Bombinha (docs/rede.md): os dois PCs simulam o mesmo arco em coordenadas relativas (0..10000),
   então só o tiro (velocidade e vento) viaja. Quem decide o acerto é o PC do alvo. */
#define BOMBA_REL        REDE_REL_MAX
#define BOMBA_VENTO_MAX  10
#define BOMBA_PX_UNIDADE 5     /* px de arrasto por unidade de velocidade */
#define BOMBA_MIN_UNID   8     /* arrasto curto demais cancela o tiro */
#define BOMBA_ACERTO_RX  550
#define BOMBA_ACERTO_RY  750

typedef struct { float x, y, vx, vy; int vento, ticks, fim; } Bomba; /* fim: 0 voando, 1 chão, 2 saiu da tela */

/* arrasto em px (do pet até o mouse) vira velocidade; 0 se for curto demais */
int  bomba_mira(int dx_px, int dy_px, int *vx, int *vy);
void bomba_iniciar(Bomba *b, int x_rel, int y_pes_rel, int vx, int vy, int vento);
int  bomba_tick(Bomba *b); /* 1 enquanto voa; 0 quando pousa ou sai */
int  bomba_acertou(const Bomba *b, int alvo_x_rel, int alvo_y_pes_rel);
int  bomba_vento_sortear(unsigned (*rnd)(void)); /* -10..10 */

/* Robô do modo solo: escolhe a velocidade que faz a bomba cair em alvo_x; erro_u = quanto pode errar, em unidades */
void bot_mirar(int origem_x, int alvo_x, int vento, int erro_u, unsigned (*rnd)(void), int *vx, int *vy);

/* Turnos: depois de atirar espera o colega atirar; cada colega só atira de novo depois de mim. */
typedef struct {
    int ativo, aguardando;
    unsigned desde_ms;
    int vez_do_peer[REDE_MAX_PEERS], atirou[REDE_MAX_PEERS];
    unsigned ultimo_ms[REDE_MAX_PEERS];
} Jogo;
#define JOGO_ESPERA_MS 20000 /* sem resposta do colega, libera o tiro */
#define JOGO_MIN_ENTRE_TIROS_MS 800

void jogo_iniciar(Jogo *j);
int  jogo_posso_atirar(const Jogo *j, unsigned agora_ms);
void jogo_atirei(Jogo *j, unsigned agora_ms);
int  jogo_aceita_tiro(Jogo *j, int slot, unsigned agora_ms);
void jogo_colega_mudou(Jogo *j, int slot); /* entrou ou saiu: começa do zero com ele */

#endif

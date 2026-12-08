#include "bomba.h"

#define U_REL   8.0f   /* rel/tick por unidade de velocidade */
#define GRAV    14.0f  /* rel/tick² */
#define VENTO_A 0.15f  /* rel/tick² por unidade de vento */
#define MAX_TICKS 300

static int mod(int v) { return v < 0 ? -v : v; }

int bomba_mira(int dx_px, int dy_px, int *vx, int *vy) {
    int ux = dx_px / BOMBA_PX_UNIDADE, uy = dy_px / BOMBA_PX_UNIDADE;
    if (ux > REDE_V_MAX) ux = REDE_V_MAX;
    if (ux < -REDE_V_MAX) ux = -REDE_V_MAX;
    if (uy > REDE_V_MAX) uy = REDE_V_MAX;
    if (uy < -REDE_V_MAX) uy = -REDE_V_MAX;
    if (mod(ux) + mod(uy) < BOMBA_MIN_UNID) return 0;
    *vx = ux;
    *vy = uy;
    return 1;
}

void bomba_iniciar(Bomba *b, int x_rel, int y_pes_rel, int vx, int vy, int vento) {
    if (vento > BOMBA_VENTO_MAX) vento = BOMBA_VENTO_MAX;
    if (vento < -BOMBA_VENTO_MAX) vento = -BOMBA_VENTO_MAX;
    *b = (Bomba){ .x = (float)x_rel, .y = (float)y_pes_rel - 600.0f, .vx = vx * U_REL, .vy = vy * U_REL, .vento = vento };
}

int bomba_tick(Bomba *b) {
    if (b->fim) return 0;
    b->vx += b->vento * VENTO_A;
    b->vy += GRAV;
    b->x += b->vx;
    b->y += b->vy;
    b->ticks++;
    if (b->y >= BOMBA_REL) { b->y = BOMBA_REL; b->fim = 1; return 0; }
    if (b->x < -1000 || b->x > BOMBA_REL + 1000 || b->ticks >= MAX_TICKS) { b->fim = 2; return 0; }
    return 1;
}

int bomba_acertou(const Bomba *b, int alvo_x_rel, int alvo_y_pes_rel) {
    float dx = b->x - alvo_x_rel, dy = b->y - (alvo_y_pes_rel - 350);
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    return dx <= BOMBA_ACERTO_RX && dy <= BOMBA_ACERTO_RY;
}

int bomba_vento_sortear(unsigned (*rnd)(void)) {
    return (int)(rnd() % (2 * BOMBA_VENTO_MAX + 1)) - BOMBA_VENTO_MAX;
}

void jogo_iniciar(Jogo *j) {
    *j = (Jogo){ .ativo = 1 };
    for (int i = 0; i < REDE_MAX_PEERS; i++) j->vez_do_peer[i] = 1;
}

int jogo_posso_atirar(const Jogo *j, unsigned agora_ms) {
    return j->ativo && (!j->aguardando || agora_ms - j->desde_ms >= JOGO_ESPERA_MS);
}

void jogo_atirei(Jogo *j, unsigned agora_ms) {
    j->aguardando = 1;
    j->desde_ms = agora_ms;
    for (int i = 0; i < REDE_MAX_PEERS; i++) j->vez_do_peer[i] = 1;
}

int jogo_aceita_tiro(Jogo *j, int slot, unsigned agora_ms) {
    if (!j->ativo || slot < 0 || slot >= REDE_MAX_PEERS || !j->vez_do_peer[slot]) return 0;
    if (j->atirou[slot] && agora_ms - j->ultimo_ms[slot] < JOGO_MIN_ENTRE_TIROS_MS) return 0;
    j->vez_do_peer[slot] = 0;
    j->atirou[slot] = 1;
    j->ultimo_ms[slot] = agora_ms;
    j->aguardando = 0;
    return 1;
}

void jogo_colega_mudou(Jogo *j, int slot) {
    if (slot < 0 || slot >= REDE_MAX_PEERS) return;
    j->vez_do_peer[slot] = 1;
    j->atirou[slot] = 0;
    j->ultimo_ms[slot] = 0;
}

void bot_mirar(int origem_x, int alvo_x, int vento, int erro_u, unsigned (*rnd)(void), int *vx, int *vy) {
    const int vy_fixo = -24;
    int lado = alvo_x >= origem_x ? 1 : -1, melhor = 0;
    float menor = 1e9f;
    for (int u = 0; u <= REDE_V_MAX; u++) {
        Bomba b;
        bomba_iniciar(&b, origem_x, BOMBA_REL, lado * u, vy_fixo, vento);
        while (bomba_tick(&b)) {}
        float erro = b.x - alvo_x;
        if (erro < 0) erro = -erro;
        if (erro < menor) { menor = erro; melhor = lado * u; }
    }
    if (erro_u > 0) melhor += (int)(rnd() % (unsigned)(2 * erro_u + 1)) - erro_u;
    if (melhor > REDE_V_MAX) melhor = REDE_V_MAX;
    if (melhor < -REDE_V_MAX) melhor = -REDE_V_MAX;
    *vx = melhor;
    *vy = vy_fixo;
}

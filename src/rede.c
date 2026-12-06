#include "rede.h"

static void p16(unsigned char *b, unsigned v) { b[0] = (unsigned char)v; b[1] = (unsigned char)(v >> 8); }
static void p32(unsigned char *b, unsigned v) { p16(b, v & 0xFFFF); p16(b + 2, v >> 16); }
static unsigned g16(const unsigned char *b) { return (unsigned)b[0] | (unsigned)b[1] << 8; }
static unsigned g32(const unsigned char *b) { return g16(b) | g16(b + 2) << 16; }
static int gs16(const unsigned char *b) { unsigned v = g16(b); return v >= 0x8000 ? (int)v - 0x10000 : (int)v; }

static int valida(const RedeMsg *m, int n_bichos) {
    return m->tipo >= 0 && m->tipo < REDE_N_TIPOS && m->bicho >= 0 && m->bicho < n_bichos && m->acao >= 0 &&
           m->acao < RA_N && m->x_rel >= 0 && m->x_rel <= REDE_REL_MAX && m->y_rel >= 0 && m->y_rel <= REDE_REL_MAX &&
           m->vx >= -REDE_V_MAX && m->vx <= REDE_V_MAX && m->vy >= -REDE_V_MAX && m->vy <= REDE_V_MAX;
}

int rede_codificar(const RedeMsg *m, unsigned char out[REDE_TAM_MSG]) {
    if (!valida(m, 256)) return 0;
    out[0] = REDE_VERSAO;
    out[1] = (unsigned char)m->tipo;
    p16(out + 2, 0);
    p32(out + 4, m->seq);
    out[8] = (unsigned char)m->bicho;
    out[9] = (unsigned char)m->acao;
    p16(out + 10, (unsigned)m->x_rel);
    p16(out + 12, (unsigned)m->y_rel);
    p16(out + 14, (unsigned)m->vx & 0xFFFF);
    p16(out + 16, (unsigned)m->vy & 0xFFFF);
    p32(out + 18, m->ts_ms);
    return 1;
}

int rede_decodificar(const unsigned char *buf, size_t n, int n_bichos, RedeMsg *out) {
    if (!buf || n != REDE_TAM_MSG || buf[0] != REDE_VERSAO || g16(buf + 2) != 0) return 0;
    RedeMsg m = { .tipo = buf[1], .seq = g32(buf + 4), .bicho = buf[8], .acao = buf[9],
                  .x_rel = (int)g16(buf + 10), .y_rel = (int)g16(buf + 12),
                  .vx = gs16(buf + 14), .vy = gs16(buf + 16), .ts_ms = g32(buf + 18) };
    if (!valida(&m, n_bichos)) return 0;
    *out = m;
    return 1;
}

void rede_peer_init(RedePeer *p) {
    p->ultimo_seq = 0;
    p->visto = 0;
    p->fichas = REDE_MSG_POR_S;
    p->ultima_ficha_ms = 0;
}

int rede_peer_aceita(RedePeer *p, const RedeMsg *m, unsigned agora_ms) {
    /* diferença com sinal em 32 bits: o relógio do peer pode dar a volta */
    if (p->visto && (int)(m->seq - p->ultimo_seq) <= 0) return 0;
    if (p->visto) {
        float dt = (float)(unsigned)(agora_ms - p->ultima_ficha_ms) / 1000.0f;
        p->fichas += dt * REDE_MSG_POR_S;
        if (p->fichas > REDE_MSG_POR_S) p->fichas = REDE_MSG_POR_S;
    }
    p->ultima_ficha_ms = agora_ms;
    if (p->fichas < 1.0f) return 0;
    p->fichas -= 1.0f;
    p->visto = 1;
    p->ultimo_seq = m->seq;
    return 1;
}

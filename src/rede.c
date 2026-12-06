#include "rede.h"

#include <stdio.h>
#include <string.h>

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

static int host_valido(const char *h, size_t n) {
    if (n == 0 || n > 253 || h[0] == '.' || h[0] == '-') return 0;
    for (size_t i = 0; i < n; i++) {
        char c = h[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-')) return 0;
    }
    return 1;
}

int rede_convite_ler(const char *txt, RedeConvite *out) {
    char t[400];
    size_t n = txt ? strlen(txt) : 0;
    while (n && (txt[n - 1] == ' ' || txt[n - 1] == '\r' || txt[n - 1] == '\n' || txt[n - 1] == '\t')) n--;
    while (n && (*txt == ' ' || *txt == '\r' || *txt == '\n' || *txt == '\t')) { txt++; n--; }
    if (n == 0 || n >= sizeof t) return 0;
    memcpy(t, txt, n);
    t[n] = 0;

    RedeConvite c = { 0 };
    const char *p = t;
    if (strncmp(p, "wss://", 6) == 0) { c.seguro = 1; p += 6; }
    else if (strncmp(p, "ws://", 5) == 0) p += 5;
    else return 0;

    const char *fim_host = p;
    while (*fim_host && *fim_host != ':' && *fim_host != '/') fim_host++;
    size_t nh = (size_t)(fim_host - p);
    if (!host_valido(p, nh)) return 0;
    memcpy(c.host, p, nh);
    c.host[nh] = 0;
    p = fim_host;

    c.porta = c.seguro ? 443 : 80;
    if (*p == ':') {
        int v = 0, digitos = 0;
        for (p++; *p >= '0' && *p <= '9'; p++) { v = v * 10 + (*p - '0'); if (++digitos > 5) return 0; }
        if (digitos == 0 || v < 1 || v > 65535) return 0;
        c.porta = v;
    }
    /* sem TLS só pra a própria máquina: um amigo de verdade tem que vir por wss */
    if (!c.seguro && strcmp(c.host, "127.0.0.1") != 0 && strcmp(c.host, "localhost") != 0) return 0;

    if (strncmp(p, "/?sala=", 7) != 0) return 0;
    p += 7;
    if (strlen(p) != 32) return 0;
    for (int i = 0; i < 32; i++)
        if (!((p[i] >= '0' && p[i] <= '9') || (p[i] >= 'a' && p[i] <= 'f'))) return 0;
    memcpy(c.sala, p, 33);
    *out = c;
    return 1;
}

int rede_convite_montar(const char *relay, const unsigned char rnd[16], char *out, size_t n) {
    static const char hex[] = "0123456789abcdef";
    char sala[33];
    for (int i = 0; i < 16; i++) { sala[2 * i] = hex[rnd[i] >> 4]; sala[2 * i + 1] = hex[rnd[i] & 15]; }
    sala[32] = 0;
    size_t r = relay ? strlen(relay) : 0;
    while (r && relay[r - 1] == '/') r--;
    int k = snprintf(out, n, "%.*s/?sala=%s", (int)r, relay ? relay : "", sala);
    RedeConvite c;
    return k > 0 && (size_t)k < n && rede_convite_ler(out, &c);
}

int rede_acao_do_estado(Estado e) {
    switch (e) {
    case E_ANDANDO: return RA_ANDANDO;
    case E_SENTADO: return RA_SENTADO;
    case E_DORMINDO: return RA_DORMINDO;
    case E_ACENO: return RA_ACENANDO;
    case E_CORRENDO: return RA_CORRENDO;
    case E_CHUTANDO: return RA_CHUTANDO;
    case E_PEGO: return RA_PEGO;
    case E_CAINDO: case E_SALTO: return RA_NO_AR;
    default: return RA_PARADO;
    }
}

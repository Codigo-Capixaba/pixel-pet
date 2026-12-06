#include "rede.h"

#include <stdio.h>
#include <string.h>

static void p16(unsigned char *b, unsigned v) { b[0] = (unsigned char)v; b[1] = (unsigned char)(v >> 8); }
static void p32(unsigned char *b, unsigned v) { p16(b, v & 0xFFFF); p16(b + 2, v >> 16); }
static unsigned g16(const unsigned char *b) { return (unsigned)b[0] | (unsigned)b[1] << 8; }
static unsigned g32(const unsigned char *b) { return g16(b) | g16(b + 2) << 16; }
static int gs16(const unsigned char *b) { unsigned v = g16(b); return v >= 0x8000 ? (int)v - 0x10000 : (int)v; }

static int valida(const RedeMsg *m, int n_bichos) {
    return m->tipo >= 0 && m->tipo < REDE_N_TIPOS && m->slot >= 0 && m->slot < REDE_MAX_PEERS && m->bicho >= 0 && m->bicho < n_bichos && m->acao >= 0 &&
           m->acao < RA_N && m->x_rel >= 0 && m->x_rel <= REDE_REL_MAX && m->y_rel >= 0 && m->y_rel <= REDE_REL_MAX &&
           m->vx >= -REDE_V_MAX && m->vx <= REDE_V_MAX && m->vy >= -REDE_V_MAX && m->vy <= REDE_V_MAX;
}

int rede_codificar(const RedeMsg *m, unsigned char out[REDE_TAM_MSG]) {
    if (!valida(m, 256)) return 0;
    out[0] = REDE_VERSAO;
    out[1] = (unsigned char)m->tipo;
    out[2] = (unsigned char)m->slot;
    out[3] = 0;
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
    if (!buf || n != REDE_TAM_MSG || buf[0] != REDE_VERSAO || buf[3] != 0) return 0;
    RedeMsg m = { .tipo = buf[1], .slot = buf[2], .seq = g32(buf + 4), .bicho = buf[8], .acao = buf[9],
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

static int hex_minusculo(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }
static int hex_valor(char c) { return c <= '9' ? c - '0' : c - 'a' + 10; }

static int host_valido(const char *h, size_t n) {
    if (n == 0 || n > 253 || h[0] == '.' || h[0] == '-') return 0;
    for (size_t i = 0; i < n; i++) {
        char c = h[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-')) return 0;
    }
    return 1;
}

/* IPv4 literal estrito (4 octetos decimais, sem zero à esquerda) em 10/8, 172.16/12 ou 192.168/16. */
static int ipv4_privado(const char *h) {
    int o[4], n = 0;
    while (n < 4) {
        if (*h < '0' || *h > '9') return 0;
        int v = 0, d = 0;
        if (*h == '0' && h[1] >= '0' && h[1] <= '9') return 0;
        while (*h >= '0' && *h <= '9') { v = v * 10 + (*h++ - '0'); if (++d > 3) return 0; }
        if (v > 255) return 0;
        o[n++] = v;
        if (n < 4) { if (*h++ != '.') return 0; }
    }
    if (*h) return 0;
    return o[0] == 10 || (o[0] == 172 && o[1] >= 16 && o[1] <= 31) || (o[0] == 192 && o[1] == 168);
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
    /* sem TLS só na própria máquina ou na rede local: pela internet tem que ser wss */
    if (!c.seguro && strcmp(c.host, "127.0.0.1") != 0 && strcmp(c.host, "localhost") != 0 && !ipv4_privado(c.host)) return 0;

    if (strncmp(p, "/?sala=", 7) != 0) return 0;
    p += 7;
    if (strlen(p) != 32 + 1 + 32 || p[32] != '#') return 0;
    for (int i = 0; i < 32; i++)
        if (!hex_minusculo(p[i]) || !hex_minusculo(p[33 + i])) return 0;
    memcpy(c.sala, p, 32);
    memcpy(c.segredo, p + 33, 32);
    for (int i = 0; i < 16; i++) c.chave[i] = (unsigned char)(hex_valor(c.segredo[2 * i]) << 4 | hex_valor(c.segredo[2 * i + 1]));
    *out = c;
    return 1;
}

static void hex_de(const unsigned char *b, char out[33]) {
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 16; i++) { out[2 * i] = hex[b[i] >> 4]; out[2 * i + 1] = hex[b[i] & 15]; }
    out[32] = 0;
}

int rede_convite_montar(const char *relay, const unsigned char rnd_sala[16], const unsigned char rnd_segredo[16], char *out, size_t n) {
    char sala[33], segredo[33];
    hex_de(rnd_sala, sala);
    hex_de(rnd_segredo, segredo);
    size_t r = relay ? strlen(relay) : 0;
    while (r && relay[r - 1] == '/') r--;
    int k = snprintf(out, n, "%.*s/?sala=%s#%s", (int)r, relay ? relay : "", sala, segredo);
    RedeConvite c;
    return k > 0 && (size_t)k < n && rede_convite_ler(out, &c);
}

/* SHA-256 (FIPS 180-4) e HMAC (RFC 2104) próprios: sem dependência, e testáveis com os vetores públicos */
static unsigned giro(unsigned x, int n) { return x >> n | x << (32 - n); }

static void comprimir(unsigned h[8], const unsigned char *bl) {
    static const unsigned K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
    unsigned w[64], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 16; i++) w[i] = (unsigned)bl[4 * i] << 24 | (unsigned)bl[4 * i + 1] << 16 | (unsigned)bl[4 * i + 2] << 8 | bl[4 * i + 3];
    for (int i = 16; i < 64; i++) {
        unsigned s0 = giro(w[i - 15], 7) ^ giro(w[i - 15], 18) ^ (w[i - 15] >> 3);
        unsigned s1 = giro(w[i - 2], 17) ^ giro(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    for (int i = 0; i < 64; i++) {
        unsigned t1 = hh + (giro(e, 6) ^ giro(e, 11) ^ giro(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
        unsigned t2 = (giro(a, 2) ^ giro(a, 13) ^ giro(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}

static void sha256(const unsigned char *d, size_t n, unsigned char out[32]) {
    unsigned h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    unsigned char bl[128];
    size_t i = 0;
    for (; i + 64 <= n; i += 64) comprimir(h, d + i);
    size_t resto = n - i, total = resto + 1 + 8 <= 64 ? 64 : 128;
    memcpy(bl, d + i, resto);
    memset(bl + resto, 0, total - resto);
    bl[resto] = 0x80;
    unsigned long long bits = (unsigned long long)n * 8;
    for (int k = 0; k < 8; k++) bl[total - 1 - k] = (unsigned char)(bits >> (8 * k));
    comprimir(h, bl);
    if (total == 128) comprimir(h, bl + 64);
    for (int k = 0; k < 8; k++) { out[4 * k] = (unsigned char)(h[k] >> 24); out[4 * k + 1] = (unsigned char)(h[k] >> 16); out[4 * k + 2] = (unsigned char)(h[k] >> 8); out[4 * k + 3] = (unsigned char)h[k]; }
}

void rede_hmac_sha256(const unsigned char *chave, size_t nc, const unsigned char *dados, size_t n, unsigned char out[32]) {
    unsigned char k[64] = { 0 }, tmp[64 + 192], interno[32];
    if (nc > 64) { sha256(chave, nc, k); } else if (nc) { memcpy(k, chave, nc); }
    if (n > 192) n = 192;
    for (int i = 0; i < 64; i++) tmp[i] = k[i] ^ 0x36;
    memcpy(tmp + 64, dados, n);
    sha256(tmp, 64 + n, interno);
    for (int i = 0; i < 64; i++) tmp[i] = k[i] ^ 0x5c;
    memcpy(tmp + 64, interno, 32);
    sha256(tmp, 64 + 32, out);
}

static void selo(const RedeConvite *c, const unsigned char msg[REDE_TAM_MSG], unsigned char mac[REDE_TAM_MAC]) {
    unsigned char dados[32 + REDE_TAM_MSG], full[32];
    memcpy(dados, c->sala, 32); /* amarra a mensagem à sala */
    memcpy(dados + 32, msg, REDE_TAM_MSG);
    rede_hmac_sha256(c->chave, sizeof c->chave, dados, sizeof dados, full);
    memcpy(mac, full, REDE_TAM_MAC);
}

void rede_selar(const RedeConvite *c, const unsigned char msg[REDE_TAM_MSG], unsigned char pacote[REDE_TAM_PACOTE]) {
    memcpy(pacote, msg, REDE_TAM_MSG);
    selo(c, msg, pacote + REDE_TAM_MSG);
}

int rede_abrir(const RedeConvite *c, const unsigned char *pacote, size_t n, unsigned char msg[REDE_TAM_MSG]) {
    unsigned char mac[REDE_TAM_MAC];
    unsigned char dif = 0;
    if (!pacote || n != REDE_TAM_PACOTE) return 0;
    selo(c, pacote, mac);
    for (int i = 0; i < REDE_TAM_MAC; i++) dif |= (unsigned char)(mac[i] ^ pacote[REDE_TAM_MSG + i]); /* tempo constante */
    if (dif) return 0;
    memcpy(msg, pacote, REDE_TAM_MSG);
    return 1;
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

int rede_vel_codificar(float v, int d) {
    if (d <= 0) return 0;
    float u = v * 16.0f / (float)d;
    int r = (int)(u < 0 ? u - 0.5f : u + 0.5f);
    return r < -REDE_V_MAX ? -REDE_V_MAX : r > REDE_V_MAX ? REDE_V_MAX : r;
}

float rede_vel_decodificar(int u, int d) {
    return (float)u * (float)d / 16.0f;
}

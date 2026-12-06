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
           m->acao < (m->tipo == REDE_TIRO ? REDE_ACAO_TIRO_N : RA_N) && m->x_rel >= 0 && m->x_rel <= REDE_REL_MAX && m->y_rel >= 0 && m->y_rel <= REDE_REL_MAX &&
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

/* ---------- relay embutido: SHA-1, base64 e quadros WebSocket ---------- */

static unsigned rol(unsigned v, int n) { return v << n | v >> (32 - n); }

void rede_sha1(const unsigned char *dados, size_t n, unsigned char out[20]) {
    unsigned h[5] = { 0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u };
    unsigned char bloco[128];
    size_t resto = n % 64, pad = resto < 56 ? 64 : 128, feitos = n - resto;
    memcpy(bloco, dados + feitos, resto);
    bloco[resto] = 0x80;
    memset(bloco + resto + 1, 0, pad - resto - 1);
    unsigned long long bits = (unsigned long long)n * 8;
    for (int i = 0; i < 8; i++) bloco[pad - 1 - i] = (unsigned char)(bits >> (8 * i));
    for (size_t off = 0; off < feitos + pad; off += 64) {
        const unsigned char *b = off < feitos ? dados + off : bloco + (off - feitos);
        unsigned w[80];
        for (int i = 0; i < 16; i++) w[i] = (unsigned)b[4 * i] << 24 | (unsigned)b[4 * i + 1] << 16 | (unsigned)b[4 * i + 2] << 8 | b[4 * i + 3];
        for (int i = 16; i < 80; i++) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        unsigned a = h[0], bb = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; i++) {
            unsigned f, k;
            if (i < 20) { f = (bb & c) | (~bb & d); k = 0x5A827999u; }
            else if (i < 40) { f = bb ^ c ^ d; k = 0x6ED9EBA1u; }
            else if (i < 60) { f = (bb & c) | (bb & d) | (c & d); k = 0x8F1BBCDCu; }
            else { f = bb ^ c ^ d; k = 0xCA62C1D6u; }
            unsigned t = rol(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rol(bb, 30); bb = a; a = t;
        }
        h[0] += a; h[1] += bb; h[2] += c; h[3] += d; h[4] += e;
    }
    for (int i = 0; i < 5; i++) { out[4 * i] = (unsigned char)(h[i] >> 24); out[4 * i + 1] = (unsigned char)(h[i] >> 16); out[4 * i + 2] = (unsigned char)(h[i] >> 8); out[4 * i + 3] = (unsigned char)h[i]; }
}

void rede_ws_aceite(const char chave[24], char out[29]) {
    static const char GUID[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    unsigned char junto[24 + sizeof GUID - 1], h[20];
    memcpy(junto, chave, 24);
    memcpy(junto + 24, GUID, sizeof GUID - 1);
    rede_sha1(junto, sizeof junto, h);
    int o = 0;
    for (int i = 0; i < 20; i += 3) {
        unsigned v = (unsigned)h[i] << 16 | (i + 1 < 20 ? (unsigned)h[i + 1] << 8 : 0) | (i + 2 < 20 ? h[i + 2] : 0u);
        out[o++] = b64[v >> 18 & 63];
        out[o++] = b64[v >> 12 & 63];
        out[o++] = i + 1 < 20 ? b64[v >> 6 & 63] : '=';
        out[o++] = i + 2 < 20 ? b64[v & 63] : '=';
    }
    out[o] = 0;
}

static int igual_ci(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
        if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
        if (x != y) return 0;
    }
    return 1;
}

static int contem_ci(const char *s, size_t n, const char *agulha) {
    size_t m = strlen(agulha);
    for (size_t i = 0; i + m <= n; i++) if (igual_ci(s + i, agulha, m)) return 1;
    return 0;
}

static int chave_ws_valida(const char *v) {
    for (int i = 0; i < 22; i++) {
        char c = v[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+' || c == '/')) return 0;
    }
    return v[22] == '=' && v[23] == '=';
}

int rede_ws_pedido(const char *req, size_t n, const char sala[33], char chave[25]) {
    char t[2048];
    if (n == 0 || n >= sizeof t) return 0;
    memcpy(t, req, n);
    t[n] = 0;
    if (strlen(t) != n) return 0; /* byte nulo no meio */
    char linha1[64];
    snprintf(linha1, sizeof linha1, "GET /?sala=%s HTTP/1.1\r\n", sala);
    size_t l1 = strlen(linha1);
    if (n < l1 || memcmp(t, linha1, l1) != 0) return 0;
    int upgrade = 0, conexao = 0, versao = 0, tem_chave = 0;
    const char *p = t + l1;
    while (*p && !(p[0] == '\r' && p[1] == '\n')) {
        const char *fim = strstr(p, "\r\n");
        const char *dp = memchr(p, ':', fim ? (size_t)(fim - p) : strlen(p));
        if (!fim || !dp) return 0;
        size_t nn = (size_t)(dp - p);
        const char *v = dp + 1;
        while (*v == ' ') v++;
        size_t nv = (size_t)(fim - v);
        if (nn == 7 && igual_ci(p, "upgrade", 7)) upgrade = contem_ci(v, nv, "websocket");
        else if (nn == 10 && igual_ci(p, "connection", 10)) conexao = contem_ci(v, nv, "upgrade");
        else if (nn == 21 && igual_ci(p, "sec-websocket-version", 21)) versao = nv == 2 && v[0] == '1' && v[1] == '3';
        else if (nn == 17 && igual_ci(p, "sec-websocket-key", 17)) {
            if (nv != 24 || !chave_ws_valida(v)) return 0;
            memcpy(chave, v, 24);
            chave[24] = 0;
            tem_chave = 1;
        }
        p = fim + 2;
    }
    return upgrade && conexao && versao && tem_chave;
}

int rede_ws_cabecalho(const unsigned char *b, size_t n, RedeWsQuadro *q) {
    if (n < 2) return 0;
    if ((b[0] & 0xF0) != 0x80) return -1;           /* fragmentado ou RSV ligado */
    int op = b[0] & 0x0F;
    if (op != REDE_WS_BIN && op != REDE_WS_FECHAR && op != REDE_WS_PING && op != REDE_WS_PONG) return -1;
    if (!(b[1] & 0x80)) return -1;                   /* cliente sempre mascara */
    size_t len = b[1] & 0x7F;
    if (len > 125) return -1;
    if (n < 6) return 0;
    q->op = op;
    q->len = len;
    memcpy(q->mascara, b + 2, 4);
    return 6;
}

void rede_ws_desmascarar(unsigned char *dados, size_t n, const unsigned char mascara[4]) {
    for (size_t i = 0; i < n; i++) dados[i] ^= mascara[i & 3];
}

size_t rede_ws_quadro_servidor(int op, const unsigned char *dados, size_t n, unsigned char *out) {
    out[0] = (unsigned char)(0x80 | op);
    out[1] = (unsigned char)n;
    if (n) memcpy(out + 2, dados, n);
    return n + 2;
}

int rede_ip_privado(unsigned ip) {
    unsigned a = ip >> 24, b = ip >> 16 & 255;
    return a == 10 || a == 127 || (a == 172 && b >= 16 && b <= 31) || (a == 192 && b == 168);
}

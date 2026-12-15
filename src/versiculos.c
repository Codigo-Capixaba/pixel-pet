#include "versiculos.h"

#include <string.h>

#define VERS_SEP " \xe2\x80\x94 " /* " — ": 5 bytes */

static int digito(char c) { return c >= '0' && c <= '9'; }

static int cps(const char *s, int n) { /* caracteres (code points) nos n bytes */
    int k = 0;
    for (int i = 0; i < n; i++) k += ((unsigned char)s[i] & 0xC0) != 0x80;
    return k;
}

/* "<Livro> <cap>:<vers>": livro não vazio; capítulo e versículo com dígitos; depois, só dígitos, '-', ',' e '–' */
static int ref_valida(const char *r, int n) {
    int esp = n - 1;
    while (esp >= 0 && r[esp] != ' ') esp--;
    if (esp <= 0) return 0;
    const char *p = r + esp + 1, *fim = r + n;
    if (p >= fim || !digito(*p)) return 0;
    while (p < fim && digito(*p)) p++;
    if (p >= fim || *p++ != ':' || p >= fim || !digito(*p)) return 0;
    while (p < fim) {
        if (digito(*p) || *p == '-' || *p == ',') p++;
        else if (fim - p >= 3 && !memcmp(p, "\xe2\x80\x93", 3)) p += 3;
        else return 0;
    }
    return 1;
}

int versiculo_texto(const char *linha, char *out, int max) {
    const char *s = linha, *e;
    while (*s == ' ' || *s == '\t') s++;
    for (e = s; *e && *e != '\n' && *e != '\r'; e++) {}
    while (e > s && (e[-1] == ' ' || e[-1] == '\t')) e--;
    if (e == s || *s == '#') return 0;
    const char *sep = NULL;
    for (const char *p = s; p + 5 <= e; p++)
        if (!memcmp(p, VERS_SEP, 5)) sep = p; /* o último: o texto pode ter travessão */
    if (!sep) return 0;
    const char *tf = sep, *r = sep + 5;
    while (tf > s && (tf[-1] == ' ' || tf[-1] == '\t')) tf--;
    while (r < e && (*r == ' ' || *r == '\t')) r++;
    int nt = (int)(tf - s), nr = (int)(e - r);
    if (!nt || !ref_valida(r, nr) || !utf8_valido(s, (int)(e - s))) return 0;
    if (cps(s, nt) + 1 + cps(r, nr) > VERS_MAX || nt + 1 + nr > max - 1) return 0;
    if (out) {
        memcpy(out, s, (size_t)nt);
        out[nt] = '\n';
        memcpy(out + nt + 1, r, (size_t)nr);
        out[nt + 1 + nr] = 0;
    }
    return 1;
}

static const char *prox_linha(const char *p) {
    while (*p && *p != '\n') p++;
    return *p ? p + 1 : p;
}

int ler_versiculos(const char *txt, int *ini, int max) {
    const char *p = txt;
    if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3;
    int n = 0;
    for (; *p && n < max; p = prox_linha(p))
        if (versiculo_texto(p, NULL, AVISO_TXT)) ini[n++] = (int)(p - txt);
    return n;
}

unsigned hash_texto(const char *s, int n) {
    unsigned h = 0x811C9DC5u;
    for (int i = 0; i < n; i++) h = (h ^ (unsigned char)s[i]) * 0x01000193u;
    return h;
}

static unsigned sorteio(unsigned *s) { /* xorshift32 */
    unsigned x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}

static unsigned semear(unsigned semente) { /* sementes vizinhas (dias seguidos) viram sequências diferentes */
    unsigned s = (semente * 2654435761u) ^ 0x9E3779B9u;
    if (!s) s = 1;
    for (int i = 0; i < 4; i++) sorteio(&s);
    return s;
}

int versiculos_agenda(unsigned semente, int inicio, int *out, int max) {
    int ini = inicio > VERS_INI ? inicio : VERS_INI, resto = VERS_FIM - ini, janela = VERS_FIM - VERS_INI;
    if (resto <= 0 || max <= 0) return 0;
    int n = (2 * VERS_POR_DIA * resto + janela) / (2 * janela); /* round(VERS_POR_DIA x resto / janela) */
    int cabe = (resto - 1) / VERS_ESPACO_S + 1;
    if (n > cabe) n = cabe;
    if (n > max) n = max;
    if (n <= 0) return 0;
    /* n pontos em [0, livre), em ordem, e o i-ésimo anda i x espaço: uniforme entre as agendas válidas */
    int livre = resto - (n - 1) * VERS_ESPACO_S;
    unsigned s = semear(semente);
    for (int i = 0; i < n; i++) {
        int v = (int)(sorteio(&s) % (unsigned)livre), k = i;
        for (; k > 0 && out[k - 1] > v; k--) out[k] = out[k - 1];
        out[k] = v;
    }
    for (int i = 0; i < n; i++) out[i] += ini + i * VERS_ESPACO_S;
    return n;
}

void embaralhar(unsigned semente, int *v, int n) {
    unsigned s = semear(semente);
    for (int i = 0; i < n; i++) v[i] = i;
    for (int i = n - 1; i > 0; i--) {
        int j = (int)(sorteio(&s) % (unsigned)(i + 1)), t = v[i];
        v[i] = v[j];
        v[j] = t;
    }
}

int versiculos_ordem(OrdemVers *o, unsigned hash, int n, unsigned semente_nova, int *ordem) {
    int novo = o->hash != hash || o->n != n || o->pos < 0 || o->pos > n;
    if (novo) *o = (OrdemVers){ hash, semente_nova, n, 0, -1 };
    embaralhar(o->semente, ordem, n);
    return novo;
}

int versiculo_da_vez(OrdemVers *o, int *ordem) {
    if (o->n <= 0) return -1;
    if (o->pos >= o->n) { /* a lista acabou: embaralha de novo, sem começar pelo último que apareceu */
        do {
            o->semente = o->semente * 1664525u + 1013904223u;
            embaralhar(o->semente, ordem, o->n);
        } while (o->n > 1 && ordem[0] == o->ultimo);
        o->pos = 0;
    }
    return ordem[o->pos];
}

void versiculo_mostrado(OrdemVers *o, const int *ordem, int indice) {
    o->ultimo = indice;
    if (o->pos < o->n && ordem[o->pos] == indice) o->pos++;
}

int versiculo_vencido(long long devido, long long agora, const CtxAviso *c) {
    long long atraso = agora - devido;
    return c->rot == ROT_NOITE || atraso >= VERS_ATRASO_S || (c->reuniao && atraso >= VERS_REUNIAO_S);
}

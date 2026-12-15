#include "avisos.h"

#include <stdio.h>
#include <string.h>

int aviso_pode(TipoAviso t, const CtxAviso *c) {
    if (c->ocupado || c->tela_cheia) return 0;
    switch (t) {
    case AV_REUNIAO_0: case AV_REUNIAO_3: case AV_REUNIAO_60: case AV_LEMBRETE: case AV_RESPOSTA:
        return 1; /* têm hora ou foram pedidos: aparecem mesmo com o usuário parado */
    case AV_EMAIL: case AV_RECADO: case AV_FIM:
        return c->presente;
    default:
        return c->presente && c->rot != ROT_NOITE && !c->reuniao;
    }
}

int aviso_preempta(TipoAviso novo, TipoAviso exibido) {
    return novo <= AV_RESPOSTA && novo < exibido;
}

static void juntar_nome(Aviso *d, const char *nome) {
    for (int i = 0; i < d->n && i < AVISO_NOMES; i++)
        if (!strcmp(d->nomes[i], nome)) return; /* mesma sessão de novo */
    if (d->n < AVISO_NOMES) {
        strncpy(d->nomes[d->n], nome, AVISO_NOME - 1);
        d->nomes[d->n][AVISO_NOME - 1] = 0;
    }
    d->n++;
}

void aviso_juntar_fim(Aviso *d, const Aviso *a) {
    for (int k = 0; k < a->n && k < AVISO_NOMES; k++) juntar_nome(d, a->nomes[k]);
    if (a->n > AVISO_NOMES) d->n += a->n - AVISO_NOMES;
    if (a->expira > d->expira) d->expira = a->expira;
    texto_terminou((const char (*)[AVISO_NOME])d->nomes, d->n, d->texto, AVISO_TXT);
}

int fila_por(Fila *f, const Aviso *a) {
    for (int i = 0; i < f->n; i++) {
        if (f->a[i].tipo != a->tipo) continue;
        if (a->tipo == AV_FIM) { aviso_juntar_fim(&f->a[i], a); return 1; }
        if (a->tipo == AV_VERSICULO) { fila_tirar(f, i, NULL); break; } /* um só esperando: o novo toma o lugar */
    }
    if (f->n == FILA_MAX) {
        int pior = 0;
        for (int i = 1; i < f->n; i++)
            if (f->a[i].tipo >= f->a[pior].tipo) pior = i;
        if (f->a[pior].tipo <= a->tipo) return 0;
        fila_tirar(f, pior, NULL);
    }
    f->a[f->n++] = *a;
    return 1;
}

int fila_proximo(const Fila *f, const CtxAviso *c) {
    int melhor = -1;
    for (int i = 0; i < f->n; i++)
        if ((melhor < 0 || f->a[i].tipo < f->a[melhor].tipo) && aviso_pode(f->a[i].tipo, c)) melhor = i;
    return melhor;
}

void fila_tirar(Fila *f, int i, Aviso *out) {
    if (out) *out = f->a[i];
    for (; i < f->n - 1; i++) f->a[i] = f->a[i + 1];
    f->n--;
}

int fila_expirar(Fila *f, long long agora) {
    int n = 0;
    for (int i = 0; i < f->n;)
        if (f->a[i].expira && f->a[i].expira <= agora) { fila_tirar(f, i, NULL); n++; }
        else i++;
    return n;
}

long long aviso_fecha(const Aviso *a, long long agora) {
    switch (a->tipo) {
    case AV_REUNIAO_0:  return a->ref + 600 > agora ? a->ref + 600 : agora + 60;
    case AV_REUNIAO_3:  return a->ref > agora ? a->ref : agora + 60;
    case AV_REUNIAO_60: case AV_VERSICULO: return agora + 60;
    case AV_EMAIL:      return agora + 20;
    case AV_FIM:        return agora + 8;
    case AV_PAUSA: case AV_CHUVA: case AV_AR: return agora + 30;
    default:            return 0; /* lembrete e recado: só com o clique */
    }
}

static int volta_um(const char *s, int k) { /* começo do caractere anterior */
    do k--; while (k > 0 && ((unsigned char)s[k] & 0xC0) == 0x80);
    return k;
}

int truncar_cp(const char *s, int n, char *out, int max) {
    if (max <= 0) return 0;
    int k = 0;
    for (int cp = 0; s[k] && cp < n; cp++)
        do k++; while (((unsigned char)s[k] & 0xC0) == 0x80);
    int cortou = s[k] != 0;
    if (cortou && k > 0) k = volta_um(s, k); /* o "…" conta como o último caractere */
    while (k > 0 && k + (cortou ? 3 : 0) > max - 1) { /* não cabe nos bytes: corta mais */
        if (cortou) k = volta_um(s, k);
        cortou = 1;
    }
    memcpy(out, s, (size_t)k);
    if (cortou && k + 3 <= max - 1) { memcpy(out + k, "\xe2\x80\xa6", 3); k += 3; }
    out[k] = 0;
    return k;
}

int contar_codepoints(const char *s) {
    int n = 0;
    for (; *s; s++) n += ((unsigned char)*s & 0xC0) != 0x80;
    return n;
}

void texto_terminou(const char nomes[][AVISO_NOME], int n, char *out, int max) {
    char a[AVISO_NOME], b[AVISO_NOME], c[AVISO_NOME];
    truncar_cp(nomes[0][0] ? nomes[0] : FIM_SEM_NOME, FIM_NOME, a, sizeof a);
    if (n <= 1) { snprintf(out, (size_t)max, "%s terminou!", a); return; }
    truncar_cp(nomes[1][0] ? nomes[1] : FIM_SEM_NOME, FIM_NOME, b, sizeof b);
    if (n == 2) { snprintf(out, (size_t)max, "%s e %s terminaram!", a, b); return; }
    if (n == 3) {
        truncar_cp(nomes[2][0] ? nomes[2] : FIM_SEM_NOME, FIM_NOME, c, sizeof c);
        snprintf(out, (size_t)max, "%s, %s e %s terminaram!", a, b, c);
        return;
    }
    snprintf(out, (size_t)max, "%s, %s e mais %d terminaram!", a, b, n - 2);
}

int pausa_tick(Pausa *p, long long agora_s, long long ocioso_s, Rotina r) {
    int ciclo = p->ciclo_s > 0 ? p->ciclo_s : PAUSA_CICLO_S, lim = p->ocioso_s > 0 ? p->ocioso_s : PAUSA_OCIOSO_S;
    if (!p->iniciado || ocioso_s >= lim || r != ROT_LIVRE) {
        p->iniciado = 1;
        p->inicio = agora_s;
        return 0;
    }
    if (agora_s - p->inicio < ciclo) return 0;
    p->inicio = agora_s;
    return 1;
}

/* grava o code point em UTF-8; devolve quantos bytes */
static int utf8(unsigned cp, char *o) {
    if (cp < 0x80) { o[0] = (char)cp; return 1; }
    if (cp < 0x800) { o[0] = (char)(0xC0 | cp >> 6); o[1] = (char)(0x80 | (cp & 63)); return 2; }
    if (cp < 0x10000) {
        o[0] = (char)(0xE0 | cp >> 12); o[1] = (char)(0x80 | (cp >> 6 & 63)); o[2] = (char)(0x80 | (cp & 63));
        return 3;
    }
    o[0] = (char)(0xF0 | cp >> 18); o[1] = (char)(0x80 | (cp >> 12 & 63)); o[2] = (char)(0x80 | (cp >> 6 & 63));
    o[3] = (char)(0x80 | (cp & 63));
    return 4;
}

static int hex4(const char *s, unsigned *v) {
    *v = 0;
    for (int i = 0; i < 4; i++) {
        char c = s[i];
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return 0;
        *v = *v << 4 | (unsigned)d;
    }
    return 1;
}

static int espaco(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

int json_texto(const char *json, const char *chave, char *out, int max) {
    size_t k = strlen(chave);
    for (const char *p = strchr(json, '"'); p; p = strchr(p + 1, '"')) {
        if (strncmp(p + 1, chave, k) || p[k + 1] != '"') continue;
        const char *a = p;
        while (a > json && espaco(a[-1])) a--;
        if (a == json || (a[-1] != '{' && a[-1] != ',')) continue; /* valor que só parece chave */
        const char *v = p + k + 2;
        while (espaco(*v)) v++;
        if (*v != ':') continue;
        for (v++; espaco(*v); v++) {}
        int n = 0;
        if (*v != '"') { /* número, true, false, null */
            while (*v && *v != ',' && *v != '}' && *v != ']' && !espaco(*v) && n < max - 1) out[n++] = *v++;
            out[n] = 0;
            return n;
        }
        for (v++; *v && *v != '"'; v++) {
            char b[4];
            int nb = 1;
            b[0] = *v;
            if (*v == '\\' && v[1]) {
                v++;
                switch (*v) {
                case 'n': b[0] = '\n'; break;
                case 't': b[0] = '\t'; break;
                case 'r': b[0] = '\r'; break;
                case 'b': b[0] = '\b'; break;
                case 'f': b[0] = '\f'; break;
                case 'u': {
                    unsigned cp, lo;
                    if (!hex4(v + 1, &cp)) { b[0] = 'u'; break; }
                    v += 4;
                    if (cp >= 0xD800 && cp < 0xDC00 && v[1] == '\\' && v[2] == 'u' && hex4(v + 3, &lo) && lo >= 0xDC00 &&
                        lo < 0xE000) {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        v += 6;
                    } else if (cp >= 0xD800 && cp < 0xE000) {
                        cp = 0xFFFD; /* substituto sozinho */
                    }
                    nb = utf8(cp, b);
                    break;
                }
                default: b[0] = *v; /* \" \\ \/ */
                }
            } else if (((unsigned char)*v & 0xC0) == 0xC0) { /* caractere UTF-8 inteiro: não corta no meio */
                while (nb < 4 && ((unsigned char)v[nb] & 0xC0) == 0x80) { b[nb] = v[nb]; nb++; }
                v += nb - 1;
            }
            if (n + nb > max - 1) break;
            memcpy(out + n, b, (size_t)nb);
            n += nb;
        }
        out[n] = 0;
        return n;
    }
    if (max > 0) out[0] = 0;
    return -1;
}

long long dias_civis(int a, int m, int d) {
    long long y = a - (m <= 2);
    long long era = (y >= 0 ? y : y - 399) / 400;
    long long yoe = y - era * 400;
    long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void civil_de_dias(long long z, int *a, int *m, int *d) {
    z += 719468;
    long long era = (z >= 0 ? z : z - 146096) / 146097;
    long long doe = z - era * 146097;
    long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long long mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *a = (int)(yoe + era * 400 + (*m <= 2));
}

int data_valida(int a, int m, int d) {
    static const int dm[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (a < 1900 || a > 9999 || m < 1 || m > 12 || d < 1) return 0;
    int bis = (a % 4 == 0 && a % 100 != 0) || a % 400 == 0;
    return d <= dm[m - 1] + (m == 2 && bis);
}

/* ---------- recados ---------- */

int utf8_valido(const char *s, int n) {
    for (int i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        int k = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : -1;
        if (k < 0 || i + k >= n) return 0;
        for (; k; k--)
            if (((unsigned char)s[++i] & 0xC0) != 0x80) return 0;
    }
    return 1;
}

int ler_recado(const char *txt, char *out, int max) {
    const char *p = txt;
    if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3;
    if (max <= 0 || !utf8_valido(p, (int)strlen(p))) return -1;
    int k = 0, n = -1, vazias = 0, ult = 0, cortou = 0; /* n = -1: ainda sem título */
    out[0] = 0;
    while (*p && !cortou) {
        const char *ini = p, *fim = p;
        while (*fim && *fim != '\n' && *fim != '\r') fim++;
        p = *fim == '\r' && fim[1] == '\n' ? fim + 2 : *fim ? fim + 1 : fim;
        const char *e = fim;
        while (e > ini && (e[-1] == ' ' || e[-1] == '\t')) e--;
        if (n < 0) while (ini < e && (*ini == ' ' || *ini == '\t')) ini++;
        if (ini == e) { vazias += n >= 0; continue; } /* em branco: só fica se vier texto depois */
        for (; vazias >= 0; vazias--) {               /* as em branco que ficaram e a linha */
            if (n >= RECADO_LINHAS) { cortou = 1; break; }
            char linha[RECADO_COLUNAS * 4 + 8], tmp[RECADO_COLUNAS * 4 + 8];
            int nb = (int)(e - ini) < (int)sizeof tmp - 1 ? (int)(e - ini) : (int)sizeof tmp - 1;
            memcpy(tmp, ini, (size_t)nb);
            tmp[nb] = 0;
            int nl = vazias ? 0 : truncar_cp(tmp, n < 0 ? RECADO_TITULO : RECADO_COLUNAS, linha, sizeof linha);
            if (vazias) linha[0] = 0;
            if (k + (n >= 0) + nl > max - 1) { cortou = 1; break; }
            if (n >= 0) out[k++] = '\n';
            ult = k;
            memcpy(out + k, linha, (size_t)nl);
            k += nl;
            out[k] = 0;
            n++;
        }
        vazias = 0;
    }
    if (n < 0) return -1;
    if (cortou && n > 0 && ult + 3 <= max - 1) { /* não coube tudo: a última linha vira "…" */
        memcpy(out + ult, "\xe2\x80\xa6", 3);
        out[ult + 3] = 0;
    }
    return n;
}

#include "lembretes_md.h"
#include "avisos.h"
#include <stdio.h>
#include <string.h>

static int dig(const char *s, int n, int *v) {
    *v = 0;
    for (int i = 0; i < n; i++) {
        if (s[i] < '0' || s[i] > '9') return 0;
        *v = *v * 10 + s[i] - '0';
    }
    return 1;
}

static int branco(char c) { return c == ' ' || c == '\t'; }
static int fim_de_linha(char c) { return !c || c == '\n' || c == '\r'; }

/* "AAAA-MM-DD" no começo de s: 1 = data válida */
static int lmd_data(const char *s, long long *dia) {
    int a, m, d;
    if (!dig(s, 4, &a) || s[4] != '-' || !dig(s + 5, 2, &m) || s[7] != '-' || !dig(s + 8, 2, &d) ||
        !data_valida(a, m, d))
        return 0;
    *dia = dias_civis(a, m, d);
    return 1;
}

/* "HH:MM" ou "H:MM" no começo de s: bytes lidos; 0 = não é hora */
static int lmd_hora(const char *s, int *min) {
    int h, m, n = s[1] == ':' ? 1 : 2;
    if (!dig(s, n, &h) || s[n] != ':' || !dig(s + n + 1, 2, &m) || h > 23 || m > 59) return 0;
    if (s[n + 3] >= '0' && s[n + 3] <= '9') return 0;
    *min = h * 60 + m;
    return n + 3;
}

/* o texto numa linha só: controle vira branco, brancos seguidos viram um, sem as pontas, até LMD_TEXTO caracteres.
   1 = sobrou texto */
static int limpar_texto(const char *s, char *out, int max) {
    static char tmp[8192];
    int n = 0;
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p && n < (int)sizeof tmp - 1; p++) {
        char c = *p < 0x20 || *p == 0x7f ? ' ' : (char)*p;
        if (c == ' ' && (!n || tmp[n - 1] == ' ')) continue;
        tmp[n++] = c;
    }
    while (n > 0 && tmp[n - 1] == ' ') n--;
    tmp[n] = 0;
    truncar_cp(tmp, LMD_TEXTO, out, max);
    return out[0] != 0;
}

int lmd_ler(const char *txt, LembreteMd *l, int max) {
    int n = 0;
    const char *p = txt;
    if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3;
    while (*p) {
        const char *c = p;
        while (!fim_de_linha(*p)) p++;
        const char *fim = p;
        if (*p == '\r') p++;
        if (*p == '\n') p++;
        while (branco(*c)) c++;
        if (!(*c == '-' || *c == '*' || *c == '+') || !branco(c[1])) continue;
        c += 2;
        while (branco(*c)) c++;
        if (c[0] != '[' || !(c[1] == ' ' || c[1] == 'x' || c[1] == 'X') || c[2] != ']' ||
            !(branco(c[3]) || fim_de_linha(c[3])))
            continue;
        LembreteMd e = { .feito = c[1] != ' ', .dia = -1, .hora = -1 };
        c += 3;
        while (branco(*c)) c++;
        long long d;
        if (lmd_data(c, &d) && (branco(c[10]) || fim_de_linha(c[10]) || c[10] == ':')) {
            e.dia = d;
            c += 10;
            while (branco(*c)) c++;
            int h, nh = lmd_hora(c, &h);
            if (nh && (branco(c[nh]) || fim_de_linha(c[nh]) || c[nh] == ':')) {
                e.hora = h;
                c += nh;
                while (branco(*c)) c++;
            }
            if (!strncmp(c, "\xe2\x80\x94", 3) || !strncmp(c, "\xe2\x80\x93", 3)) c += 3; /* — ou – */
            else if (*c == '-' || *c == ':') c++;
            while (branco(*c)) c++;
        }
        char linha[LMD_TEXTO * 4 + 64];
        int nb = (int)(fim - c) < (int)sizeof linha - 1 ? (int)(fim - c) : (int)sizeof linha - 1;
        if (nb < 0) nb = 0;
        memcpy(linha, c, (size_t)nb);
        linha[nb] = 0;
        limpar_texto(linha, e.texto, sizeof e.texto);
        if (n < max) l[n] = e;
        n++;
    }
    return n < max ? n : max;
}

unsigned lmd_chave(const LembreteMd *l) {
    char s[LMD_TEXTO * 4 + 64];
    snprintf(s, sizeof s, "%lld|%d|%s", l->dia, l->hora, l->texto);
    unsigned h = 2166136261u;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) h = (h ^ *p) * 16777619u;
    return h;
}

static long long quando_min(const LembreteMd *l) { return l->dia * 1440 + (l->hora >= 0 ? l->hora : LEMBRETE_INI); }

int lmd_devidos(const LembreteMd *l, int n, long long hoje, int agora_min, const unsigned *avisados, int na, int *idx,
                int max) {
    int k = 0;
    long long agora = hoje * 1440 + agora_min;
    for (int i = 0; i < n; i++) {
        if (l[i].feito || l[i].dia < 0 || quando_min(&l[i]) > agora) continue;
        unsigned c = lmd_chave(&l[i]);
        int ja = 0;
        for (int j = 0; j < na && !ja; j++) ja = avisados[j] == c;
        if (ja) continue;
        int j = k < max ? k : max; /* os max primeiros na ordem da data e hora */
        while (j > 0 && quando_min(&l[idx[j - 1]]) > quando_min(&l[i])) {
            if (j < max) idx[j] = idx[j - 1];
            j--;
        }
        if (j < max) idx[j] = i;
        k++;
    }
    return k;
}

void texto_lmd_aviso(const LembreteMd *l, const int *idx, int n, long long hoje, char *out, int max) {
    int k = 0, linhas = n > LEMBRETE_LINHAS ? LEMBRETE_LINHAS - 1 : n;
    if (max > 0) out[0] = 0;
    for (int i = 0; i < linhas; i++) {
        const LembreteMd *e = &l[idx[i]];
        char t[LEMBRETE_TITULO * 4 + 4], q[48];
        int a, m, d;
        truncar_cp(e->texto, LEMBRETE_TITULO, t, sizeof t);
        civil_de_dias(e->dia, &a, &m, &d);
        if (e->dia == hoje && e->hora >= 0) snprintf(q, sizeof q, "das %02d:%02d", e->hora / 60, e->hora % 60);
        else if (e->dia == hoje) snprintf(q, sizeof q, "de hoje");
        else if (e->hora >= 0) snprintf(q, sizeof q, "de %02d/%02d \xc3\xa0s %02d:%02d", d, m, e->hora / 60, e->hora % 60);
        else snprintf(q, sizeof q, "de %02d/%02d", d, m);
        int r = snprintf(out + k, (size_t)(max - k), "%sLembrete %s: %s", i ? "\n" : "", q, t);
        if (r < 0 || k + r >= max) return;
        k += r;
    }
    if (n > linhas) snprintf(out + k, (size_t)(max - k), "\n+%d lembretes", n - linhas);
}

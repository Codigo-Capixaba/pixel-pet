#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "skin.h"
#include "hd.h"

static const char *const NOMES[N_SK] = {
    "parado", "piscar", "andar", "sentado", "espreguicar", "pensando", "trabalhando", "pego", "caindo", "pouso", "dormindo",
    "cama", "almoco", "pulo", "escalando", "correndo", "chutando", "aceno", "carta", "soco", "ouvindo", "costas", "terminando",
};

/* ---------- manifesto ---------- */

static int inteiro(const char *v, int min, int max, int *out) {
    char *fim;
    long n = strtol(v, &fim, 10);
    if (fim == v || *fim || n < min || n > max) return 0;
    *out = (int)n;
    return 1;
}

/* um nome só, sem caminho: letras, números, _ - . e, no arquivo, um %d / %03d; nunca vai pra um printf */
static int nome_simples(const char *v, int numero) {
    int pct = 0;
    size_t n = strlen(v);
    if (!n || n >= SKIN_NOME || v[0] == '.' || v[n - 1] == '.') return 0;
    for (const char *c = v; *c; c++) {
        if (*c == '%') {
            if (!numero || pct++) return 0;
            if (c[1] == '0') c++;
            if (c[1] >= '1' && c[1] <= '9') c++;
            if (*++c != 'd') return 0;
        } else if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || strchr("_-.", *c)))
            return 0;
    }
    return pct == numero;
}

static int texto(const char *v, char *out, int numero) { return nome_simples(v, numero) && (strcpy(out, v), 1); }

static int chave_papel(SkinPapel *p, const char *c, const char *v) {
    if (!strcmp(c, "pasta")) return texto(v, p->pasta, 0);
    if (!strcmp(c, "arquivo")) return texto(v, p->arquivo, 1);
    if (!strcmp(c, "fone_pasta")) return texto(v, p->fone_pasta, 0);
    if (!strcmp(c, "fone_arquivo")) return texto(v, p->fone_arquivo, 1);
    if (!strcmp(c, "quadros")) return inteiro(v, 1, 999, &p->quadros);
    if (!strcmp(c, "inicio")) return inteiro(v, 0, 99999, &p->inicio);
    if (!strcmp(c, "largura")) return inteiro(v, 1, HD_PNG_MAX, &p->largura);
    if (!strcmp(c, "altura")) return inteiro(v, 1, HD_PNG_MAX, &p->altura);
    if (!strcmp(c, "chao")) return inteiro(v, 0, HD_PNG_MAX - 1, &p->chao);
    if (!strcmp(c, "assento")) return inteiro(v, 0, HD_PNG_MAX - 1, &p->assento);
    if (!strcmp(c, "loop")) return inteiro(v, 0, 1, &p->loop);
    if (!strcmp(c, "volta")) return inteiro(v, 0, 998, &p->volta);
    if (!strcmp(c, "espelha")) return inteiro(v, 0, 1, &p->espelha);
    return 1;
}

static int chave_skin(Skin *k, const char *c, const char *v) {
    if (!strcmp(c, "nome")) {
        if (!*v || !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, v, -1, k->nome, 48)) { k->nome[0] = 0; return 0; }
        for (wchar_t *w = k->nome; *w; w++) if (*w < 32 || *w == '&') *w = ' '; /* & viraria atalho no menu */
        return 1;
    }
    if (!strcmp(c, "altura_px")) return inteiro(v, 8, HD_PNG_MAX, &k->altura_px);
    if (!strcmp(c, "grade")) {
        char *x;
        long l = strtol(v, &x, 10), a = *x == 'x' ? strtol(x + 1, NULL, 10) : 0;
        k->grade = l > 0 && a > 0 && a <= 2 * SKIN_ALT_MAX ? (int)a : 0;
    }
    if (!strcmp(c, "fps")) return inteiro(v, 10, 20, &k->fps) && k->fps % 10 == 0;
    if (!strcmp(c, "ritmo")) { /* "ativo,sentar,escalar": aqui só o primeiro */
        char *fim;
        long n = strtol(v, &fim, 10);
        if (fim == v || (*fim && *fim != ',') || n < 1 || n > 10) return 0;
        k->ritmo = (int)n;
    }
    if (!strncmp(c, "balao", 5)) balao_chave(&k->balao, c + 5, v); /* balão errado não derruba a skin */
    if (!strcmp(c, "fala")) {
        char *meio;
        long x = strtol(v, &meio, 10), y = *meio == ',' ? strtol(meio + 1, NULL, 10) : -1;
        int ok = meio != v && x >= 0 && x < HD_PNG_MAX && y >= 0 && y < HD_PNG_MAX;
        k->fala[0] = ok ? (int)x : -1;
        k->fala[1] = ok ? (int)y : -1;
    }
    return 1;
}

static char *aparar(char *s) {
    while (*s == ' ' || *s == '\t') s++;
    char *f = s + strlen(s);
    while (f > s && (f[-1] == ' ' || f[-1] == '\t' || f[-1] == '\r')) *--f = 0;
    return s;
}

int skin_ler(const char *txt, Skin *k) {
    memset(k, 0, sizeof *k);
    k->fps = 10;
    k->balao = balao_padrao();
    k->fala[0] = k->fala[1] = -1;
    for (int i = 0; i < N_SK; i++) k->p[i].chao = k->p[i].assento = -1;
    int sec = -1, ruim[N_SK] = { 0 }, valida = 1; /* sec: -1 = outra, N_SK = [skin], senão o papel */
    char linha[256];
    if (!strncmp(txt, "\xEF\xBB\xBF", 3)) txt += 3;
    while (*txt) {
        size_t n = strcspn(txt, "\n");
        size_t c = n < sizeof linha - 1 ? n : sizeof linha - 1;
        memcpy(linha, txt, c);
        linha[c] = 0;
        txt += n + (txt[n] == '\n');
        char *l = aparar(linha);
        if (*l == '[') {
            char *f = strchr(l, ']');
            if (f) *f = 0;
            sec = strcmp(l + 1, "skin") ? -1 : N_SK;
            for (int i = 0; i < N_SK; i++)
                if (!strcmp(l + 1, NOMES[i])) { sec = i; k->p[i].tem = 1; }
            continue;
        }
        char *v = strchr(l, '=');
        if (*l == ';' || !v || sec < 0) continue;
        *v++ = 0;
        l = aparar(l);
        v = aparar(v);
        if (sec == N_SK) valida &= chave_skin(k, l, v);
        else if (!chave_papel(&k->p[sec], l, v)) ruim[sec] = 1;
    }
    for (int i = 0; i < N_SK; i++) {
        SkinPapel *p = &k->p[i];
        if (p->chao < 0) p->chao = p->altura - 1;
        if (ruim[i] || !p->pasta[0] || !p->arquivo[0] || !p->quadros || !p->largura || !p->altura || p->chao >= p->altura || p->volta >= p->quadros || p->assento > p->chao
            || !p->fone_pasta[0] != !p->fone_arquivo[0])
            p->tem = 0;
    }
    return valida && k->nome[0] && k->altura_px && k->p[SK_PARADO].tem;
}

SkPapel skin_escolher(const Skin *k, SkPapel p) {
    static const SkPapel RESERVA[N_SK] = {
        [SK_PISCAR] = SK_PARADO, [SK_ANDAR] = SK_PARADO, [SK_SENTADO] = SK_PARADO, [SK_ESPREGUICAR] = SK_ACENO,
        [SK_PENSANDO] = SK_PARADO, [SK_TRABALHANDO] = SK_SENTADO, [SK_PEGO] = SK_CAINDO, [SK_CAINDO] = SK_PARADO,
        [SK_POUSO] = SK_PARADO, [SK_DORMINDO] = SK_SENTADO, [SK_CAMA] = SK_DORMINDO, [SK_ALMOCO] = SK_SENTADO,
        [SK_PULO] = SK_PARADO, [SK_ESCALANDO] = SK_ANDAR, [SK_CORRENDO] = SK_ANDAR, [SK_CHUTANDO] = SK_ANDAR,
        [SK_ACENO] = SK_PARADO, [SK_CARTA] = SK_ACENO, [SK_SOCO] = SK_ACENO, [SK_OUVINDO] = SK_PARADO,
        [SK_COSTAS] = SK_PARADO, [SK_TERMINANDO] = SK_PARADO,
    };
    while (p != SK_PARADO && !k->p[p].tem) p = RESERVA[p];
    return p;
}

int skin_quadro(const SkinPapel *p, int fps, unsigned long long ms) {
    unsigned long long f = ms * (unsigned)fps / 1000, n = (unsigned)p->quadros;
    if (!p->loop) return (int)(f < n ? f : n - 1);
    if (f < n || p->volta <= 0 || p->volta >= (int)n) return (int)(f % n);
    return (int)(p->volta + (f - p->volta) % (n - (unsigned)p->volta));
}

int skin_arquivo(const SkinPapel *p, int fone, int quadro, char *out, int max) {
    const char *pasta = fone ? p->fone_pasta : p->pasta, *a = fone ? p->fone_arquivo : p->arquivo, *pct = strchr(a, '%');
    if (!pasta[0] || !pct || quadro < 0 || quadro >= p->quadros) return 0;
    int zero = pct[1] == '0', larg = pct[1 + zero] != 'd' ? pct[1 + zero] - '0' : 0;
    char num[16];
    snprintf(num, sizeof num, zero ? "%0*d" : "%*d", larg, p->inicio + quadro);
    int n = snprintf(out, (size_t)max, "%s\\%.*s%s%s", pasta, (int)(pct - a), a, num, strchr(pct, 'd') + 1);
    return n > 0 && n < max;
}

/* ---------- quadros ---------- */

#define ARQ_MAX    (8 * 1024 * 1024)
#define CACHE_MAX  (48 * 1024 * 1024)

/* recorte justo do quadro já na escala; ox, oy em relação ao meio da coluna e à linha dos pés */
typedef struct { unsigned *px; int lido, w, h, ox, oy; } Quadro;

struct SkinAberta {
    Skin k;
    wchar_t dir[MAX_PATH];
    Quadro *q[N_SK][2];
    int falhou[N_SK][2];
    int alt, desce, falta;
    size_t bytes;
    SkPapel papel;            /* o que está na tela, pra contar os quadros desde a troca */
    unsigned long long desde;
};

static void *ler_arquivo(const wchar_t *arq, int max, unsigned *len) {
    HANDLE f = CreateFileW(arq, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER t;
    char *b = NULL;
    DWORD n = 0;
    if (GetFileSizeEx(f, &t) && t.QuadPart > 0 && t.QuadPart < max && (b = malloc((size_t)t.QuadPart + 1)) != NULL) {
        if (!ReadFile(f, b, (DWORD)t.QuadPart, &n, NULL) || n != (DWORD)t.QuadPart) { free(b); b = NULL; }
        else b[n] = 0;
    }
    CloseHandle(f);
    *len = n;
    return b;
}

static unsigned *ler_quadro(const SkinAberta *s, SkPapel p, int fone, int i) {
    const SkinPapel *sp = &s->k.p[p];
    char rel[SKIN_NOME * 2 + 24];
    wchar_t arq[MAX_PATH + sizeof rel];
    if (!skin_arquivo(sp, fone, i, rel, sizeof rel)) return NULL;
    swprintf(arq, sizeof arq / sizeof arq[0], L"%ls\\%hs", s->dir, rel);
    unsigned len;
    int w, h;
    void *b = ler_arquivo(arq, ARQ_MAX, &len);
    unsigned *px = b ? hd_decodificar(b, len, &w, &h) : NULL;
    free(b);
    if (px && (w != sp->largura || h != sp->altura)) { free(px); px = NULL; }
    return px;
}

static void soltar_quadros(SkinAberta *s) {
    for (int p = 0; p < N_SK; p++)
        for (int f = 0; f < 2; f++) {
            for (int i = 0; s->q[p][f] && i < s->k.p[p].quadros; i++) free(s->q[p][f][i].px);
            free(s->q[p][f]);
            s->q[p][f] = NULL;
        }
    s->bytes = 0;
}

static int caixa(const unsigned *px, int w, int h, int *x0, int *y0, int *x1, int *y1) {
    *x0 = w; *y0 = h; *x1 = *y1 = 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (px[(size_t)y * w + x] >> 24) {
                if (x < *x0) *x0 = x;
                if (x >= *x1) *x1 = x + 1;
                if (y < *y0) *y0 = y;
                *y1 = y + 1;
            }
    return *x1 > *x0;
}

static const Quadro *pegar(SkinAberta *s, SkPapel p, int fone, int i, int alt) {
    if (s->alt != alt || s->bytes > CACHE_MAX) { soltar_quadros(s); s->alt = alt; }
    const SkinPapel *sp = &s->k.p[p];
    if (!s->q[p][fone] && !(s->q[p][fone] = calloc((size_t)sp->quadros, sizeof(Quadro)))) return NULL;
    Quadro *q = &s->q[p][fone][i];
    if (q->lido) return q;
    unsigned *px = ler_quadro(s, p, fone, i);
    int w = (sp->largura * alt + s->k.altura_px / 2) / s->k.altura_px, h = (sp->altura * alt + s->k.altura_px / 2) / s->k.altura_px;
    unsigned *esc = px && w > 0 && h > 0 && w <= 2 * HD_PNG_MAX && h <= 2 * HD_PNG_MAX
                  ? hd_redimensionar(px, sp->largura, sp->altura, w, h) : NULL;
    free(px);
    if (!esc) { s->falhou[p][fone] = 1; return NULL; }
    q->lido = 1;
    int x0, y0, x1, y1;
    if (caixa(esc, w, h, &x0, &y0, &x1, &y1)) {
        int qw = x1 - x0, qh = y1 - y0;
        if ((q->px = malloc((size_t)qw * qh * 4)) != NULL) {
            for (int y = 0; y < qh; y++) memcpy(q->px + (size_t)y * qw, esc + (size_t)(y0 + y) * w + x0, (size_t)qw * 4);
            q->w = qw;
            q->h = qh;
            q->ox = x0 - w / 2;
            q->oy = y0 - ((sp->chao + 1) * alt + s->k.altura_px / 2) / s->k.altura_px;
            s->bytes += (size_t)qw * qh * 4;
        }
    }
    free(esc);
    return q;
}

SkinAberta *skin_abrir(const wchar_t *dir) {
    SkinAberta *s = calloc(1, sizeof *s);
    wchar_t arq[MAX_PATH + 16];
    unsigned len;
    if (!s || wcslen(dir) >= MAX_PATH) { free(s); return NULL; }
    wcscpy(s->dir, dir);
    swprintf(arq, sizeof arq / sizeof arq[0], L"%ls\\skin.ini", dir);
    char *txt = ler_arquivo(arq, SKIN_INI_MAX, &len);
    int ok = txt && skin_ler(txt, &s->k);
    free(txt);
    unsigned *px = ok ? ler_quadro(s, SK_PARADO, 0, 0) : NULL;
    free(px);
    if (!px) { free(s); return NULL; }
    s->papel = N_SK;
    return s;
}

void skin_fechar(SkinAberta *s) {
    if (!s) return;
    soltar_quadros(s);
    free(s);
}

int skin_altura(const Skin *k, int esc, int pct) {
    int alt = MulDiv((k->grade ? k->grade : 2 * SKIN_ALT) * esc, pct, 200), max = SKIN_ALT_MAX * esc;
    return alt > max ? max : alt < 4 * esc ? 4 * esc : alt;
}

void skin_alcance(const Skin *k, int alt, int *lado, int *cima) {
    *lado = *cima = 0;
    for (int i = 0; i < N_SK; i++) {
        const SkinPapel *p = &k->p[i];
        if (!p->tem) continue;
        int l = MulDiv(p->largura, alt, 2 * k->altura_px) + 1, c = MulDiv(p->chao + 1, alt, k->altura_px) + 1;
        if (l > *lado) *lado = l;
        if (c > *cima) *cima = c;
    }
}

int skin_assento(const SkinPapel *p, int altura_px, int alt) {
    return p->assento < 0 ? 0 : MulDiv(p->chao - p->assento, alt, altura_px);
}

int skin_abaixo(const Skin *k, int alt) {
    int max = 0;
    for (int i = 0; i < N_SK; i++) {
        const SkinPapel *p = &k->p[i];
        int d = p->tem && p->assento >= 0 ? MulDiv(p->altura - 1 - p->assento, alt, k->altura_px) + 2 : 0;
        if (d > max) max = d;
    }
    return max;
}

const Skin *skin_info(const SkinAberta *s) { return &s->k; }
const wchar_t *skin_pasta(const SkinAberta *s) { return s->dir; }
int skin_desce(const SkinAberta *s) { return s->desce; }
int skin_descendo(const SkinAberta *s) { return s->falta != 0; }
int skin_tem(const SkinAberta *s, SkPapel p) { return s->k.p[p].tem; }

int skin_desenhar(SkinAberta *s, SkPapel pedido, int fone, int espelhar, int novo, unsigned long long agora, int alt,
                  unsigned *dst, int dw, int dh, int cx, int pes) {
    if (alt < 1 || s->falhou[SK_PARADO][0]) return 0;
    int direto = s->papel == N_SK || s->alt != alt;
    for (int tenta = 0; tenta < N_SK; tenta++) {
        SkPapel p = skin_escolher(&s->k, pedido);
        const SkinPapel *sp = &s->k.p[p];
        if (p != s->papel || (novo && !sp->loop)) { s->papel = p; s->desde = agora; }
        unsigned long long ms = agora - s->desde;
        int i = skin_quadro(sp, s->k.fps, ms);
        const SkinPapel *pi = &s->k.p[SK_PISCAR];
        unsigned long long volta = ms * (unsigned)s->k.fps / 1000 / (unsigned)sp->quadros;
        if (p == SK_PARADO && pi->tem && volta % 3 == 1 && i >= pi->inicio && i - pi->inicio < pi->quadros) { /* pisca 1 volta em 3 */
            p = SK_PISCAR;
            i -= pi->inicio;
            sp = pi;
        }
        int f = fone && sp->fone_pasta[0] && !s->falhou[p][1];
        const Quadro *q = pegar(s, p, f, i, alt);
        if (!q && f) q = pegar(s, p, f = 0, i, alt);
        if (!q) { /* quadro que falta tira o papel; sem o parado, a skin não serve mais */
            if (p == SK_PARADO) return 0;
            for (int k = 0; k < 2; k++) {
                for (int j = 0; s->q[p][k] && j < sp->quadros; j++) free(s->q[p][k][j].px);
                free(s->q[p][k]);
                s->q[p][k] = NULL;
            }
            s->k.p[p].tem = 0;
            continue;
        }
        int falta = skin_assento(sp, s->k.altura_px, alt) - s->desce;
        int anda = direto || abs(falta) < 2 ? falta : falta / 2; /* senta e levanta sem pulo */
        s->desce += anda;
        s->falta = falta - anda;
        pes += s->desce;
        int esp = espelhar && sp->espelha, x0 = cx + (esp ? -(q->ox + q->w) : q->ox), y0 = pes + q->oy;
        for (int y = 0; y < q->h; y++)
            for (int x = 0; x < q->w; x++) {
                int dx = x0 + x, dy = y0 + y;
                unsigned c = q->px[(size_t)y * q->w + (esp ? q->w - 1 - x : x)];
                if (c >> 24 && dx >= 0 && dx < dw && dy >= 0 && dy < dh)
                    dst[(size_t)dy * dw + dx] = hd_misturar(dst[(size_t)dy * dw + dx], c);
            }
        return 1;
    }
    return 0;
}

int skin_icone(SkinAberta *s, unsigned *dst, int lado, int ligado) {
    const SkinPapel *p = &s->k.p[SK_PARADO];
    unsigned *px = ler_quadro(s, SK_PARADO, 0, 0);
    int ok = px && hd_icone(px, p->largura, p->altura, dst, lado, ligado);
    free(px);
    return ok;
}

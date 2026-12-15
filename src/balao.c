#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "balao.h"

#define RABO_ALT 6 /* em pixels do sprite */

BalaoEstilo balao_padrao(void) {
    return (BalaoEstilo){ .fundo = 0xFFFFFF, .borda = 0x333333, .texto = 0x222222, .raio = 10, .borda_px = 1.5f,
                          .fonte_pt = 9, .destaque_px = 4 };
}

static int cor_hex(const char *v, unsigned *out) {
    if (v[0] != '#' || strlen(v) != 7 || strspn(v + 1, "0123456789abcdefABCDEF") != 6) return 0;
    *out = (unsigned)strtoul(v + 1, NULL, 16);
    return 1;
}

static void real(const char *v, float min, float max, float *out) {
    char *fim;
    float f = strtof(v, &fim);
    if (fim != v && !*fim && f >= min && f <= max) *out = f; /* NaN não passa em nenhuma das duas */
}

void balao_chave(BalaoEstilo *b, const char *c, const char *v) {
    if (!*c) b->suave = !strcmp(v, "suave");
    else if (!strcmp(c, "_fundo")) cor_hex(v, &b->fundo);
    else if (!strcmp(c, "_borda")) cor_hex(v, &b->borda);
    else if (!strcmp(c, "_texto")) cor_hex(v, &b->texto);
    else if (!strcmp(c, "_destaque")) b->tem_destaque |= cor_hex(v, &b->destaque);
    else if (!strcmp(c, "_raio")) real(v, 0, 64, &b->raio);
    else if (!strcmp(c, "_borda_px")) real(v, 0, 8, &b->borda_px);
    else if (!strcmp(c, "_fonte_pt")) real(v, 6, 24, &b->fonte_pt);
    else if (!strcmp(c, "_destaque_px")) real(v, 0, 16, &b->destaque_px);
    else if (!strcmp(c, "_fonte")) {
        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, v, -1, b->fonte, BALAO_FONTE)) b->fonte[0] = 0;
    } else if (!strcmp(c, "_fonte_arquivo")) {
        size_t n = strlen(v);
        if (n > 4 && n < sizeof b->fonte_arquivo && v[0] != '.' && !strpbrk(v, "\\/:*?\"<>|")
            && (!_stricmp(v + n - 4, ".ttf") || !_stricmp(v + n - 4, ".otf")))
            strcpy(b->fonte_arquivo, v);
    }
}

static float limitar(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

/* distância com sinal até o retângulo arredondado (negativa dentro) */
static float sd_caixa(const BalaoGeo *g, float x, float y) {
    float cx = (g->x0 + g->x1) / 2, cy = (g->y0 + g->y1) / 2, r = g->raio;
    float qx = fabsf(x - cx) - (g->x1 - g->x0) / 2 + r, qy = fabsf(y - cy) - (g->y1 - g->y0) / 2 + r;
    float mx = qx > 0 ? qx : 0, my = qy > 0 ? qy : 0, dentro = qx > qy ? qx : qy;
    return sqrtf(mx * mx + my * my) + (dentro < 0 ? dentro : 0) - r;
}

static float sd_triangulo(float x, float y, float ax, float ay, float bx, float by, float cx, float cy) {
    float e[3][2] = { { bx - ax, by - ay }, { cx - bx, cy - by }, { ax - cx, ay - cy } };
    float v[3][2] = { { x - ax, y - ay }, { x - bx, y - by }, { x - cx, y - cy } };
    float s = e[0][0] * e[2][1] - e[0][1] * e[2][0] < 0 ? -1.0f : 1.0f, d2 = 1e30f, sg = 1e30f;
    for (int i = 0; i < 3; i++) {
        float t = limitar((v[i][0] * e[i][0] + v[i][1] * e[i][1]) / (e[i][0] * e[i][0] + e[i][1] * e[i][1]));
        float px = v[i][0] - e[i][0] * t, py = v[i][1] - e[i][1] * t, q = px * px + py * py;
        float lado = s * (v[i][0] * e[i][1] - v[i][1] * e[i][0]);
        if (q < d2) d2 = q;
        if (lado < sg) sg = lado;
    }
    return sg < 0 ? sqrtf(d2) : -sqrtf(d2);
}

static float sd_balao(const BalaoGeo *g, float x, float y) {
    float a = sd_caixa(g, x, y);
    if (!g->rabo) return a;
    float b = sd_triangulo(x, y, g->rabo_x0, g->y1 - 1, g->rabo_x1, g->y1 - 1, g->ponta_x, g->ponta_y);
    return a < b ? a : b;
}

BalaoGeo suave_geo(const BalaoEstilo *e, int tw, int th, int esc, float k, int rabo, int *w, int *h, int *tx, int *ty) {
    int m = (int)lroundf(8 * k), pad = (int)lroundf(12 * k); /* m: a margem da sombra */
    int barra = e->tem_destaque ? (int)lroundf(e->destaque_px * (float)esc / 4) : 0;
    int embaixo = rabo ? RABO_ALT * esc : m;
    *w = 2 * m + barra + 2 * pad + tw;
    *h = m + 2 * pad + th + embaixo;
    *tx = m + barra + pad;
    *ty = m + pad;
    float cw = (float)(*w - 2 * m), ch = (float)(2 * pad + th), raio = e->raio * k, menor = (cw < ch ? cw : ch) / 2;
    if (raio > menor) raio = menor;
    float base = 14 * k, x0 = raio + base > cw ? (cw - base) / 2 : raio;
    return (BalaoGeo){ .x0 = (float)m, .y0 = (float)m, .x1 = m + cw, .y1 = m + ch, .raio = raio, .borda = e->borda_px * k,
                       .barra = (float)barra, .rabo_x0 = m + x0, .rabo_x1 = m + x0 + base,
                       .ponta_x = (float)(3 * esc / 2) + 0.5f, .ponta_y = (float)*h,
                       .sombra_dy = 2 * k, .sombra_blur = 6 * k, .sombra_a = 0.16f, .rabo = rabo != 0 };
}

void suave_pintar(unsigned *px, int w, int h, const BalaoGeo *g, const BalaoEstilo *e) {
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float xf = x + 0.5f, yf = y + 0.5f, xs = g->espelha ? w - xf : xf;
            float d = sd_balao(g, xs, yf), a = limitar(0.5f - d);
            float dentro = g->borda > 0 ? limitar(0.5f - (d + g->borda)) : a;
            float faixa = g->barra > 0 ? limitar(g->x0 + g->barra - xf + 0.5f) : 0;
            float t = limitar(1 - (sd_balao(g, xs, yf - g->sombra_dy) + 0.5f) / g->sombra_blur);
            float sombra = g->sombra_a * t * t * (1 - a);
            unsigned o = 0;
            for (int sh = 0; sh < 24; sh += 8) {
                float f = (float)(e->fundo >> sh & 255) * (1 - faixa) + (float)(e->destaque >> sh & 255) * faixa;
                float c = (float)(e->borda >> sh & 255) * (a - dentro + sombra) + f * dentro;
                o |= (unsigned)lroundf(c > 255 ? 255 : c) << sh;
            }
            px[(size_t)y * w + x] = o | (unsigned)lroundf(limitar(a + sombra) * 255) << 24;
        }
}

void suave_texto(unsigned *px, int w, int h, const unsigned char *cob, int cw, int ch, int x, int y, unsigned cor) {
    for (int j = 0; j < ch; j++)
        for (int i = 0; i < cw; i++) {
            int dx = x + i, dy = y + j;
            unsigned c = cob[(size_t)j * cw + i];
            if (!c || dx < 0 || dy < 0 || dx >= w || dy >= h) continue;
            unsigned *d = &px[(size_t)dy * w + dx], o = 0;
            for (int sh = 0; sh < 32; sh += 8) {
                unsigned s = sh < 24 ? (cor >> sh & 255) * c / 255 : c, v = s + ((*d >> sh & 255) * (255 - c) + 127) / 255;
                o |= (v > 255 ? 255 : v) << sh;
            }
            *d = o;
        }
}

Ret balao_na_boca(Ret corpo, int dx, int dy, int bw, int bh, int esc, Ret tela, int *esquerda) {
    int cx = (corpo.l + corpo.r) / 2, ponta = 3 * esc / 2, x = cx + dx - ponta, y = corpo.b + dy - bh;
    *esquerda = x + bw > tela.r;
    if (*esquerda) x = cx - dx + ponta - bw;
    if (x > tela.r - bw) x = tela.r - bw;
    if (x < tela.l) x = tela.l;
    if (y > tela.b - bh) y = tela.b - bh;
    if (y < tela.t) y = tela.t;
    return (Ret){ x, y, x + bw, y + bh };
}

/* Decodificação e desenho de sprites HD (PNGs embutidos, GDI+ nativo do Windows).
   Carrega gdiplus.dll sob demanda (como main.c faz com uxtheme.dll): zero dependência externa e
   zero RAM extra enquanto o usuário estiver em um bicho pixel art. */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <objbase.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "hd.h"

/* Tipos e constantes da API C plana do GDI+ (gdiplus.dll) */
typedef struct {
    UINT32 GdiplusVersion;
    void *DebugEventCallback;
    BOOL SuppressBackgroundThread;
    BOOL SuppressExternalCodecs;
} GpStartupInput;

typedef struct {
    INT X, Y, Width, Height;
} GpRect;

typedef struct {
    UINT Width, Height;
    INT Stride;
    INT PixelFormat;
    void *Scan0;
    UINT_PTR Reserved;
} GpBitmapData;

#define GP_LOCK_READ      1
#define GP_FMT_32BPP_PARGB ((INT)0x000E200B)

typedef INT (WINAPI *FnGpStartup)(ULONG_PTR *, const GpStartupInput *, void *);
typedef void (WINAPI *FnGpShutdown)(ULONG_PTR);
typedef INT (WINAPI *FnGpCreateFromStream)(IStream *, void **);
typedef INT (WINAPI *FnGpGetDim)(void *, UINT *);
typedef INT (WINAPI *FnGpLockBits)(void *, const GpRect *, UINT, INT, GpBitmapData *);
typedef INT (WINAPI *FnGpUnlockBits)(void *, GpBitmapData *);
typedef INT (WINAPI *FnGpDispose)(void *);

static struct {
    int tentou, ok;
    HMODULE dll;
    ULONG_PTR token;
    FnGpStartup startup;
    FnGpShutdown shutdown;
    FnGpCreateFromStream from_stream;
    FnGpGetDim get_w, get_h;
    FnGpLockBits lock;
    FnGpUnlockBits unlock;
    FnGpDispose dispose;
} g_gp;

static int gp_carregar(void) {
    g_gp.dll = LoadLibraryExW(L"gdiplus.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!g_gp.dll) return 0;
    g_gp.startup     = (FnGpStartup)(void *)GetProcAddress(g_gp.dll, "GdiplusStartup");
    g_gp.shutdown    = (FnGpShutdown)(void *)GetProcAddress(g_gp.dll, "GdiplusShutdown");
    g_gp.from_stream = (FnGpCreateFromStream)(void *)GetProcAddress(g_gp.dll, "GdipCreateBitmapFromStream");
    g_gp.get_w       = (FnGpGetDim)(void *)GetProcAddress(g_gp.dll, "GdipGetImageWidth");
    g_gp.get_h       = (FnGpGetDim)(void *)GetProcAddress(g_gp.dll, "GdipGetImageHeight");
    g_gp.lock        = (FnGpLockBits)(void *)GetProcAddress(g_gp.dll, "GdipBitmapLockBits");
    g_gp.unlock      = (FnGpUnlockBits)(void *)GetProcAddress(g_gp.dll, "GdipBitmapUnlockBits");
    g_gp.dispose     = (FnGpDispose)(void *)GetProcAddress(g_gp.dll, "GdipDisposeImage");
    if (!g_gp.startup || !g_gp.shutdown || !g_gp.from_stream || !g_gp.get_w || !g_gp.get_h
        || !g_gp.lock || !g_gp.unlock || !g_gp.dispose) return 0;
    GpStartupInput in = { 1, NULL, FALSE, FALSE };
    if (g_gp.startup(&g_gp.token, &in, NULL) != 0) return 0;
    return 1;
}

static int gp_iniciar(void) {
    static SRWLOCK trava = SRWLOCK_INIT;
    AcquireSRWLockExclusive(&trava);
    if (!g_gp.tentou) g_gp.ok = gp_carregar();
    g_gp.tentou = 1;
    int ok = g_gp.ok;
    ReleaseSRWLockExclusive(&trava);
    return ok;
}

/* Decodifica um PNG da memória em pixels BGRA pré-multiplicados (malloc; o chamador dá free). */
unsigned *hd_decodificar(const unsigned char *dados, unsigned len, int *ow, int *oh) {
    if (!dados || !len || !gp_iniciar()) return NULL;
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, len);
    if (!hg) return NULL;
    void *mem = GlobalLock(hg);
    if (!mem) { GlobalFree(hg); return NULL; }
    memcpy(mem, dados, len);
    GlobalUnlock(hg);
    IStream *st = NULL;
    if (FAILED(CreateStreamOnHGlobal(hg, TRUE, &st))) { GlobalFree(hg); return NULL; }
    void *bmp = NULL;
    INT r = g_gp.from_stream(st, &bmp);
    IStream_Release(st);
    if (r != 0 || !bmp) return NULL;
    UINT w = 0, h = 0;
    unsigned *px = NULL;
    if (g_gp.get_w(bmp, &w) == 0 && g_gp.get_h(bmp, &h) == 0 && w > 0 && h > 0 && w <= HD_PNG_MAX && h <= HD_PNG_MAX) {
        GpRect rc = { 0, 0, (INT)w, (INT)h };
        GpBitmapData bd = { 0 };
        if (g_gp.lock(bmp, &rc, GP_LOCK_READ, GP_FMT_32BPP_PARGB, &bd) == 0) {
            px = (unsigned *)malloc((size_t)w * h * 4);
            if (px) {
                for (UINT y = 0; y < h; y++) {
                    const unsigned char *src = (const unsigned char *)bd.Scan0 + (ptrdiff_t)y * bd.Stride;
                    memcpy(px + (size_t)y * w, src, (size_t)w * 4);
                }
                *ow = (int)w;
                *oh = (int)h;
            }
            g_gp.unlock(bmp, &bd);
        }
    }
    g_gp.dispose(bmp);
    return px;
}

/* Redimensiona BGRA pré-multiplicado: média exata por área ao reduzir (nítido sem serrilhado)
   e bilinear ao ampliar (telas com DPI muito alto). */
unsigned *hd_redimensionar(const unsigned *src, int sw, int sh, int dw, int dh) {
    unsigned *dst = (unsigned *)calloc((size_t)dw * dh, 4);
    if (!dst) return NULL;
    if (dw == sw && dh == sh) {
        memcpy(dst, src, (size_t)dw * dh * 4);
        return dst;
    }
    if (dw <= sw && dh <= sh) {
        float sx_step = (float)sw / (float)dw;
        float sy_step = (float)sh / (float)dh;
        float inv_area = 1.0f / (sx_step * sy_step);
        for (int dy = 0; dy < dh; dy++) {
            float y0 = dy * sy_step, y1 = (dy + 1) * sy_step;
            int iy0 = (int)y0, iy1 = (int)y1;
            if (iy1 >= sh) iy1 = sh - 1;
            for (int dx = 0; dx < dw; dx++) {
                float x0 = dx * sx_step, x1 = (dx + 1) * sx_step;
                int ix0 = (int)x0, ix1 = (int)x1;
                if (ix1 >= sw) ix1 = sw - 1;
                float sb = 0, sg = 0, sr = 0, sa = 0;
                for (int iy = iy0; iy <= iy1; iy++) {
                    float fy0 = iy > y0 ? (float)iy : y0;
                    float fy1 = (iy + 1) < y1 ? (float)(iy + 1) : y1;
                    float wy = fy1 - fy0;
                    if (wy <= 0) continue;
                    const unsigned *linha = src + (size_t)iy * sw;
                    for (int ix = ix0; ix <= ix1; ix++) {
                        float fx0 = ix > x0 ? (float)ix : x0;
                        float fx1 = (ix + 1) < x1 ? (float)(ix + 1) : x1;
                        float w = (fx1 - fx0) * wy;
                        if (w <= 0) continue;
                        unsigned p = linha[ix];
                        sb += (p & 255) * w;
                        sg += (p >> 8 & 255) * w;
                        sr += (p >> 16 & 255) * w;
                        sa += (p >> 24) * w;
                    }
                }
                int a = (int)(sa * inv_area + 0.5f);
                int r = (int)(sr * inv_area + 0.5f);
                int g = (int)(sg * inv_area + 0.5f);
                int b = (int)(sb * inv_area + 0.5f);
                if (a > 255) a = 255;
                if (r > a) r = a;
                if (g > a) g = a;
                if (b > a) b = a;
                dst[(size_t)dy * dw + dx] = (unsigned)a << 24 | (unsigned)r << 16 | (unsigned)g << 8 | (unsigned)b;
            }
        }
        return dst;
    }
    /* Bilinear quando amplia */
    for (int dy = 0; dy < dh; dy++) {
        float sy = ((dy + 0.5f) * sh / dh) - 0.5f;
        int y0 = (int)sy;
        if (sy < 0) y0 = 0;
        int y1 = y0 + 1 < sh ? y0 + 1 : sh - 1;
        float fy = sy - y0;
        if (fy < 0) fy = 0;
        if (fy > 1) fy = 1;
        for (int dx = 0; dx < dw; dx++) {
            float sx = ((dx + 0.5f) * sw / dw) - 0.5f;
            int x0 = (int)sx;
            if (sx < 0) x0 = 0;
            int x1 = x0 + 1 < sw ? x0 + 1 : sw - 1;
            float fx = sx - x0;
            if (fx < 0) fx = 0;
            if (fx > 1) fx = 1;
            unsigned p00 = src[(size_t)y0 * sw + x0], p10 = src[(size_t)y0 * sw + x1];
            unsigned p01 = src[(size_t)y1 * sw + x0], p11 = src[(size_t)y1 * sw + x1];
            float w00 = (1 - fx) * (1 - fy), w10 = fx * (1 - fy), w01 = (1 - fx) * fy, w11 = fx * fy;
            int a = (int)((p00 >> 24) * w00 + (p10 >> 24) * w10 + (p01 >> 24) * w01 + (p11 >> 24) * w11 + 0.5f);
            int r = (int)((p00 >> 16 & 255) * w00 + (p10 >> 16 & 255) * w10 + (p01 >> 16 & 255) * w01 + (p11 >> 16 & 255) * w11 + 0.5f);
            int g = (int)((p00 >> 8 & 255) * w00 + (p10 >> 8 & 255) * w10 + (p01 >> 8 & 255) * w01 + (p11 >> 8 & 255) * w11 + 0.5f);
            int b = (int)((p00 & 255) * w00 + (p10 & 255) * w10 + (p01 & 255) * w01 + (p11 & 255) * w11 + 0.5f);
            if (a > 255) a = 255;
            if (r > a) r = a;
            if (g > a) g = a;
            if (b > a) b = a;
            dst[(size_t)dy * dw + dx] = (unsigned)a << 24 | (unsigned)r << 16 | (unsigned)g << 8 | (unsigned)b;
        }
    }
    return dst;
}

unsigned hd_misturar(unsigned dst, unsigned src) {
    unsigned sa = src >> 24;
    if (sa == 0) return dst;
    if (sa == 255 || dst == 0) return src;
    unsigned inv = 255 - sa;
    unsigned r = (src >> 16 & 255) + ((dst >> 16 & 255) * inv + 127) / 255;
    unsigned g = (src >> 8  & 255) + ((dst >> 8  & 255) * inv + 127) / 255;
    unsigned b = (src       & 255) + ((dst       & 255) * inv + 127) / 255;
    unsigned a = sa + ((dst >> 24) * inv + 127) / 255;
    if (a > 255) a = 255;
    if (r > a) r = a;
    if (g > a) g = a;
    if (b > a) b = a;
    return a << 24 | r << 16 | g << 8 | b;
}

/* Dados gerados dos bichos HD */
typedef struct {
    const unsigned char *png;
    unsigned len;
    unsigned char fone_tipo; /* 0 = sem sobreposição (já tem fone ou dispensa), 1..N = índice em fones[] */
    short fx, fy, fw, fh;    /* retângulo destino do fone na grade fonte (HD_SRC_W x HD_SRC_H) */
} HdQuadro;

typedef struct {
    const unsigned char *png;
    unsigned len;
} HdPng;

typedef struct {
    const unsigned char *idx;
    int n;
} HdPose;

typedef struct {
    const wchar_t *nome;
    int src_w, src_h;
    const HdQuadro *quadros;
    int nquadros;
    const HdPng *fones;
    int nfones;
    HdPose pose[HD_N_TODAS], fone[HD_N_TODAS];
} HdBicho;

#include "shih_tzu_hd.h"
#include "jinbe_hd.h"

static const HdBicho HD_BICHOS[] = {
    HD_BICHO_SHIH_TZU,
    HD_BICHO_JINBE,
};
#define N_HD_BICHOS ((int)(sizeof(HD_BICHOS) / sizeof(HD_BICHOS[0])))

/* Cache dos quadros já redimensionados pra última escala desenhada */
typedef struct {
    int esc;
    unsigned **normal;   /* [nquadros] */
    unsigned **com_fone; /* [nquadros] */
} HdCache;

static _Thread_local HdCache g_cache[N_HD_BICHOS];

static void cache_limpar(int id) {
    HdCache *c = &g_cache[id];
    const HdBicho *b = &HD_BICHOS[id];
    if (c->normal) {
        for (int i = 0; i < b->nquadros; i++) free(c->normal[i]);
        free(c->normal);
        c->normal = NULL;
    }
    if (c->com_fone) {
        for (int i = 0; i < b->nquadros; i++) free(c->com_fone[i]);
        free(c->com_fone);
        c->com_fone = NULL;
    }
    c->esc = 0;
}

static unsigned *obter_quadro(int id, int qi, int com_fone, int esc) {
    const HdBicho *b = &HD_BICHOS[id];
    if (qi < 0 || qi >= b->nquadros) return NULL;
    HdCache *c = &g_cache[id];
    if (c->esc != esc) {
        cache_limpar(id);
        c->normal = (unsigned **)calloc((size_t)b->nquadros, sizeof(unsigned *));
        c->com_fone = (unsigned **)calloc((size_t)b->nquadros, sizeof(unsigned *));
        if (!c->normal || !c->com_fone) { cache_limpar(id); return NULL; }
        c->esc = esc;
    }
    int tw = HD_UW * esc, th = HD_UH * esc;
    const HdQuadro *q = &b->quadros[qi];
    if (!c->normal[qi]) {
        int sw = 0, sh = 0;
        unsigned *raw = hd_decodificar(q->png, q->len, &sw, &sh);
        if (!raw) return NULL;
        c->normal[qi] = hd_redimensionar(raw, sw, sh, tw, th);
        free(raw);
        if (!c->normal[qi]) return NULL;
    }
    if (!com_fone || q->fone_tipo == 0 || q->fone_tipo > b->nfones) return c->normal[qi];
    if (!c->com_fone[qi]) {
        unsigned *copia = (unsigned *)malloc((size_t)tw * th * 4);
        if (!copia) return c->normal[qi];
        memcpy(copia, c->normal[qi], (size_t)tw * th * 4);
        int fw0 = 0, fh0 = 0;
        const HdPng *fp = &b->fones[q->fone_tipo - 1];
        unsigned *fraw = hd_decodificar(fp->png, fp->len, &fw0, &fh0);
        if (fraw) {
            int dfw = (q->fw * tw + b->src_w / 2) / b->src_w;
            int dfh = (q->fh * th + b->src_h / 2) / b->src_h;
            int dfx = (q->fx * tw + b->src_w / 2) / b->src_w;
            int dfy = (q->fy * th + b->src_h / 2) / b->src_h;
            if (dfw > 0 && dfh > 0) {
                unsigned *fesc = hd_redimensionar(fraw, fw0, fh0, dfw, dfh);
                if (fesc) {
                    for (int y = 0; y < dfh; y++) {
                        int dy = dfy + y;
                        if (dy < 0 || dy >= th) continue;
                        for (int x = 0; x < dfw; x++) {
                            int dx = dfx + x;
                            if (dx < 0 || dx >= tw) continue;
                            copia[(size_t)dy * tw + dx] = hd_misturar(copia[(size_t)dy * tw + dx], fesc[(size_t)y * dfw + x]);
                        }
                    }
                    free(fesc);
                }
            }
            free(fraw);
        }
        c->com_fone[qi] = copia;
    }
    return c->com_fone[qi];
}

int hd_id_por_nome(const wchar_t *nome) {
    if (!nome) return -1;
    for (int i = 0; i < N_HD_BICHOS; i++)
        if (wcscmp(HD_BICHOS[i].nome, nome) == 0) return i;
    return -1;
}

int hd_nquadros(int id, int pose, int fone) {
    if (id < 0 || id >= N_HD_BICHOS || pose < 0 || pose >= HD_N_TODAS) return 0;
    const HdPose *p = fone ? &HD_BICHOS[id].fone[pose] : &HD_BICHOS[id].pose[pose];
    return p->n;
}

int hd_desenhar(int id, int pose, int idx, int fone, int giro, int espelhar,
                unsigned *dst, int dw, int dh, int x0, int y0, int esc) {
    if (id < 0 || id >= N_HD_BICHOS || pose < 0 || pose >= HD_N_TODAS || !dst || esc < 1) return 0;
    const HdPose *p = fone ? &HD_BICHOS[id].fone[pose] : &HD_BICHOS[id].pose[pose];
    if (p->n <= 0) return 0;
    int qi = p->idx[(idx >= 0 ? idx : 0) % p->n];
    unsigned *src = obter_quadro(id, qi, fone, esc);
    if (!src) return 0;

    int tw = HD_UW * esc, th = HD_UH * esc;
    int rw = (giro & 1) ? th : tw;
    int rh = (giro & 1) ? tw : th;
    /* centrado horizontalmente na caixa 20*esc do pet; pés sempre na base y0 + 16*esc */
    int ox = x0 + (HD_SPR_W * esc - rw) / 2;
    int oy = y0 + HD_SPR_H * esc - rh;

    for (int y = 0; y < rh; y++) {
        int dy = oy + y;
        if (dy < 0 || dy >= dh) continue;
        for (int x = 0; x < rw; x++) {
            int dx = ox + x;
            if (dx < 0 || dx >= dw) continue;
            int d = espelhar ? rw - 1 - x : x, sx = d, sy = y;
            if (giro == 1) { sx = y; sy = th - 1 - d; }
            else if (giro == 2) { sx = tw - 1 - d; sy = th - 1 - y; }
            else if (giro == 3) { sx = tw - 1 - y; sy = d; }
            unsigned px = src[(size_t)sy * tw + sx];
            if (px >> 24) dst[(size_t)dy * dw + dx] = hd_misturar(dst[(size_t)dy * dw + dx], px);
        }
    }
    return 1;
}

static unsigned apagar_reto(unsigned c) {
    unsigned a = c >> 24;
    if (!a) return 0;
    unsigned r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, l = (r * 30 + g * 59 + b * 11) / 100;
    l = 0x50 + l * 0x70 / 255;
    unsigned na = a * 0xA0 / 255;
    return na << 24 | l << 16 | l << 8 | l;
}

int hd_desenhar_icone(int id, unsigned *dst, int s, int ligado) {
    if (id < 0 || id >= N_HD_BICHOS || !dst || s < 1) return 0;
    const HdBicho *b = &HD_BICHOS[id];
    if (b->pose[HD_P_PARADO].n <= 0) return 0;
    int qi = b->pose[HD_P_PARADO].idx[0];
    int sw = 0, sh = 0;
    unsigned *raw = hd_decodificar(b->quadros[qi].png, b->quadros[qi].len, &sw, &sh);
    int ok = raw && hd_icone(raw, sw, sh, dst, s, ligado);
    free(raw);
    return ok;
}

int hd_icone(const unsigned *raw, int sw, int sh, unsigned *dst, int s, int ligado) {
    /* Recorta a caixa útil (não transparente) para o cachorrinho preencher bem o ícone 16x16/32x32 */
    int x0 = sw, y0 = sh, x1 = 0, y1 = 0;
    for (int y = 0; y < sh; y++)
        for (int x = 0; x < sw; x++)
            if ((raw[(size_t)y * sw + x] >> 24) > 20) {
                if (x < x0) x0 = x;
                if (y < y0) y0 = y;
                if (x > x1) x1 = x;
                if (y > y1) y1 = y;
            }
    if (x1 < x0 || y1 < y0) return 0;
    int bw = x1 - x0 + 1, bh = y1 - y0 + 1, lado = bw > bh ? bw : bh;
    unsigned *quad = (unsigned *)calloc((size_t)lado * lado, 4);
    if (!quad) return 0;
    int px0 = (lado - bw) / 2, py0 = (lado - bh) / 2;
    for (int y = 0; y < bh; y++)
        memcpy(quad + (size_t)(py0 + y) * lado + px0, raw + (size_t)(y0 + y) * sw + x0, (size_t)bw * 4);

    unsigned *esc = hd_redimensionar(quad, lado, lado, s, s);
    free(quad);
    if (!esc) return 0;
    for (int i = 0; i < s * s; i++) {
        unsigned p = esc[i], a = p >> 24;
        if (!a) { dst[i] = 0; continue; }
        /* ícone usa alpha direto (não pré-multiplicado) */
        unsigned r = (p >> 16 & 255) * 255 / a;
        unsigned g = (p >> 8  & 255) * 255 / a;
        unsigned bl = (p      & 255) * 255 / a;
        if (r > 255) r = 255;
        if (g > 255) g = 255;
        if (bl > 255) bl = 255;
        unsigned c = a << 24 | r << 16 | g << 8 | bl;
        dst[i] = ligado ? c : apagar_reto(c);
    }
    free(esc);
    return 1;
}

void hd_soltar(void) {
    for (int i = 0; i < N_HD_BICHOS; i++) cache_limpar(i);
}

void hd_encerrar(void) {
    hd_soltar();
    if (g_gp.ok) {
        g_gp.shutdown(g_gp.token);
        g_gp.ok = 0;
    }
    if (g_gp.dll) {
        FreeLibrary(g_gp.dll);
        g_gp.dll = NULL;
    }
    g_gp.tentou = 0;
}

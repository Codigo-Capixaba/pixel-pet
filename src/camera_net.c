#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <winhttp.h>
#include <wincodec.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "camera.h"
#include "camera_net.h"

#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif

#define PAGINA_MAX (2 * 1024 * 1024)
#define FOTO_MAX   (512 * 1024)
#define FOTO_HD_MAX (2 * 1024 * 1024) /* a da Windy, 1920x1080 (~250 KB) */
#define FOTO_W_MAX 1920
#define FOTO_H_MAX 1080
/* a página só entrega o HTML completo a um navegador */
#define AGENTE L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0 Safari/537.36"

/* os GUIDs aqui mesmo (como no skin_png.c) */
static const GUID CLSID_FABRICA = { 0xcacaf262, 0x9370, 0x4615, { 0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a } };
static const GUID IID_FABRICA = { 0xec5ec8a9, 0xc395, 0x4314, { 0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70 } };
static const GUID FORMATO_PBGRA = { 0x6fddc324, 0x4e03, 0x4bfe, { 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x10 } };

/* a URL assinada guardada (só a thread mexe): vale até faltar CAM_FOLGA_S */
static char g_url[CAM_URL_MAX];
static int g_url_cam = -1;
static long long g_url_expira;

const char *cam_status_nome(CamStatus s) {
    static const char *const n[] = { "ok", "pagina", "url", "foto", "decodificar" };
    return (unsigned)s < sizeof n / sizeof n[0] ? n[s] : "?";
}

static long long agora_utc(void) {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULONGLONG t = ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    return (long long)((t - 116444736000000000ULL) / 10000000ULL);
}

/* HTTPS com tempo e tamanho limitados, sem cookie. 1 = respondeu (veja status) */
int cam_http(const char *url8, const CamPedido *p, CamResposta *r) {
    WCHAR url[CAM_URL_MAX], host[256], caminho[CAM_URL_MAX], extra[CAM_URL_MAX];
    *r = (CamResposta){ 0 };
    if (!MultiByteToWideChar(CP_UTF8, 0, url8, -1, url, CAM_URL_MAX)) return 0;
    URL_COMPONENTS u = { .dwStructSize = sizeof u, .lpszHostName = host, .dwHostNameLength = 256,
                         .lpszUrlPath = caminho, .dwUrlPathLength = CAM_URL_MAX,
                         .lpszExtraInfo = extra, .dwExtraInfoLength = CAM_URL_MAX };
    if (!WinHttpCrackUrl(url, 0, 0, &u) || u.nScheme != INTERNET_SCHEME_HTTPS) return 0;
    if (lstrlenW(caminho) + lstrlenW(extra) >= CAM_URL_MAX) return 0;
    lstrcatW(caminho, extra);
    HINTERNET s = WinHttpOpen(AGENTE, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0);
    if (!s) s = WinHttpOpen(AGENTE, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (s) WinHttpSetTimeouts(s, 5000, 5000, 5000, 10000);
    HINTERNET c = s ? WinHttpConnect(s, host, u.nPort, 0) : NULL;
    HINTERNET q = c ? WinHttpOpenRequest(c, p->metodo ? p->metodo : L"GET", caminho, NULL, NULL, NULL, WINHTTP_FLAG_SECURE)
                    : NULL;
    DWORD sem_cookie = WINHTTP_DISABLE_COOKIES, ts = sizeof r->status;
    if (p->cabecalhos) sem_cookie |= WINHTTP_DISABLE_REDIRECTS; /* token e chave não seguem pra outro servidor */
    if (q) WinHttpSetOption(q, WINHTTP_OPTION_DISABLE_FEATURE, &sem_cookie, sizeof sem_cookie);
    int ok = q &&
             WinHttpSendRequest(q, p->cabecalhos ? p->cabecalhos : L"Accept: */*\r\nAccept-Language: pt-BR,pt;q=0.9\r\n",
                                (DWORD)-1, (LPVOID)p->corpo, p->ncorpo, p->ncorpo, 0) &&
             WinHttpReceiveResponse(q, NULL) &&
             WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &r->status, &ts, NULL);
    if (ok && (r->status == 200 || p->corpo_erro)) {
        WCHAR lm[64];
        DWORD tl = sizeof lm;
        if (r->status == 200 &&
            WinHttpQueryHeaders(q, WINHTTP_QUERY_LAST_MODIFIED, WINHTTP_HEADER_NAME_BY_INDEX, lm, &tl, NULL))
            WideCharToMultiByte(CP_UTF8, 0, lm, -1, r->last_mod, sizeof r->last_mod, NULL, NULL);
        r->buf = malloc(p->max + 1);
        DWORD lido;
        while (r->buf && WinHttpReadData(q, r->buf + r->n, p->max - r->n, &lido) && lido) {
            r->n += lido;
            if (r->n >= p->max) { free(r->buf); r->buf = NULL; } /* grande demais: não é o que a gente quer */
        }
        if (r->buf) r->buf[r->n] = 0;
        else ok = 0;
    }
    if (q) WinHttpCloseHandle(q);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return ok;
}

/* GET anônimo (o da câmera) */
static int baixar(const char *url8, DWORD max, CamResposta *r) {
    CamPedido p = { .max = max };
    return cam_http(url8, &p, r);
}

/* a página da câmera -> a URL assinada (guardada com a validade); o HTML é solto na hora */
static CamStatus pegar_url(int camera, CamFoto *out) {
    CamResposta r;
    int ok = baixar(CAMERAS[camera].pagina, PAGINA_MAX, &r);
    out->http = r.status;
    if (!ok || r.status != 200) { free(r.buf); return CAMNET_PAGINA; }
    int n = cam_extrair_url(r.buf, CAMERAS[camera].marcador, g_url, sizeof g_url);
    free(r.buf);
    if (!n) { g_url_cam = -1; return CAMNET_URL; }
    g_url_cam = camera;
    g_url_expira = cam_url_expira(g_url); /* sem validade: 0, e a próxima foto pega a página de novo */
    return CAMNET_OK;
}

/* JPEG na memória -> BGRA pré-multiplicado; com alvo (alvo_w, alvo_h > 0), reduzido pra esse tamanho (Fant), ou, com
   teto, só reduzido pra caber nele mantendo a proporção */
static unsigned *decodificar(const char *dados, DWORD n, int alvo_w, int alvo_h, int teto, int *w, int *h) {
    IWICImagingFactory *f = NULL;
    IWICStream *st = NULL;
    IWICBitmapDecoder *dec = NULL;
    IWICBitmapFrameDecode *fr = NULL;
    IWICBitmapScaler *esc = NULL;
    IWICFormatConverter *cv = NULL;
    unsigned *px = NULL;
    UINT lw = 0, lh = 0;
    int ok = SUCCEEDED(CoCreateInstance(&CLSID_FABRICA, NULL, CLSCTX_INPROC_SERVER, &IID_FABRICA, (void **)&f)) &&
             SUCCEEDED(IWICImagingFactory_CreateStream(f, &st)) &&
             SUCCEEDED(IWICStream_InitializeFromMemory(st, (BYTE *)dados, n)) &&
             SUCCEEDED(IWICImagingFactory_CreateDecoderFromStream(f, (IStream *)st, NULL, WICDecodeMetadataCacheOnDemand,
                                                                 &dec)) &&
             SUCCEEDED(IWICBitmapDecoder_GetFrame(dec, 0, &fr)) && SUCCEEDED(IWICBitmapFrameDecode_GetSize(fr, &lw, &lh)) &&
             lw > 0 && lh > 0 && lw <= FOTO_W_MAX && lh <= FOTO_H_MAX;
    IWICBitmapSource *fonte = (IWICBitmapSource *)fr;
    if (ok && teto) {
        ok = cam_reduzir((int)lw, (int)lh, alvo_w, alvo_h, &alvo_w, &alvo_h);
        if (alvo_w == (int)lw && alvo_h == (int)lh) alvo_w = alvo_h = 0; /* já cabe */
    }
    if (ok && alvo_w > 0 && alvo_h > 0) {
        ok = SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(f, &esc)) &&
             SUCCEEDED(IWICBitmapScaler_Initialize(esc, fonte, (UINT)alvo_w, (UINT)alvo_h, WICBitmapInterpolationModeFant));
        fonte = (IWICBitmapSource *)esc;
        lw = (UINT)alvo_w;
        lh = (UINT)alvo_h;
    }
    ok = ok && SUCCEEDED(IWICImagingFactory_CreateFormatConverter(f, &cv)) &&
         SUCCEEDED(IWICFormatConverter_Initialize(cv, fonte, &FORMATO_PBGRA, WICBitmapDitherTypeNone, NULL, 0.0,
                                                  WICBitmapPaletteTypeCustom)) &&
         (px = malloc((size_t)lw * lh * 4)) &&
         SUCCEEDED(IWICFormatConverter_CopyPixels(cv, NULL, lw * 4, lw * lh * 4, (BYTE *)px));
    if (cv) IWICFormatConverter_Release(cv);
    if (esc) IWICBitmapScaler_Release(esc);
    if (fr) IWICBitmapFrameDecode_Release(fr);
    if (dec) IWICBitmapDecoder_Release(dec);
    if (st) IWICStream_Release(st);
    if (f) IWICImagingFactory_Release(f);
    if (!ok) { free(px); return NULL; }
    *w = (int)lw;
    *h = (int)lh;
    return px;
}

unsigned *cam_decodificar(const char *dados, DWORD n, int alvo_w, int alvo_h, int *w, int *h) {
    return decodificar(dados, n, alvo_w, alvo_h, 0, w, h);
}

/* link fixo (Windy): um GET e a foto, reduzida a CAM_HD_W x CAM_HD_H */
static void baixar_fixa(int camera, CamFoto *out) {
    CamResposta r;
    int ok = baixar(CAMERAS[camera].foto, FOTO_HD_MAX, &r);
    out->http = r.status;
    if (!ok || r.status != 200 || r.n < 4 || (unsigned char)r.buf[0] != 0xFF || (unsigned char)r.buf[1] != 0xD8) {
        free(r.buf);
        out->status = CAMNET_FOTO;
        return;
    }
    out->px = decodificar(r.buf, r.n, CAM_HD_W, CAM_HD_H, 1, &out->w, &out->h);
    out->captura_utc = cam_last_modified(r.last_mod);
    free(r.buf);
    out->status = out->px ? CAMNET_OK : CAMNET_DECODIFICAR;
    out->ok = out->px != NULL;
}

int cam_net_baixar(int camera, CamFoto *out) {
    DWORD t0 = GetTickCount();
    *out = (CamFoto){ .camera = camera };
    if (camera < 0 || camera >= N_CAMERAS) { out->status = CAMNET_URL; return 0; }
    if (CAMERAS[camera].foto) {
        baixar_fixa(camera, out);
        out->ms = (int)(GetTickCount() - t0);
        return out->ok;
    }
    for (int tentativa = 0; tentativa < 2; tentativa++) {
        int nova = 0;
        if (g_url_cam != camera || !cam_url_vale(g_url_expira, agora_utc(), CAM_FOLGA_S)) {
            CamStatus s = pegar_url(camera, out);
            if (s != CAMNET_OK) { out->status = s; break; }
            nova = 1;
        }
        CamResposta r;
        int ok = baixar(g_url, FOTO_MAX, &r);
        out->http = r.status;
        if (ok && r.status == 403 && !nova) { /* a URL guardada não vale mais: a página outra vez, uma vez */
            g_url_cam = -1;
            out->de_novo = 1;
            continue;
        }
        if (!ok || r.status != 200 || r.n < 4 || (unsigned char)r.buf[0] != 0xFF || (unsigned char)r.buf[1] != 0xD8) {
            free(r.buf);
            out->status = CAMNET_FOTO;
            break;
        }
        out->px = cam_decodificar(r.buf, r.n, 0, 0, &out->w, &out->h);
        out->captura_utc = cam_last_modified(r.last_mod);
        free(r.buf);
        out->status = out->px ? CAMNET_OK : CAMNET_DECODIFICAR;
        out->ok = out->px != NULL;
        break;
    }
    if (g_url_expira == 0) g_url_cam = -1; /* URL sem validade: não é guardada */
    out->ms = (int)(GetTickCount() - t0);
    return out->ok;
}

void cam_foto_liberar(CamFoto *f) {
    if (!f) return;
    free(f->px);
    f->px = NULL;
}

/* ---------- a thread ---------- */

static HANDLE g_evento, g_thread;
static volatile LONG g_fila; /* bits 1 << câmera: as pedidas que a thread ainda não pegou */
static HWND g_dest;
static UINT g_msg;

static DWORD WINAPI rodar(LPVOID nada) {
    (void)nada;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    for (;;) {
        WaitForSingleObject(g_evento, INFINITE);
        LONG fila;
        while ((fila = InterlockedCompareExchange(&g_fila, 0, 0)) != 0) { /* uma por vez, na ordem das câmeras */
            int camera = 0;
            while (!(fila & 1L << camera)) camera++;
            InterlockedAnd(&g_fila, ~(1L << camera));
            CamFoto *f = calloc(1, sizeof *f);
            int ok = f && cam_net_baixar(camera, f);
            if (!f) continue;
            f->camera = camera;
            if (!PostMessageW(g_dest, g_msg, (WPARAM)ok, (LPARAM)f)) { cam_foto_liberar(f); free(f); }
        }
    }
}

int cam_net_pedir(HWND h, UINT msg, int camera) {
    if (camera < 0 || camera >= N_CAMERAS) return 0;
    g_dest = h;
    g_msg = msg;
    if (!g_evento) g_evento = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (g_evento && !g_thread) {
        g_thread = CreateThread(NULL, 64 * 1024, rodar, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
        if (g_thread) SetThreadPriority(g_thread, THREAD_PRIORITY_BELOW_NORMAL);
    }
    if (!g_evento || !g_thread) return 0;
    InterlockedOr(&g_fila, 1L << camera);
    SetEvent(g_evento);
    return 1;
}

long long cam_agora_utc(void) { return agora_utc(); }

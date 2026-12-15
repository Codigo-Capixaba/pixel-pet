#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <objbase.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "camera.h"
#include "ponte_net.h"

#define TOKEN_URL    PONTE_HOST "/api/auth/token"
#define IMAGEM_URL   PONTE_HOST "/api/imagem/"
#define TOKEN_MS     (55ULL * 60 * 1000) /* o token vale 1 h: guarda 55 min */
#define FOTO_MAX     (1024 * 1024)
#define ROTAS_MAX    (64 * 1024)
#define CHAVE_MAX    GOOGLE_CHAVE_MAX

static WCHAR g_ini[MAX_PATH];
/* o token da Ceturb (só a thread mexe) */
static char g_token[PONTE_TOKEN_MAX];
static ULONGLONG g_token_t;

void ponte_net_config(const WCHAR *ini) {
    lstrcpynW(g_ini, ini ? ini : L"", MAX_PATH);
}

/* ---------- fotos ---------- */

static int token_novo(DWORD *http) {
    CamPedido p = { .cabecalhos = L"Accept: application/json\r\n", .max = 16 * 1024 };
    CamResposta r;
    g_token[0] = 0;
    int ok = cam_http(TOKEN_URL, &p, &r);
    *http = r.status;
    if (ok && r.status == 200 && ponte_json_texto(r.buf, "token", g_token, sizeof g_token) && ponte_token_ok(g_token))
        g_token_t = GetTickCount64();
    else g_token[0] = 0;
    free(r.buf);
    return g_token[0] != 0;
}

int ponte_net_foto(int cam, CamFoto *out) {
    ULONGLONG t0 = GetTickCount64();
    *out = (CamFoto){ .camera = cam };
    if (cam < 0 || cam >= N_PONTE_CAMS) { out->status = CAMNET_URL; return 0; }
    char url[128];
    snprintf(url, sizeof url, "%s%s", IMAGEM_URL, PONTE_CAMS[cam].api);
    int ncab = PONTE_TOKEN_MAX + 96;
    WCHAR *cab = malloc(sizeof(WCHAR) * (size_t)ncab);
    if (!cab) { out->status = CAMNET_FOTO; return 0; }
    for (int tentativa = 0; tentativa < 2; tentativa++) {
        int novo = 0;
        if (!g_token[0] || GetTickCount64() - g_token_t >= TOKEN_MS) {
            if (!token_novo(&out->http)) { out->status = CAMNET_URL; break; } /* sem token */
            novo = 1;
        }
        /* o JWT pode passar de 1024 caracteres (o teto do wsprintf) */
        _snwprintf(cab, (size_t)ncab - 1, L"Accept: image/jpeg,*/*\r\nAuthorization: Bearer %hs\r\n", g_token);
        cab[ncab - 1] = 0;
        CamPedido p = { .cabecalhos = cab, .max = FOTO_MAX };
        CamResposta r;
        int ok = cam_http(url, &p, &r);
        out->http = r.status;
        if (ok && r.status == 401 && !novo) { /* venceu antes da hora: renova uma vez e repete */
            free(r.buf);
            g_token[0] = 0;
            out->de_novo = 1;
            continue;
        }
        if (!ok || r.status != 200 || r.n < 4 || (unsigned char)r.buf[0] != 0xFF || (unsigned char)r.buf[1] != 0xD8) {
            if (ok && r.status == 401) g_token[0] = 0;
            free(r.buf);
            out->status = CAMNET_FOTO;
            break;
        }
        out->px = cam_decodificar(r.buf, r.n, PONTE_FOTO_W, PONTE_FOTO_H, &out->w, &out->h);
        out->captura_utc = cam_last_modified(r.last_mod);
        free(r.buf);
        out->status = out->px ? CAMNET_OK : CAMNET_DECODIFICAR;
        out->ok = out->px != NULL;
        break;
    }
    free(cab);
    out->ms = (int)(GetTickCount64() - t0);
    return out->ok;
}

/* ---------- rotas ---------- */

int google_ler_chave(const WCHAR *ini, const WCHAR *secao, char *k) {
    WCHAR arq[MAX_PATH];
    char b[CHAVE_MAX + 16];
    DWORD n = 0;
    k[0] = 0;
    if (!ini || !ini[0]) return 0;
    if ((!secao || !GetPrivateProfileStringW(secao, L"chave_arquivo", L"", arq, MAX_PATH, ini) || !arq[0]) &&
        (!GetPrivateProfileStringW(L"ponte", L"chave_arquivo", L"", arq, MAX_PATH, ini) || !arq[0]))
        return 0;
    HANDLE f = CreateFileW(arq, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    int lido = ReadFile(f, b, sizeof b, &n, NULL);
    CloseHandle(f);
    int i0 = n >= 3 && (unsigned char)b[0] == 0xEF && (unsigned char)b[1] == 0xBB && (unsigned char)b[2] == 0xBF ? 3 : 0;
    int fim = (int)n;
    while (fim > i0 && (b[fim - 1] == '\r' || b[fim - 1] == '\n' || b[fim - 1] == ' ' || b[fim - 1] == '\t')) fim--;
    int ok = lido && n < sizeof b && fim > i0 && fim - i0 <= CHAVE_MAX;
    for (int i = i0; ok && i < fim; i++) {
        char c = b[i];
        ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
    }
    if (ok) {
        memcpy(k, b + i0, (size_t)(fim - i0));
        k[fim - i0] = 0;
    }
    SecureZeroMemory(b, sizeof b);
    return ok;
}

static int hoje(void) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    return st.wYear * 10000 + st.wMonth * 100 + st.wDay;
}

static PonteCota cota_ler(void) {
    PonteCota c = { (int)GetPrivateProfileIntW(L"ponte", L"cota_dia", 0, g_ini),
                    (int)GetPrivateProfileIntW(L"ponte", L"cota_n", 0, g_ini) };
    return c;
}

static int cota_gravar(const PonteCota *c) {
    WCHAR v[16];
    wsprintfW(v, L"%d", c->dia);
    int ok = WritePrivateProfileStringW(L"ponte", L"cota_dia", v, g_ini);
    wsprintfW(v, L"%d", c->n);
    return ok && WritePrivateProfileStringW(L"ponte", L"cota_n", v, g_ini);
}

void ponte_net_rotas(PonteRotas *o) {
    memset(o, 0, sizeof *o);
    o->res[PONTE_S] = o->res[PONTE_N] = -1;
    char chave[CHAVE_MAX + 1];
    if (!google_ler_chave(g_ini, L"ponte", chave)) { o->motivo = PONTE_R_SEM_CHAVE; return; }
    /* a cota: reservada e gravada antes de enviar (falha também conta) */
    int d = hoje();
    PonteCota c = cota_ler();
    o->cota_n = d > c.dia ? 0 : c.n;
    if (!ponte_cota_pode(&c, d, N_SENTIDOS)) { SecureZeroMemory(chave, sizeof chave); o->motivo = PONTE_R_COTA; return; }
    ponte_cota_usar(&c, d, N_SENTIDOS);
    o->cota_n = c.n;
    if (!cota_gravar(&c)) { SecureZeroMemory(chave, sizeof chave); o->motivo = PONTE_R_COTA; return; }
    WCHAR cab[CHAVE_MAX + 256];
    _snwprintf(cab, sizeof cab / sizeof cab[0] - 1,
               L"Content-Type: application/json\r\nX-Goog-Api-Key: %hs\r\nX-Goog-FieldMask: %hs\r\n", chave, PONTE_MASCARA);
    cab[sizeof cab / sizeof cab[0] - 1] = 0;
    SecureZeroMemory(chave, sizeof chave);
    o->motivo = PONTE_R_OK;
    for (int s = 0; s < N_SENTIDOS; s++) {
        char corpo[640];
        int nc = ponte_corpo(s, corpo, sizeof corpo);
        ULONGLONG t0 = GetTickCount64();
        CamPedido p = { .metodo = L"POST", .cabecalhos = cab, .corpo = corpo, .ncorpo = (DWORD)nc, .max = ROTAS_MAX,
                        .corpo_erro = 1 };
        CamResposta r;
        int ok = nc > 0 && cam_http(PONTE_ROTAS_URL, &p, &r);
        o->http[s] = r.status;
        o->ms[s] = (int)(GetTickCount64() - t0);
        if (ok && r.buf) {
            o->res[s] = ponte_resolver(r.buf, &o->s[s], o->status[s], sizeof o->status[s]);
            if (o->res[s] == PONTE_P_OK) lstrcpynA(o->status[s], "OK", sizeof o->status[s]);
        }
        free(r.buf);
        if (o->res[s] != PONTE_P_OK) o->motivo = PONTE_R_FALHOU;
        if (r.status == 429 || !strcmp(o->status[s], "RESOURCE_EXHAUSTED")) { /* para até o dia seguinte */
            c = cota_ler();
            ponte_cota_esgotar(&c, d);
            cota_gravar(&c);
            o->esgotou = 1;
            break;
        }
    }
    SecureZeroMemory(cab, sizeof cab);
}

/* ---------- a thread ---------- */

static HANDLE g_evento, g_thread;
static volatile LONG g_trab;
static HWND g_dest;
static UINT g_msg_foto, g_msg_rotas;

static DWORD WINAPI rodar(LPVOID nada) {
    (void)nada;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    for (;;) {
        WaitForSingleObject(g_evento, INFINITE);
        LONG t = InterlockedExchange(&g_trab, 0);
        HWND h = g_dest;
        if (t & PONTE_J_FOTOS) /* em série; a última avisa que acabou */
            for (int i = 0; i < N_PONTE_CAMS; i++) {
                CamFoto *f = calloc(1, sizeof *f);
                int ok = f && ponte_net_foto(i, f);
                if (!PostMessageW(h, g_msg_foto, (WPARAM)(i | ok << 8), (LPARAM)f) && f) { cam_foto_liberar(f); free(f); }
            }
        if (t & PONTE_J_ROTAS) {
            PonteRotas *r = malloc(sizeof *r);
            if (r) ponte_net_rotas(r);
            if (!PostMessageW(h, g_msg_rotas, 0, (LPARAM)r)) free(r);
        }
    }
}

int ponte_net_pedir(HWND h, UINT msg_foto, UINT msg_rotas, int trabalhos) {
    if (!trabalhos) return 0;
    g_dest = h;
    g_msg_foto = msg_foto;
    g_msg_rotas = msg_rotas;
    if (!g_evento) g_evento = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (g_evento && !g_thread) {
        g_thread = CreateThread(NULL, 64 * 1024, rodar, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
        if (g_thread) SetThreadPriority(g_thread, THREAD_PRIORITY_BELOW_NORMAL);
    }
    if (!g_evento || !g_thread) return 0;
    InterlockedOr(&g_trab, trabalhos);
    SetEvent(g_evento);
    return 1;
}

/* Simulador do main.c de verdade (ver sim_main.h): inclui o src/main.c com as funções do Windows que
   mexem em janela, timer, entrada, monitor e sessões trocadas por versões falsas (macros abaixo). Nada
   aparece na tela: cada UpdateLayeredWindow guarda uma cópia do que a janela mostraria, então dá pra
   conferir o que estaria desenhado. A config e o luta-trava.log vão pra %TEMP%\pixel-pet-teste-luta-<pid>, apagada no fim. */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <mmdeviceapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include "sim_main.h"

/* ---------------- o Windows falso ---------------- */
#define MAXJ 128
#define MAXMON 3
#define MAXTROCAS 64
typedef struct {
    int vivo, visivel, z; /* z: maior = mais em cima */
    WCHAR cls[32];
    DWORD ex;
    int x, y, w, h;
    unsigned *px; /* cópia do que a janela mostra (último UpdateLayeredWindow) */
    int pw, ph;
} JanelaF;
static struct {
    double now; /* ms */
    DWORD last_input;
    POINT cursor;
    HWND capture;
    JanelaF j[MAXJ];
    RECT mon[MAXMON], work[MAXMON];
    int dpi[MAXMON], nmon;
    float peak;
    int z, quant, sem_vigia, disparos;
    UINT menu_lutar; /* GetMenuState do Lutar agora no último menu aberto (0xFFFFFFFF = não tem) */
    UINT menu_wakanda; /* o mesmo da Chegada em Wakanda */
    UINT menu_martelo; /* e da Cena do martelo */
    WCHAR menu_raio[64]; /* rótulo do item da ação da digitação no último menu aberto */
    double acordou; /* última volta do laço de mensagens */
    /* janela dos raios: quantas vezes foi pra tela e quando, onde estava, e a medida de brilho (se ligada) */
    int trovao_updates, trovao_criadas, trovao_viva, medir_brilho, trovao_tinta, trovao_brancos_max;
    double trovao_t[MAXTROCAS], trovao_grande[MAXTROCAS];
    int ngrande;
    double trovao_delta_max;
    RECT trovao_ret;
    unsigned char *lum_ant; /* luminância de cada pixel do desenho anterior, 0 a 255 */
    int lum_w, lum_h;
    /* a cena composta (todas as janelas visíveis por cima do fundo preto, na área de trabalho inteira): medida
       a cada volta do laço em que alguma janela mudou */
    int medir_cena, cena_sujo, cena_composicoes, cena_ngrande, cena_brancos_feixe, cena_feixe_px;
    double cena_grande[1024], cena_delta_max;
    unsigned char *cena_lum;
    int cena_l, cena_t, cena_w, cena_h;
} S;

/* configuração dos monitores pro próximo sim_montar (0 = a do relato) */
static struct { int n; RECT work[MAXMON], mon[MAXMON]; int dpi[MAXMON]; } CFG;

typedef struct { int ativo; UINT iv; double due; } TimerF;
static TimerF T[16];

static HWND hw_de(int i) { return (HWND)(uintptr_t)(0x7000 + i * 16); }
static int idx_de(HWND h) {
    uintptr_t v = (uintptr_t)h;
    if (v < 0x7000 || (v - 0x7000) % 16) return -1;
    int i = (int)((v - 0x7000) / 16);
    return i >= 0 && i < MAXJ && S.j[i].vivo ? i : -1;
}

static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l); /* do main.c */
static void trovao_foi_pra_tela(const JanelaF *j, const unsigned *px, int sw);

static HWND WINAPI f_CreateWindowExW(DWORD ex, LPCWSTR cls, LPCWSTR t, DWORD st, int x, int y, int w, int h, HWND p, HMENU m,
                                     HINSTANCE in, LPVOID par) {
    (void)t; (void)st; (void)p; (void)m; (void)in; (void)par;
    for (int i = 1; i < MAXJ; i++)
        if (!S.j[i].vivo) {
            JanelaF *j = &S.j[i];
            memset(j, 0, sizeof *j);
            j->vivo = 1;
            lstrcpynW(j->cls, cls, 32);
            j->ex = ex;
            j->x = x; j->y = y; j->w = w; j->h = h;
            j->z = ++S.z;
            return hw_de(i);
        }
    return NULL;
}
static void trovao_saiu(void);
static LRESULT CALLBACK cfg_proc(HWND h, UINT m, WPARAM w, LPARAM l);
static BOOL WINAPI f_DestroyWindow(HWND h) {
    int i = idx_de(h);
    if (i < 0) return FALSE;
    if (lstrcmpW(S.j[i].cls, L"pixel-pet-trovao") == 0) trovao_saiu();
    if (S.j[i].visivel) S.cena_sujo = 1;
    if (S.capture == h) { S.capture = NULL; wndproc(h, WM_CAPTURECHANGED, 0, 0); } /* como o Windows faz */
    if (lstrcmpW(S.j[i].cls, L"pixel-pet-config") == 0) cfg_proc(h, WM_DESTROY, 0, 0);
    else wndproc(h, WM_DESTROY, 0, 0);
    free(S.j[i].px);
    memset(&S.j[i], 0, sizeof S.j[i]);
    return TRUE;
}
static BOOL WINAPI f_ShowWindow(HWND h, int cmd) {
    int i = idx_de(h);
    if (i < 0) return FALSE;
    int antes = S.j[i].visivel;
    S.j[i].visivel = cmd != SW_HIDE;
    if (antes != S.j[i].visivel) S.cena_sujo = 1;
    if (cmd != SW_HIDE) S.j[i].z = ++S.z;
    return antes;
}
static BOOL WINAPI f_IsWindowVisible(HWND h) { int i = idx_de(h); return i >= 0 && S.j[i].visivel; }
static BOOL WINAPI f_SetWindowPos(HWND h, HWND after, int x, int y, int cx, int cy, UINT fl) {
    int i = idx_de(h);
    if (i < 0) return FALSE;
    if (!(fl & SWP_NOMOVE)) { S.j[i].x = x; S.j[i].y = y; }
    if (!(fl & SWP_NOSIZE)) { S.j[i].w = cx; S.j[i].h = cy; }
    int a = idx_de(after);
    if (fl & SWP_NOZORDER) return TRUE;
    if (a >= 0 && a != i) { /* logo abaixo de after: quem está dali pra cima sobe um */
        int za = S.j[a].z;
        for (int k = 1; k < MAXJ; k++)
            if (S.j[k].vivo && S.j[k].z >= za) S.j[k].z++;
        S.j[i].z = za;
        S.z++;
    } else S.j[i].z = ++S.z;
    return TRUE;
}
static BOOL WINAPI f_GetWindowRect(HWND h, LPRECT r) {
    int i = idx_de(h);
    if (i < 0) return FALSE;
    *r = (RECT){ S.j[i].x, S.j[i].y, S.j[i].x + S.j[i].w, S.j[i].y + S.j[i].h };
    return TRUE;
}
static BOOL WINAPI f_UpdateLayeredWindow(HWND h, HDC dst, POINT *pos, SIZE *tam, HDC src, POINT *psrc, COLORREF k, BLENDFUNCTION *bf,
                                         DWORD fl) {
    (void)dst; (void)k; (void)bf; (void)fl;
    int i = idx_de(h);
    if (i < 0) return FALSE;
    JanelaF *j = &S.j[i];
    if (pos) { j->x = pos->x; j->y = pos->y; }
    if (tam) { j->w = tam->cx; j->h = tam->cy; }
    if (!src) return TRUE;
    HBITMAP bm = (HBITMAP)GetCurrentObject(src, OBJ_BITMAP);
    DIBSECTION ds;
    if (!bm || GetObjectW(bm, sizeof ds, &ds) != sizeof ds || !ds.dsBm.bmBits) return FALSE;
    int sw = ds.dsBm.bmWidth, sh = ds.dsBm.bmHeight < 0 ? -ds.dsBm.bmHeight : ds.dsBm.bmHeight;
    int ox = psrc ? psrc->x : 0, oy = psrc ? psrc->y : 0;
    if (ox + j->w > sw || oy + j->h > sh) return FALSE;
    GdiFlush();
    S.cena_sujo = 1;
    if (lstrcmpW(j->cls, L"pixel-pet-trovao") == 0) {
        trovao_foi_pra_tela(j, ds.dsBm.bmBits, sw);
        if (!S.medir_brilho && !S.medir_cena) return TRUE;
    }
    free(j->px);
    j->px = malloc((size_t)j->w * j->h * 4);
    j->pw = j->w;
    j->ph = j->h;
    const unsigned *b = ds.dsBm.bmBits;
    for (int y = 0; y < j->h; y++) memcpy(j->px + (size_t)y * j->w, b + (size_t)(oy + y) * sw + ox, (size_t)j->w * 4);
    return TRUE;
}
static LONG WINAPI f_GetWindowLongW(HWND h, int n) { int i = idx_de(h); return i >= 0 && n == GWL_EXSTYLE ? (LONG)S.j[i].ex : 0; }
static int WINAPI f_GetWindowTextLengthW(HWND h) { (void)h; return 0; }
static BOOL WINAPI f_IsIconic(HWND h) { (void)h; return FALSE; }
static HRESULT WINAPI f_DwmGetWindowAttribute(HWND h, DWORD a, PVOID v, DWORD n) { (void)h; (void)a; (void)v; (void)n; return E_FAIL; }
static UINT WINAPI f_GetDpiForWindow(HWND h) { (void)h; return 96; }
static LRESULT WINAPI f_DefWindowProcW(HWND h, UINT m, WPARAM w, LPARAM l) { (void)h; (void)m; (void)w; (void)l; return 0; }
static HWND WINAPI f_SetCapture(HWND h) {
    HWND a = S.capture;
    if (a && a != h) { S.capture = h; wndproc(a, WM_CAPTURECHANGED, 0, (LPARAM)h); }
    S.capture = h;
    return a;
}
static BOOL WINAPI f_ReleaseCapture(void) {
    HWND a = S.capture;
    S.capture = NULL;
    if (a) wndproc(a, WM_CAPTURECHANGED, 0, 0);
    return TRUE;
}
static BOOL WINAPI f_SetForegroundWindow(HWND h) { (void)h; return TRUE; }
#define SIM_IDM_LUTAR 124      /* o IDM_LUTAR do main.c (conferido depois do #include) */
#define SIM_IDM_WAKANDA 125    /* o IDM_WAKANDA, idem */
#define SIM_IDM_MARTELO 126    /* o IDM_MARTELO, idem */
#define SIM_IDM_ARREMESSAR 122 /* o IDM_ARREMESSAR, idem */
static BOOL WINAPI f_PostMessageW(HWND h, UINT m, WPARAM w, LPARAM l) { (void)h; (void)m; (void)w; (void)l; return TRUE; }
static BOOL WINAPI f_Shell_NotifyIconW(DWORD m, PNOTIFYICONDATAW d) { (void)m; (void)d; return TRUE; }
static UINT_PTR WINAPI f_SetTimer(HWND h, UINT_PTR id, UINT ms, TIMERPROC fn) {
    (void)h; (void)fn;
    double due = S.now + ms;
    if (S.quant) due = ceil(due / 15.625) * 15.625;
    T[id & 15] = (TimerF){ 1, ms, due };
    return id;
}
static BOOL WINAPI f_KillTimer(HWND h, UINT_PTR id) { (void)h; T[id & 15].ativo = 0; return TRUE; }
static BOOL WINAPI f_GetLastInputInfo(PLASTINPUTINFO li) { li->dwTime = S.last_input; return TRUE; }
static BOOL WINAPI f_GetCursorPos(LPPOINT p) { *p = S.cursor; return TRUE; }
static DWORD WINAPI f_GetTickCount(void) { return (DWORD)S.now; }
static ULONGLONG WINAPI f_GetTickCount64(void) { return (ULONGLONG)S.now; }
static BOOL WINAPI f_EnumWindows(WNDENUMPROC cb, LPARAM l) { (void)cb; (void)l; return TRUE; } /* nenhuma janela de outro programa */
static BOOL WINAPI f_EnumThreadWindows(DWORD tid, WNDENUMPROC cb, LPARAM l) {
    (void)tid;
    for (int i = 1; i < MAXJ; i++)
        if (S.j[i].vivo && !cb(hw_de(i), l)) break;
    return TRUE;
}
static int WINAPI f_GetClassNameW(HWND h, LPWSTR b, int n) {
    int i = idx_de(h);
    if (i < 0 || n <= 0) return 0;
    lstrcpynW(b, S.j[i].cls, n);
    return lstrlenW(b);
}
static BOOL WINAPI f_EnumDisplayMonitors(HDC dc, LPCRECT r, MONITORENUMPROC cb, LPARAM l) {
    (void)dc; (void)r;
    for (int i = 0; i < S.nmon; i++) cb((HMONITOR)(uintptr_t)(i + 1), NULL, &S.mon[i], l);
    return TRUE;
}
static BOOL WINAPI f_GetMonitorInfoW(HMONITOR m, LPMONITORINFO mi) {
    int i = (int)(uintptr_t)m - 1;
    if (i < 0 || i >= S.nmon) return FALSE;
    mi->rcMonitor = S.mon[i];
    mi->rcWork = S.work[i];
    mi->dwFlags = i == 0 ? MONITORINFOF_PRIMARY : 0;
    return TRUE;
}
static HMONITOR WINAPI f_MonitorFromPoint(POINT p, DWORD f) {
    (void)f;
    for (int i = 0; i < S.nmon; i++)
        if (p.x >= S.mon[i].left && p.x < S.mon[i].right && p.y >= S.mon[i].top && p.y < S.mon[i].bottom) return (HMONITOR)(uintptr_t)(i + 1);
    return (HMONITOR)(uintptr_t)1;
}
static HANDLE WINAPI f_FindFirstFileW(LPCWSTR pat, LPWIN32_FIND_DATAW fd) { (void)pat; (void)fd; return INVALID_HANDLE_VALUE; } /* sem Claude */
/* dpi por monitor: o shcore falso devolve o S.dpi de cada um */
static HRESULT WINAPI f_GetDpiForMonitor(HMONITOR m, int tipo, UINT *x, UINT *y) {
    (void)tipo;
    int i = (int)(uintptr_t)m - 1;
    if (i < 0 || i >= S.nmon) return E_INVALIDARG;
    *x = *y = (UINT)S.dpi[i];
    return S_OK;
}
static HMODULE WINAPI f_LoadLibraryExW(LPCWSTR nome, HANDLE f, DWORD fl) {
    (void)f; (void)fl;
    return lstrcmpiW(nome, L"shcore.dll") == 0 ? (HMODULE)(uintptr_t)0x5C0 : NULL;
}
static FARPROC WINAPI f_GetProcAddress(HMODULE m, LPCSTR nome) {
    if (m != (HMODULE)(uintptr_t)0x5C0 || (uintptr_t)nome < 0x10000 || strcmp(nome, "GetDpiForMonitor")) return NULL;
    return (FARPROC)(void *)f_GetDpiForMonitor;
}
/* relógio dos raios: o mesmo tempo virtual, em microssegundos */
static BOOL WINAPI f_QueryPerformanceFrequency(LARGE_INTEGER *f) { f->QuadPart = 1000000; return TRUE; }
static BOOL WINAPI f_QueryPerformanceCounter(LARGE_INTEGER *c) { c->QuadPart = (LONGLONG)(S.now * 1000.0); return TRUE; }
static HRESULT WINAPI f_CoCreateInstance(REFCLSID c, LPUNKNOWN o, DWORD x, REFIID i, LPVOID *pp);

#define CreateWindowExW f_CreateWindowExW
#define DestroyWindow f_DestroyWindow
#define ShowWindow f_ShowWindow
#define IsWindowVisible f_IsWindowVisible
#define SetWindowPos f_SetWindowPos
#define GetWindowRect f_GetWindowRect
#define UpdateLayeredWindow f_UpdateLayeredWindow
#define GetWindowLongW f_GetWindowLongW
#define GetWindowTextLengthW f_GetWindowTextLengthW
#define IsIconic f_IsIconic
#define DwmGetWindowAttribute f_DwmGetWindowAttribute
#define GetDpiForWindow f_GetDpiForWindow
#define DefWindowProcW f_DefWindowProcW
#define SetCapture f_SetCapture
#define ReleaseCapture f_ReleaseCapture
#define SetForegroundWindow f_SetForegroundWindow
#define PostMessageW f_PostMessageW
#define Shell_NotifyIconW f_Shell_NotifyIconW
#define SetTimer f_SetTimer
#define KillTimer f_KillTimer
#define GetLastInputInfo f_GetLastInputInfo
#define GetCursorPos f_GetCursorPos
#define GetTickCount f_GetTickCount
#define GetTickCount64 f_GetTickCount64
#define EnumWindows f_EnumWindows
#define EnumThreadWindows f_EnumThreadWindows
#define GetClassNameW f_GetClassNameW
#define EnumDisplayMonitors f_EnumDisplayMonitors
#define GetMonitorInfoW f_GetMonitorInfoW
#define MonitorFromPoint f_MonitorFromPoint
#define FindFirstFileW f_FindFirstFileW
#define CoCreateInstance f_CoCreateInstance
#define LoadLibraryExW f_LoadLibraryExW
#define GetProcAddress f_GetProcAddress
#define QueryPerformanceFrequency f_QueryPerformanceFrequency
#define QueryPerformanceCounter f_QueryPerformanceCounter

/* a rede das câmeras não roda nos testes: só conta os pedidos */
static int g_cam_pedidos;
int f_cam_net_pedir(HWND h, UINT msg, int camera) { (void)h; (void)msg; (void)camera; g_cam_pedidos++; return 1; }
#define cam_net_pedir f_cam_net_pedir
static int g_ponte_pedidos;
int f_ponte_net_pedir(HWND h, UINT a, UINT b, int t) { (void)h; (void)a; (void)b; g_ponte_pedidos |= t; return 1; }
#define ponte_net_pedir f_ponte_net_pedir

#define RegOpenKeyExW(...) ERROR_FILE_NOT_FOUND

int f_outlook_net_pedir(HWND h, UINT m, int o, const char *i) { (void)h; (void)m; (void)o; (void)i; return 1; }
#define outlook_net_pedir f_outlook_net_pedir

static int g_clima_pedidos;
int f_clima_net_pedir(HWND h, UINT m, int t) { (void)h; (void)m; g_clima_pedidos |= t; return 1; }
#define clima_net_pedir f_clima_net_pedir

#define SHQueryUserNotificationState(q) (*(q) = QUNS_ACCEPTS_NOTIFICATIONS, S_OK)

#define WinMain pixel_pet_WinMain_original
#include "../src/main.c"
#undef WinMain
_Static_assert(SIM_IDM_LUTAR == IDM_LUTAR, "o id do Lutar agora mudou no main.c");
_Static_assert(SIM_IDM_WAKANDA == IDM_WAKANDA, "o id da Chegada em Wakanda mudou no main.c");
_Static_assert(SIM_IDM_MARTELO == IDM_MARTELO, "o id da Cena do martelo mudou no main.c");
_Static_assert(SIM_IDM_ARREMESSAR == IDM_ARREMESSAR, "o id da ação da digitação mudou no main.c");

/* ---------------- a janela dos raios: tempo, lugar e brilho ---------------- */

/* luminância relativa (WCAG) de um canal sRGB de 8 bits, numa tabela */
static float lin(int c) {
    static float tab[256];
    static int pronta;
    if (!pronta) {
        for (int i = 0; i < 256; i++) {
            float v = (float)i / 255.0f;
            tab[i] = v <= 0.03928f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
        }
        pronta = 1;
    }
    return tab[c & 255];
}

/* Cada vez que o desenho dos raios vai pra tela: guarda quando e onde. Medindo, compara a luminância de
   cada pixel com a do desenho anterior, com o fundo preto (o pior caso), como o WCAG 2.3.1 define "flash
   geral": conta os pixels que mudaram 10% ou mais da luminância máxima e, em qualquer janela de 352x256 px
   (11x8 células de 32 px, a área de referência numa tela comum), 25% ou mais dela mudando é uma troca
   grande de brilho. Também conta pixel de tinta (alpha entre 0 e 255) e os pixels brancos. novo = NULL: a
   janela sumiu (tudo volta pro fundo). */
static void trovao_comparar(const unsigned char *novo, int w, int h, double quando) {
    const int JW = 11, JH = 8, C = 32;
    int lw = w / C, lh = h / C;
    if (lw < JW || lh < JH) return;
    int *cel = calloc((size_t)lw * lh, sizeof *cel);
    for (int y = 0; y < lh * C; y++)
        for (int x = 0; x < lw * C; x++) {
            int a = S.lum_ant ? S.lum_ant[(size_t)y * w + x] : 0, b = novo ? novo[(size_t)y * w + x] : 0;
            cel[(y / C) * lw + x / C] += abs(a - b) >= 26; /* 10% de 255 */
        }
    double maior = 0;
    for (int y = 0; y + JH <= lh; y++)
        for (int x = 0; x + JW <= lw; x++) {
            int n = 0;
            for (int j = 0; j < JH; j++)
                for (int i = 0; i < JW; i++) n += cel[(y + j) * lw + x + i];
            double f = (double)n / (JW * JH * C * C);
            if (f > maior) maior = f;
        }
    free(cel);
    if (maior > S.trovao_delta_max) S.trovao_delta_max = maior;
    if (maior >= 0.25 && S.ngrande < MAXTROCAS) S.trovao_grande[S.ngrande++] = quando;
}

static void trovao_foi_pra_tela(const JanelaF *j, const unsigned *px, int sw) {
    if (S.trovao_updates < MAXTROCAS) S.trovao_t[S.trovao_updates] = S.now;
    if (!S.trovao_viva) S.trovao_criadas++;
    S.trovao_viva = 1;
    S.trovao_updates++;
    S.trovao_ret = (RECT){ j->x, j->y, j->x + j->w, j->y + j->h };
    if (!S.medir_brilho) return;
    int brancos = 0;
    unsigned char *m = malloc((size_t)j->w * j->h);
    for (int y = 0; y < j->h; y++)
        for (int x = 0; x < j->w; x++) {
            unsigned c = px[(size_t)y * sw + x], a = c >> 24;
            if (a && a < 255) S.trovao_tinta++;
            float l = 0.2126f * lin(c >> 16 & 255) + 0.7152f * lin(c >> 8 & 255) + 0.0722f * lin(c & 255);
            m[(size_t)y * j->w + x] = (unsigned char)(l * 255.0f + 0.5f); /* pré-multiplicado: alpha 0 é preto */
            brancos += a && (c & 0xFFFFFF) == 0xFFFFFF;
        }
    if (brancos > S.trovao_brancos_max) S.trovao_brancos_max = brancos;
    if (S.lum_ant && (S.lum_w != j->w || S.lum_h != j->h)) { free(S.lum_ant); S.lum_ant = NULL; }
    S.lum_w = j->w;
    S.lum_h = j->h;
    trovao_comparar(m, j->w, j->h, S.now);
    free(S.lum_ant);
    S.lum_ant = m;
}

/* a janela dos raios sumiu: do último desenho pro nada também é uma troca de brilho */
static void trovao_saiu(void) {
    if (!S.trovao_viva) return; /* criada e destruída sem ir pra tela */
    S.trovao_viva = 0;
    if (S.trovao_updates < MAXTROCAS) S.trovao_t[S.trovao_updates] = -1; /* marca o fim desta vez */
    S.trovao_updates++;
    if (S.medir_brilho && S.lum_ant) trovao_comparar(NULL, S.lum_w, S.lum_h, S.now);
    free(S.lum_ant);
    S.lum_ant = NULL;
}

/* A cena composta: todas as janelas visíveis (raios do céu, feixe, atores, o Domm), de baixo pra cima na
   ordem z, por cima do fundo preto, na área de trabalho inteira; a luminância de cada pixel comparada com a da
   composição anterior pelo mesmo critério do trovao_comparar (WCAG 2.3.1, janelas de 352x256 px). Conta também
   pixel branco puro nas janelas do feixe. */
static void cena_compor(void) {
    int L = S.work[0].left, T = S.work[0].top, R = S.work[0].right, B = S.work[0].bottom;
    for (int k = 1; k < S.nmon; k++) {
        if (S.work[k].left < L) L = S.work[k].left;
        if (S.work[k].top < T) T = S.work[k].top;
        if (S.work[k].right > R) R = S.work[k].right;
        if (S.work[k].bottom > B) B = S.work[k].bottom;
    }
    int w = R - L, h = B - T;
    if (w <= 0 || h <= 0) return;
    unsigned char *m = calloc((size_t)w * h, 1);
    int ordem[MAXJ], n = 0;
    for (int i = 1; i < MAXJ; i++)
        if (S.j[i].vivo && S.j[i].visivel && S.j[i].px) ordem[n++] = i;
    for (int a = 1; a < n; a++) /* de baixo pra cima */
        for (int b = a; b > 0 && S.j[ordem[b - 1]].z > S.j[ordem[b]].z; b--) { int t = ordem[b]; ordem[b] = ordem[b - 1]; ordem[b - 1] = t; }
    for (int o = 0; o < n; o++) {
        const JanelaF *j = &S.j[ordem[o]];
        int feixe = lstrcmpW(j->cls, L"pixel-pet-feixe") == 0;
        for (int y = 0; y < j->ph; y++) {
            int sy = j->y + y - T;
            if (sy < 0 || sy >= h) continue;
            for (int x = 0; x < j->pw; x++) {
                int sx = j->x + x - L;
                unsigned c = j->px[(size_t)y * j->pw + x];
                if (sx < 0 || sx >= w || !(c >> 24)) continue;
                float l = 0.2126f * lin(c >> 16 & 255) + 0.7152f * lin(c >> 8 & 255) + 0.0722f * lin(c & 255);
                m[(size_t)sy * w + sx] = (unsigned char)(l * 255.0f + 0.5f);
                if (feixe) { S.cena_feixe_px++; S.cena_brancos_feixe += (c & 0xFFFFFF) == 0xFFFFFF; }
            }
        }
    }
    if (S.cena_lum && (S.cena_w != w || S.cena_h != h)) { free(S.cena_lum); S.cena_lum = NULL; }
    const int JW = 11, JH = 8, C = 32;
    int lw = w / C, lh = h / C;
    if (lw >= JW && lh >= JH) {
        int *cel = calloc((size_t)lw * lh, sizeof *cel);
        for (int y = 0; y < lh * C; y++)
            for (int x = 0; x < lw * C; x++) {
                int a = S.cena_lum ? S.cena_lum[(size_t)y * w + x] : 0, b = m[(size_t)y * w + x];
                cel[(y / C) * lw + x / C] += abs(a - b) >= 26;
            }
        double maior = 0;
        for (int y = 0; y + JH <= lh; y++)
            for (int x = 0; x + JW <= lw; x++) {
                int k = 0;
                for (int jj = 0; jj < JH; jj++)
                    for (int ii = 0; ii < JW; ii++) k += cel[(y + jj) * lw + x + ii];
                double f = (double)k / (JW * JH * C * C);
                if (f > maior) maior = f;
            }
        free(cel);
        if (maior > S.cena_delta_max) S.cena_delta_max = maior;
        if (maior >= 0.25 && S.cena_ngrande < 1024) S.cena_grande[S.cena_ngrande++] = S.now;
    }
    free(S.cena_lum);
    S.cena_lum = m;
    S.cena_w = w;
    S.cena_h = h;
    S.cena_composicoes++;
}

/* medidor de áudio falso: o pico é S.peak (música tocando ou não) */
static HRESULT STDMETHODCALLTYPE fm_qi(void *t, REFIID r, void **o) { (void)t; (void)r; *o = NULL; return E_NOINTERFACE; }
static ULONG STDMETHODCALLTYPE fm_ref(void *t) { (void)t; return 1; }
static HRESULT STDMETHODCALLTYPE fm_pico(void *t, float *v) { (void)t; *v = S.peak; return S_OK; }
static const MedidorVtbl FM_VT = { fm_qi, fm_ref, fm_ref, fm_pico };
static Medidor FM = { &FM_VT };
static HRESULT WINAPI f_CoCreateInstance(REFCLSID c, LPUNKNOWN o, DWORD x, REFIID i, LPVOID *pp) {
    (void)c; (void)o; (void)x; (void)i; (void)pp;
    g_medidor = &FM; /* o pegar_medidor desiste, mas o medidor já ficou */
    return E_FAIL;
}

/* ---------------- o que estaria na tela, e as invariantes ---------------- */
static int conta_classe(const WCHAR *c) {
    int n = 0;
    for (int i = 1; i < MAXJ; i++) n += S.j[i].vivo && lstrcmpW(S.j[i].cls, c) == 0;
    return n;
}

static int alpha_em(const JanelaF *j, int x, int y) {
    if (!j->visivel || !j->px) return 0;
    x -= j->x;
    y -= j->y;
    if (x < 0 || y < 0 || x >= j->pw || y >= j->ph) return 0;
    return j->px[y * j->pw + x] >> 24;
}

/* pixels opacos da janela principal no corpo do Domm, e quantos a janela da luta (por cima) cobre */
static int domm_px(int *cobertos) {
    int i = idx_de(g_wnd), il = idx_de(g_wluta), n = 0, c = 0;
    if (i >= 0)
        for (int y = 0; y < g_pet.h; y++)
            for (int x = 0; x < g_pet.w; x++) {
                int sx = S.j[i].x + g_ml + x, sy = S.j[i].y + g_mt + y;
                if (!alpha_em(&S.j[i], sx, sy)) continue;
                n++;
                if (il >= 0 && alpha_em(&S.j[il], sx, sy)) c++;
            }
    if (cobertos) *cobertos = c;
    return n;
}

static struct {
    int violacoes, lutas, em_luta_antes, raios, raio_antes, wakandas, em_wk_antes, martelos, em_mt_antes;
    char primeira[300];
    double luta_desde, janela_sem_cena_desde, sem_domm_desde, max_luta, trovao_fora_desde, wk_desde, max_wk, wk_sem_cena_desde;
    double mt_desde, max_mt, mt_sem_cena_desde;
} M;

static void violou(const char *msg, double ms) {
    if (!M.violacoes) snprintf(M.primeira, sizeof M.primeira, "t=%.0f %s (%.0f ms) est=%d luta=%d t=%d", S.now, msg, ms, g_pet.est,
                               g_pet.luta.fase, g_pet.luta.t);
    M.violacoes++;
}

/* depois de cada volta do laço: cena que não acaba, janela da luta órfã ou sem cena (folga de 300 ms, o
   próximo quadro a destrói) e o Domm desenhado na principal sem a luta cobrindo metade dele */
static void checar(void) {
    int em_luta = pet_em_luta(&g_pet), nl = conta_classe(L"pixel-pet-luta");
    if (em_luta && !M.em_luta_antes) { M.lutas++; M.luta_desde = S.now; }
    M.em_luta_antes = em_luta;
    /* a luta só vem pelo Lutar agora: digitar nunca abre uma */
    if (em_luta && !g_pet.raio.manual) violou("luta sem o pedido do menu", 0);
    int raio = g_pet.est == E_ARREMESSO && g_pet.acao == ACAO_RAIO ? g_pet.raio.fase : -1;
    if (raio == RAIO_DISPARO && M.raio_antes != RAIO_DISPARO) M.raios++;
    M.raio_antes = raio;
    if (em_luta) {
        double d = S.now - M.luta_desde;
        if (d > M.max_luta) M.max_luta = d;
        if (d > LUTA_MAX_MS) violou("cena passou de LUTA_MAX_MS", d);
    }
    if (nl > 1 || (nl == 1) != (g_wluta != NULL)) violou("janela da luta orfa", 0);
    /* os raios do céu: uma janela só, a do main, e só na investida (o próximo quadro a destrói) */
    int nt = conta_classe(L"pixel-pet-trovao");
    if (nt > 1 || (nt == 1) != (g_wtrovao != NULL)) violou("janela dos raios orfa", 0);
    if (nt && !(pet_trovao_visivel(&g_pet) && g_ligado)) {
        if (M.trovao_fora_desde < 0) M.trovao_fora_desde = S.now;
        if (S.now - M.trovao_fora_desde > 300) violou("janela dos raios fora da investida", S.now - M.trovao_fora_desde);
    } else M.trovao_fora_desde = -1;
    if (nl && !pet_luta_visivel(&g_pet)) {
        if (M.janela_sem_cena_desde < 0) M.janela_sem_cena_desde = S.now;
        if (S.now - M.janela_sem_cena_desde > 300) violou("janela da luta sem cena", S.now - M.janela_sem_cena_desde);
    } else M.janela_sem_cena_desde = -1;
    /* Chegada em Wakanda: só pelo menu, dentro do limite; as janelas dos atores e do feixe são só as do main e
       só com a cena (folga de 300 ms); nunca junto com a luta */
    int em_wk = pet_em_wakanda(&g_pet), nw = conta_classe(L"pixel-pet-wakanda"), nf = conta_classe(L"pixel-pet-feixe");
    if (em_wk && !M.em_wk_antes) { M.wakandas++; M.wk_desde = S.now; }
    M.em_wk_antes = em_wk;
    if (em_wk && !g_pet.raio.manual) violou("wakanda sem o pedido do menu", 0);
    if (em_wk) {
        double d = S.now - M.wk_desde;
        if (d > M.max_wk) M.max_wk = d;
        if (d > WAKANDA_MAX_MS) violou("cena passou de WAKANDA_MAX_MS", d);
    }
    int conhecidas = 0;
    for (int a = 0; a < N_WKA; a++) conhecidas += g_wwk[a] != NULL;
    if (nw != conhecidas) violou("janela da wakanda orfa", 0);
    if (nf > 1 || (nf == 1) != (g_wfeixe != NULL)) violou("janela do feixe orfa", 0);
    if ((nw && !(g_ligado && pet_wakanda_visivel(&g_pet))) || (nf && !(g_ligado && pet_feixe_visivel(&g_pet)))) {
        if (M.wk_sem_cena_desde < 0) M.wk_sem_cena_desde = S.now;
        if (S.now - M.wk_sem_cena_desde > 300) violou("janela da wakanda sem cena", S.now - M.wk_sem_cena_desde);
    } else M.wk_sem_cena_desde = -1;
    if ((em_luta && em_wk) || (nl && (nw || nf))) violou("luta e wakanda juntas", 0);
    /* Cena do martelo: só pelo menu, dentro do limite; as janelas dos atores são só as do main e só com a cena
       (folga de 300 ms); nunca junto com a luta nem com a Wakanda (o feixe da saída dela é a janela do feixe) */
    int em_mt = pet_em_martelo(&g_pet), nm = conta_classe(L"pixel-pet-martelo");
    if (em_mt && !M.em_mt_antes) { M.martelos++; M.mt_desde = S.now; }
    M.em_mt_antes = em_mt;
    if (em_mt && !g_pet.raio.manual) violou("martelo sem o pedido do menu", 0);
    if (em_mt) {
        double d = S.now - M.mt_desde;
        if (d > M.max_mt) M.max_mt = d;
        if (d > MARTELO_MAX_MS) violou("cena passou de MARTELO_MAX_MS", d);
    }
    int conhecidas_mt = 0;
    for (int a = 0; a < N_MTA; a++) conhecidas_mt += g_wmt[a] != NULL;
    if (nm != conhecidas_mt) violou("janela do martelo orfa", 0);
    if (nm && !(g_ligado && pet_martelo_visivel(&g_pet))) {
        if (M.mt_sem_cena_desde < 0) M.mt_sem_cena_desde = S.now;
        if (S.now - M.mt_sem_cena_desde > 300) violou("janela do martelo sem cena", S.now - M.mt_sem_cena_desde);
    } else M.mt_sem_cena_desde = -1;
    if (em_mt + em_luta + em_wk > 1 || (nm && (nl || nw))) violou("martelo junto com outra cena", 0);
    if (S.medir_cena && S.cena_sujo) { S.cena_sujo = 0; cena_compor(); }
    int cob, dn = domm_px(&cob);
    if (g_ligado && (!dn || cob * 2 > dn)) {
        if (M.sem_domm_desde < 0) M.sem_domm_desde = S.now;
        if (S.now - M.sem_domm_desde > 300) violou("Domm sumido da janela principal", S.now - M.sem_domm_desde);
    } else M.sem_domm_desde = -1;
}

/* ---------------- entrada e tempo ---------------- */
enum { EV_TECLA, EV_MOVE, EV_LDOWN, EV_LUP, EV_SOM, EV_MENU };
typedef struct { double t; int tipo, x, y; } Evento;
#define MAXEV 4000
static Evento EV[MAXEV];
static int nev, iev;

static void agendar(double t, int tipo, int x, int y) {
    if (nev >= MAXEV) return;
    int k = nev++;
    while (k > iev && EV[k - 1].t > t) { EV[k] = EV[k - 1]; k--; }
    EV[k] = (Evento){ t, tipo, x, y };
}

/* quem recebe o clique: a de cima entre as visíveis, sem WS_EX_TRANSPARENT, com pixel opaco debaixo do cursor */
static HWND janela_no_cursor(void) {
    int melhor = -1;
    for (int i = 1; i < MAXJ; i++) {
        const JanelaF *j = &S.j[i];
        if (j->vivo && j->visivel && !(j->ex & WS_EX_TRANSPARENT) && alpha_em(j, S.cursor.x, S.cursor.y)
            && (melhor < 0 || j->z > S.j[melhor].z))
            melhor = i;
    }
    return melhor < 0 ? NULL : hw_de(melhor);
}

static int janela_item(int id) {
    for (int k = 0; k < g_cfg.n; k++) if (g_cfg.i[k].id == id) return k;
    return -1;
}
/* a janela tem abas: o item só existe com a aba dele aberta */
static void janela_aba(int a) {
    g_cfg.aba = a;
    cfg_montar();
}
static int janela_item_em(int aba, int id) {
    janela_aba(aba);
    return janela_item(id);
}
static UINT janela_estado(int id) {
    int k = janela_item(id);
    return k < 0 ? 0xFFFFFFFFu : g_cfg.i[k].off ? MF_GRAYED : 0;
}
/* abre a janela pela bandeja, anota o que ela mostra, clica em id (0 = nada) e fecha */
static void menu_da_janela(int id) {
    wndproc(g_wnd, WM_BANDEJA, 0, WM_RBUTTONUP);
    if (g_ligado && !g_extra) janela_aba(ABA_ACOES);
    S.menu_lutar = janela_estado(IDM_LUTAR);
    S.menu_wakanda = janela_estado(IDM_WAKANDA);
    S.menu_martelo = janela_estado(IDM_MARTELO);
    int r = janela_item_em(ABA_COMPORTAMENTO, IDM_ARREMESSAR), k = -1;
    lstrcpynW(S.menu_raio, r < 0 ? L"" : g_cfg.i[r].txt, 64);
    for (int a = 0; id && a < N_ABAS && k < 0; a++) if (janela_item_em(a, id) >= 0) k = janela_item(id);
    if (k >= 0) cfg_clicar(k);
    else if (id) executar_comando(id, S.cursor); /* o fuzz pede até o que a janela não mostra agora */
    if (g_cfg.wnd) DestroyWindow(g_cfg.wnd);
}

static void aplicar_evento(const Evento *e) {
    S.last_input = (DWORD)S.now;
    switch (e->tipo) {
    case EV_MOVE:
        S.cursor = (POINT){ e->x, e->y };
        if (S.capture) wndproc(S.capture, WM_MOUSEMOVE, 0, 0);
        break;
    case EV_LDOWN: {
        S.cursor = (POINT){ e->x, e->y };
        HWND h = janela_no_cursor();
        if (h) wndproc(h, WM_LBUTTONDOWN, MK_LBUTTON, 0);
        break;
    }
    case EV_LUP: {
        HWND h = S.capture ? S.capture : janela_no_cursor();
        if (h) wndproc(h, WM_LBUTTONUP, 0, 0);
        break;
    }
    case EV_SOM: S.peak = e->x ? 0.5f : 0.0f; break;
    case EV_MENU: menu_da_janela(e->x); break;
    }
}

/* uma volta do laço de mensagens do WinMain: depois das mensagens, a rede de segurança */
static void acordar(void) {
    S.acordou = S.now;
    if (!S.sem_vigia && vigiar_luta()) S.disparos++;
}

/* timers, eventos e o timeout de 1 s do MsgWait, em ordem de tempo, conferindo depois de cada volta */
static void rodar_ate(double t_fim) {
    for (;;) {
        int id = -1;
        double due = 1e300;
        for (int k = 1; k < 16; k++)
            if (T[k].ativo && T[k].due < due) { due = T[k].due; id = k; }
        double te = iev < nev ? EV[iev].t : 1e300, tt = S.acordou + 1000;
        if (due > t_fim && te > t_fim && tt > t_fim) { S.now = t_fim; return; }
        if (te <= due && te <= tt) {
            S.now = te;
            Evento e = EV[iev++];
            aplicar_evento(&e);
        } else if (due <= tt) {
            S.now = due;
            T[id].due = S.now + T[id].iv;
            if (S.quant) T[id].due = ceil(T[id].due / 15.625) * 15.625;
            wndproc(g_wnd, WM_TIMER, (WPARAM)id, 0);
        } else S.now = tt;
        acordar();
        checar();
    }
}

static WCHAR g_dir_teste[MAX_PATH];

/* a pasta é de cada execução (duas rodando juntas não apagam o log uma da outra) e sai no fim */
static void apagar_dir_teste(void) {
    static const WCHAR *const ARQS[] = { L"config.ini", L"luta-trava.log", L"lembretes.md", L"lembretes.ini" };
    WCHAR cam[MAX_PATH];
    for (int i = 0; i < NQ(ARQS); i++) {
        swprintf(cam, MAX_PATH, L"%ls\\%ls", g_dir_teste, ARQS[i]);
        DeleteFileW(cam);
    }
    RemoveDirectoryW(g_dir_teste);
}

/* zera o Windows falso e os globais do main.c que guardam estado entre uma montagem e outra */
static void zerar(void) {
    for (int i = 1; i < MAXJ; i++) free(S.j[i].px);
    free(S.lum_ant);
    free(S.cena_lum);
    memset(&S, 0, sizeof S);
    memset(T, 0, sizeof T);
    memset(&M, 0, sizeof M);
    M.janela_sem_cena_desde = M.sem_domm_desde = M.trovao_fora_desde = M.wk_sem_cena_desde = M.mt_sem_cena_desde = -1;
    nev = iev = 0;
    for (int k = 0; k < N_CAMERAS; k++) g_cams[k].wnd = NULL;
    g_cam_pedidos = 0;
    memset(g_fotos, 0, sizeof g_fotos);
    memset(&g_casa, 0, sizeof g_casa);
    memset(&g_ponte, 0, sizeof g_ponte);
    memset(&g_pd, 0, sizeof g_pd);
    g_ponte_pedidos = 0;
    g_wtrovao = NULL; /* as janelas falsas já sumiram: só a DIB, o DC e as grades */
    soltar_trovao();
    g_trovao_falhou = 0;
    soltar_luta();
    for (int a = 0; a < N_WKA; a++) g_wwk[a] = NULL;
    g_wfeixe = NULL;
    soltar_wakanda();
    g_feixe_falhou = 0;
    for (int a = 0; a < N_MTA; a++) g_wmt[a] = NULL;
    soltar_martelo();
    soltar_dib_raio();
    soltar_dib_cesta();
    g_wnd = g_wbola = g_wraio = g_wcesta = g_wluta = g_wtrovao = NULL;
    memset(g_wplat, 0, sizeof g_wplat);
    memset(g_wuplat, 0, sizeof g_wuplat);
    memset(g_wcaco, 0, sizeof g_wcaco);
    g_uplat = (PlatUsuario){ 0 };
    g_cacos = (Cacos){ 0 };
    g_digit = (DetectorDigitacao){ 0 };
    g_det = (DetectorMusica){ 0 };
    memset(&g_leitura, 0, sizeof g_leitura);
    memset(&g_mouse, 0, sizeof g_mouse);
    g_mouse.na_uplat = -1;
    g_digitando = g_musica_ativa = g_claude_ativo = g_dormiu_manual = g_rapido = g_fase_z = g_quadros = 0;
    g_audio_leituras = 0;
    g_medidor = NULL;
    g_luta_desde = g_vigia_luta = g_ultimo_rapido = 0;
    g_luta_sem_cena = 0;
    g_wk_desde = 0;
    g_wk_sem_cena = 0;
    g_mt_desde = 0;
    g_mt_sem_cena = 0;
    g_ligado = 1;
}

static void montar(unsigned semente, int x, int musica, int bola, int quant) {
    zerar();
    if (!g_dir_teste[0]) {
        WCHAR tmp[MAX_PATH];
        GetTempPathW(MAX_PATH, tmp);
        swprintf(g_dir_teste, MAX_PATH, L"%lspixel-pet-teste-luta-%lu", tmp, (unsigned long)GetCurrentProcessId());
        CreateDirectoryW(g_dir_teste, NULL);
        atexit(apagar_dir_teste);
    }
    lstrcpyW(g_dir_cfg, g_dir_teste);
    swprintf(g_ini, MAX_PATH, L"%ls\\config.ini", g_dir_teste);
    swprintf(g_dir_ativo, MAX_PATH, L"%ls\\ativo", g_dir_teste);
    WCHAR log[MAX_PATH];
    swprintf(log, MAX_PATH, L"%ls\\luta-trava.log", g_dir_teste);
    DeleteFileW(log);
    S.quant = quant;
    S.now = S.acordou = 100000; /* GetTickCount longe de zero */
    S.last_input = (DWORD)S.now - 5000;
    S.cursor = (POINT){ 600, 400 };
    if (CFG.n) { /* monitores pedidos pelo teste */
        S.nmon = CFG.n;
        for (int i = 0; i < CFG.n; i++) { S.mon[i] = CFG.mon[i]; S.work[i] = CFG.work[i]; S.dpi[i] = CFG.dpi[i]; }
    } else { /* os do relato: dois Full HD lado a lado, 96 dpi, barra embaixo */
        S.nmon = 2;
        S.mon[0] = (RECT){ 0, 0, 1920, 1080 };
        S.work[0] = (RECT){ 0, 0, 1920, 1032 };
        S.mon[1] = (RECT){ 1920, 0, 3840, 1080 };
        S.work[1] = (RECT){ 1920, 0, 3840, 1032 };
        S.dpi[0] = S.dpi[1] = 96;
    }
    S.peak = musica ? 0.5f : 0.0f;
    atualizar_telas();
    g_semente = semente | 1;
    g_fila = (Fila){ 0 };
    g_bicho = BICHO_DOMM; /* o Dr. Domm */
    g_tamanho = 4;
    g_reagir_musica = g_reagir_claude = 1;
    g_usar_bola = bola;
    g_usar_plat = g_usar_arremesso = g_dormir_sozinho = 1;
    g_usar_andar = g_usar_escalar = g_usar_dancar = 1;
    g_wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, L"pixel-pet", L"Pixel Pet", WS_POPUP, 0, 0,
                            1, 1, NULL, NULL, NULL, NULL);
    pet_init(&g_pet, SPR_W, SPR_H, 0, 0);
    g_pet.chao_em = chao_em;
    pet_set_acao(&g_pet, BICHOS[g_bicho].acao);
    pet_set_subida(&g_pet, BICHOS[g_bicho].subida);
    aplicar_acoes();
    criar_superficie();
    atualizar_janelas();
    g_pet.x = (float)x;
    int k = 0; /* em pé no chão do monitor onde está x */
    for (int i = 0; i < S.nmon; i++)
        if (x >= S.work[i].left && x < S.work[i].right) { k = i; break; }
    g_pet.y = (float)(S.work[k].bottom - g_pet.h);
    g_pet.est = E_PARADO;
    g_apareceu = 1;
    render();
    ShowWindow(g_wnd, SW_SHOWNOACTIVATE);
    acordar_tudo();
}

static POINT centro_domm(void) { return (POINT){ (LONG)g_pet.x + g_pet.w / 2, (LONG)g_pet.y + g_pet.h / 2 }; }

static void agendar_acao(double t, int a) {
    POINT c = centro_domm();
    switch (a) {
    case SIM_CLIQUE: agendar(t, EV_LDOWN, c.x, c.y); agendar(t + 90, EV_LUP, 0, 0); break;
    case SIM_ARRASTO:
        agendar(t, EV_LDOWN, c.x, c.y);
        for (int k = 1; k <= 10; k++) agendar(t + k * 16, EV_MOVE, c.x + k * 12, c.y - k * 8);
        agendar(t + 200, EV_LUP, 0, 0);
        break;
    case SIM_MOUSE_AMPLO: /* de um monitor ao outro, bem mais que 60 px por passo */
        for (int k = 0; k < 20; k++) agendar(t + k * 50, EV_MOVE, 300 + (k * 137) % 3000, 200 + (k * 71) % 700);
        break;
    case SIM_DORMIR: agendar(t, EV_MENU, IDM_DORMIR, 0); break;
    }
}

/* ---------------- fuzz ---------------- */
static unsigned fz;
static unsigned frnd(void) { fz ^= fz << 13; fz ^= fz >> 17; fz ^= fz << 5; return fz; }
static int faixa(int a, int b) { return a + (int)(frnd() % (unsigned)(b - a + 1)); }
static const int MENUS[] = { IDM_DORMIR, IDM_TAM_P, IDM_TAM_M, IDM_TAM_G, IDM_ARREMESSAR, IDM_PLAT, IDM_ANDAR, IDM_MUSICA, IDM_CHAMAR, IDM_LIGAR,
                             IDM_LUTAR, IDM_LUTAR, IDM_LUTAR };
/* o fuzz da Wakanda: o mesmo, com o item dela no lugar do Lutar agora (e um Lutar agora, pra conferir que as
   duas nunca acontecem juntas) */
static const int MENUS_WK[] = { IDM_DORMIR, IDM_TAM_P, IDM_TAM_M, IDM_TAM_G, IDM_ARREMESSAR, IDM_PLAT, IDM_ANDAR, IDM_MUSICA, IDM_CHAMAR,
                                IDM_LIGAR, IDM_WAKANDA, IDM_WAKANDA, IDM_LUTAR };
/* o da Cena do martelo: o item dela, mais um de cada outra cena (nunca juntas) */
static const int MENUS_MT[] = { IDM_DORMIR, IDM_TAM_P, IDM_TAM_M, IDM_TAM_G, IDM_ARREMESSAR, IDM_PLAT, IDM_ANDAR, IDM_MUSICA, IDM_CHAMAR,
                                IDM_LIGAR, IDM_MARTELO, IDM_MARTELO, IDM_WAKANDA, IDM_LUTAR };
static const int *g_menus = MENUS;
static int g_nmenus = (int)(sizeof MENUS / sizeof *MENUS), g_cena_fuzz = IDM_LUTAR;

static void evento_aleatorio(double t) {
    POINT c = centro_domm();
    int r = faixa(0, 99);
    if (r < 35) { int n = faixa(2, 40); for (int k = 0; k < n; k++) agendar(t + k * 250, EV_TECLA, 0, 0); }
    else if (r < 50) {
        int n = faixa(2, 30), x = faixa(0, 3800), y = faixa(0, 1000);
        for (int k = 0; k < n; k++) { x += faixa(-200, 200); y += faixa(-120, 120); agendar(t + k * 40, EV_MOVE, x, y); }
    } else if (r < 68) { agendar(t, EV_LDOWN, c.x + faixa(-10, 10), c.y + faixa(-10, 10)); agendar(t + faixa(40, 250), EV_LUP, 0, 0); }
    else if (r < 78) {
        int n = faixa(2, 15), dx = faixa(-30, 30), dy = faixa(-30, 10);
        agendar(t, EV_LDOWN, c.x, c.y);
        for (int k = 1; k <= n; k++) agendar(t + k * 16, EV_MOVE, c.x + k * dx, c.y + k * dy);
        agendar(t + n * 16 + faixa(0, 200), EV_LUP, 0, 0);
    } else if (r < 85) agendar(t, EV_MENU, g_menus[faixa(0, g_nmenus - 1)], 0);
    else if (r < 93) agendar(t, EV_SOM, faixa(0, 1), 0);
    else if (r < 97) agendar(t, EV_MENU, g_cena_fuzz, 0); /* a cena só vem pelo menu */
    else { int n = faixa(4, 12); for (int k = 0; k < n; k++) agendar(t + k * 250, EV_TECLA, 0, 0); }
}

/* ---------------- a interface dos testes ---------------- */
void sim_montar(unsigned semente, int x, int musica, int quant) { montar(semente, x, musica, 0, quant); }

void sim_rodar(double ms) { rodar_ate(S.now + ms); }

int sim_rodar_ate_janela_luta(double lim) {
    double fim = S.now + lim;
    while (!conta_classe(L"pixel-pet-luta") && S.now < fim) rodar_ate(S.now + 5);
    return conta_classe(L"pixel-pet-luta") > 0;
}

int sim_rodar_ate_fase(int fase, double lim) {
    double fim = S.now + lim;
#define NA_FASE (pet_em_luta(&g_pet) && g_pet.luta.fase == fase && g_pet.luta.t >= 1)
    while (!NA_FASE && S.now < fim) rodar_ate(S.now + 5);
    return NA_FASE;
#undef NA_FASE
}

void sim_digitar(double ms) {
    for (double t = S.now; t < S.now + ms; t += 250) agendar(t, EV_TECLA, 0, 0);
}

void sim_parar_digitacao(double depois) {
    int k = iev;
    for (int i = iev; i < nev; i++)
        if (EV[i].tipo != EV_TECLA || EV[i].t <= S.now + depois) EV[k++] = EV[i];
    nev = k;
}

void sim_acao(int a) { agendar_acao(S.now + 1, a); }

/* pega o Domm pelo meio em agora + 1 ms, anda n passos de (dx, dy) a cada 16 ms e solta parado_ms depois do
   último (mais de 60 ms parado: sem impulso) */
void sim_arrastar(int dx, int dy, int n, double parado_ms) {
    POINT c = centro_domm();
    double t = S.now + 1;
    agendar(t, EV_LDOWN, c.x, c.y);
    for (int k = 1; k <= n; k++) agendar(t + k * 16, EV_MOVE, c.x + k * dx, c.y + k * dy);
    agendar(t + n * 16 + parado_ms, EV_LUP, 0, 0);
}

void sim_falha(int f) {
    int i = idx_de(g_wnd);
    switch (f) {
    case SIM_F_TIMERS: memset(T, 0, sizeof T); break; /* o g_rapido continua marcado, como se o timer tivesse sumido */
    case SIM_F_APAGAR_DOMM: if (i >= 0 && S.j[i].px) memset(S.j[i].px, 0, (size_t)S.j[i].pw * S.j[i].ph * 4); break;
    case SIM_F_ESCONDER: if (i >= 0) S.j[i].visivel = 0; break;
    case SIM_F_TROVAO_SOLTO:
    case SIM_F_TROVAO_SEM_CENA: { /* uma janela da classe dos raios, do tamanho da área de trabalho */
        HWND h = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, L"pixel-pet-trovao",
                                 L"", WS_POPUP, 0, 0, 3840, 1032, NULL, NULL, NULL, NULL);
        int j = idx_de(h);
        if (j >= 0) S.j[j].visivel = 1;
        if (f == SIM_F_TROVAO_SEM_CENA) g_wtrovao = h;
        break;
    }
    case SIM_F_WAKANDA_SOLTA:
    case SIM_F_FEIXE_SOLTO:
    case SIM_F_WAKANDA_SEM_CENA: { /* um ator (ou o feixe) "parado" que ninguém atualiza: um retângulo opaco */
        HWND h = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                                 f == SIM_F_FEIXE_SOLTO ? L"pixel-pet-feixe" : L"pixel-pet-wakanda", L"", WS_POPUP,
                                 (int)g_pet.x + 3 * g_pet.w, (int)g_pet.y, g_pet.w, g_pet.h, NULL, NULL, NULL, NULL);
        int j = idx_de(h);
        if (j >= 0) {
            S.j[j].visivel = 1;
            S.j[j].pw = S.j[j].w;
            S.j[j].ph = S.j[j].h;
            S.j[j].px = malloc((size_t)S.j[j].pw * S.j[j].ph * 4);
            for (int k = 0; k < S.j[j].pw * S.j[j].ph; k++) S.j[j].px[k] = 0xFF8B5A2Bu;
        }
        if (f == SIM_F_WAKANDA_SEM_CENA) g_wwk[WKA_GRUT] = h;
        break;
    }
    case SIM_F_MARTELO_SOLTA:
    case SIM_F_MARTELO_SEM_CENA: { /* o Tanus "parado" que ninguém atualiza: um retângulo opaco */
        HWND h = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, L"pixel-pet-martelo",
                                 L"", WS_POPUP, (int)g_pet.x + 4 * g_pet.w, (int)g_pet.y - g_pet.h / 2, g_pet.w * 3 / 2, g_pet.h * 3 / 2,
                                 NULL, NULL, NULL, NULL);
        int j = idx_de(h);
        if (j >= 0) {
            S.j[j].visivel = 1;
            S.j[j].pw = S.j[j].w;
            S.j[j].ph = S.j[j].h;
            S.j[j].px = malloc((size_t)S.j[j].pw * S.j[j].ph * 4);
            for (int k = 0; k < S.j[j].pw * S.j[j].ph; k++) S.j[j].px[k] = 0xFF5A2E8Bu;
        }
        if (f == SIM_F_MARTELO_SEM_CENA) g_wmt[MTA_TANUS] = h;
        break;
    }
    case SIM_F_JANELA_SOLTA:
    case SIM_F_LUTA_SEM_CENA: {
        HWND h = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, L"pixel-pet-luta",
                                 L"", WS_POPUP, (int)g_pet.x - g_pet.w, (int)g_pet.y - 40, g_pet.w, g_pet.h, NULL, NULL, NULL, NULL);
        int j = idx_de(h);
        if (j >= 0) { /* o Tór "parado" que ninguém atualiza: um retângulo opaco */
            S.j[j].visivel = 1;
            S.j[j].pw = S.j[j].w;
            S.j[j].ph = S.j[j].h;
            S.j[j].px = malloc((size_t)S.j[j].pw * S.j[j].ph * 4);
            for (int k = 0; k < S.j[j].pw * S.j[j].ph; k++) S.j[j].px[k] = 0xFF4060A0u;
        }
        if (f == SIM_F_LUTA_SEM_CENA) g_wluta = h;
        break;
    }
    }
}

void sim_sem_vigia(int sem) { S.sem_vigia = sem; }
double sim_agora(void) { return S.now; }
int sim_em_luta(void) { return pet_em_luta(&g_pet); }
int sim_janelas_luta(void) { return conta_classe(L"pixel-pet-luta"); }
int sim_domm_desenhado(void) { return f_IsWindowVisible(g_wnd) && domm_px(NULL) > 0; }
int sim_timers_vivos(void) { return T[ID_LENTO].ativo && (T[ID_RAPIDO].ativo || !precisa_timer()); }
int sim_violacoes(void) { return M.violacoes; }
const char *sim_primeira(void) { return M.primeira; }
double sim_max_luta(void) { return M.max_luta; }
int sim_lutas(void) { return M.lutas; }
int sim_disparos(void) { return S.disparos; }

void sim_config_telas(int n, const int (*work)[4], const int *dpi) {
    CFG.n = n;
    for (int i = 0; i < n && i < MAXMON; i++) {
        CFG.work[i] = (RECT){ work[i][0], work[i][1], work[i][2], work[i][3] };
        CFG.mon[i] = CFG.work[i];
        CFG.mon[i].bottom += 48; /* a barra embaixo da área de trabalho */
        CFG.dpi[i] = dpi ? dpi[i] : 96;
    }
}

int sim_janelas_trovao(void) { return conta_classe(L"pixel-pet-trovao"); }
int sim_trovao_ret(int r[4]) {
    r[0] = S.trovao_ret.left; r[1] = S.trovao_ret.top; r[2] = S.trovao_ret.right; r[3] = S.trovao_ret.bottom;
    return S.trovao_updates;
}
void sim_medir_brilho(int sim) { S.medir_brilho = sim; }

/* os desenhos dos raios desde o sim_montar: quantos, de quantas janelas, o menor e o maior intervalo entre
   dois seguidos da mesma janela, as trocas grandes de brilho (no máximo num segundo e no total), a maior
   mudança de luminância numa janela de 352x256, pixels de tinta e o maior número de pixels brancos */
void sim_trovao_medidas(SimTrovao *m) {
    *m = (SimTrovao){ .desenhos = 0, .janelas = S.trovao_criadas, .menor_ms = 1e9, .maior_ms = 0 };
    int n = S.trovao_updates < MAXTROCAS ? S.trovao_updates : MAXTROCAS;
    for (int i = 0; i < n; i++) {
        if (S.trovao_t[i] < 0) continue;
        m->desenhos++;
        if (i > 0 && S.trovao_t[i - 1] >= 0) {
            double d = S.trovao_t[i] - S.trovao_t[i - 1];
            if (d < m->menor_ms) m->menor_ms = d;
            if (d > m->maior_ms) m->maior_ms = d;
        }
    }
    for (int i = 0; i < S.ngrande; i++) {
        int k = 0;
        for (int j = i; j < S.ngrande && S.trovao_grande[j] - S.trovao_grande[i] < 1000; j++) k++;
        if (k > m->grandes_por_s) m->grandes_por_s = k;
    }
    m->grandes = S.ngrande;
    m->delta_max = S.trovao_delta_max;
    m->tinta = S.trovao_tinta;
    m->brancos_max = S.trovao_brancos_max;
}

void sim_recursos(int *gdi, int *user, int *janelas) {
    *gdi = (int)GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    *user = (int)GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
    int n = 0;
    for (int i = 1; i < MAXJ; i++) n += S.j[i].vivo;
    *janelas = n;
}

void sim_comando(int id) { wndproc(g_wnd, WM_COMMAND, (WPARAM)id, 0); acordar(); checar(); }

int sim_menu_lutar(void) {
    menu_da_janela(0);
    return S.menu_lutar == 0xFFFFFFFFu ? -1 : (S.menu_lutar & MF_GRAYED) ? 1 : 0;
}

void sim_menu(int id) { menu_da_janela(id); acordar(); checar(); }
int sim_id_lutar(void) { return IDM_LUTAR; }
int sim_id_arremessar(void) { return IDM_ARREMESSAR; }
int sim_id_dormir(void) { return IDM_DORMIR; }
int sim_id_ligar(void) { return IDM_LIGAR; }
/* WM_DISPLAYCHANGE, com os mesmos monitores */
void sim_mudar_telas(void) { wndproc(g_wnd, WM_DISPLAYCHANGE, 0, 0); acordar(); checar(); }
void sim_bicho(int b) { trocar_bicho(b); }
int sim_fase_luta(void) { return pet_em_luta(&g_pet) ? g_pet.luta.fase : -1; }
int sim_travessia(void) { return g_pet.luta.travessia; }
int sim_estado(void) { return g_pet.est; }
int sim_fase_voo(void) { return g_pet.est == E_VOANDO ? g_pet.voo.fase : -1; }
void sim_pos_domm(float *x, float *y, int *h) { *x = g_pet.x; *y = g_pet.y; *h = g_pet.h; }
int sim_raios(void) { return M.raios; }
/* abre o menu: 1 se o item da ação da digitação diz "Raio ao digitar" */
int sim_rotulo_disparar_raio(void) {
    menu_da_janela(0);
    return lstrcmpW(S.menu_raio, L"Raio ao digitar") == 0;
}
int sim_raio_visivel(void) { return pet_raio_visivel(&g_pet); }
void sim_tor(int r[4]) { Ret t = luta_tor(&g_pet); r[0] = t.l; r[1] = t.t; r[2] = t.r; r[3] = t.b; }
int sim_janela_luta_ret(int r[4]) {
    int i = idx_de(g_wluta);
    if (i < 0 || !S.j[i].visivel) return 0;
    r[0] = S.j[i].x; r[1] = S.j[i].y; r[2] = S.j[i].x + S.j[i].w; r[3] = S.j[i].y + S.j[i].h;
    return 1;
}
/* algum pixel opaco da janela da luta fora da união das áreas de trabalho dos monitores */
int sim_luta_fora_das_telas(void) {
    int i = idx_de(g_wluta);
    if (i < 0 || !S.j[i].visivel || !S.j[i].px) return 0;
    const JanelaF *j = &S.j[i];
    for (int y = 0; y < j->ph; y++)
        for (int x = 0; x < j->pw; x++) {
            if (!(j->px[y * j->pw + x] >> 24)) continue;
            int dentro = 0;
            for (int k = 0; k < S.nmon && !dentro; k++)
                dentro = j->x + x >= S.work[k].left && j->x + x < S.work[k].right && j->y + y >= S.work[k].top && j->y + y < S.work[k].bottom;
            if (!dentro) return 1;
        }
    return 0;
}
/* a janela dos raios abaixo da principal na ordem z (os raios caem atrás do Domm) */
int sim_trovao_abaixo_do_domm(void) {
    int t = idx_de(g_wtrovao), d = idx_de(g_wnd);
    return t >= 0 && d >= 0 && S.j[t].z < S.j[d].z;
}
int sim_trovao_estilo(void) {
    int t = idx_de(g_wtrovao);
    return t >= 0 ? (int)S.j[t].ex : 0;
}
/* clique passa, sem foco, fora da barra e do Alt+Tab, no topo */
int sim_trovao_estilo_ok(void) {
    DWORD ex = (DWORD)sim_trovao_estilo(), quer = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
    return (ex & quer) == quer && !(ex & WS_EX_APPWINDOW);
}

int sim_log_linhas(const char *trecho) {
    WCHAR cam[MAX_PATH];
    swprintf(cam, MAX_PATH, L"%ls\\luta-trava.log", g_dir_teste);
    FILE *f = _wfopen(cam, L"rb");
    if (!f) return 0;
    char linha[600];
    int n = 0;
    while (fgets(linha, sizeof linha, f)) n += strstr(linha, trecho) != NULL;
    fclose(f);
    return n;
}

void sim_fuzz(unsigned semente, double ms) {
    g_menus = MENUS;
    g_nmenus = (int)(sizeof MENUS / sizeof *MENUS);
    g_cena_fuzz = IDM_LUTAR;
    fz = semente * 2654435761u | 1;
    unsigned s = frnd();
    int x = faixa(0, 3) ? faixa(1930, 3740) : faixa(10, 1830), musica = faixa(0, 1), bola = faixa(0, 4) == 0, quant = faixa(0, 1);
    montar(s, x, musica, bola, quant);
    /* começa pelo relato: a luta pedida no menu, com até 8 s de digitação por cima, até a janela dela */
    sim_rodar(faixa(500, 3000));
    sim_comando(IDM_LUTAR);
    sim_digitar(faixa(0, 8000));
    sim_rodar_ate_janela_luta(8000);
    double t = S.now, fim = S.now + ms;
    while (t < fim) {
        t += faixa(100, 6000);
        evento_aleatorio(t);
    }
    rodar_ate(fim + 30000); /* e 30 s sem ninguém mexer */
}

/* ---------------- Chegada em Wakanda ---------------- */
int sim_id_wakanda(void) { return IDM_WAKANDA; }
int sim_menu_wakanda(void) {
    menu_da_janela(0);
    return S.menu_wakanda == 0xFFFFFFFFu ? -1 : (S.menu_wakanda & MF_GRAYED) ? 1 : 0;
}
int sim_em_wakanda(void) { return pet_em_wakanda(&g_pet); }
int sim_fase_wakanda(void) { return pet_em_wakanda(&g_pet) ? g_pet.wk.fase : -1; }
int sim_wakanda_travessia(void) { return g_pet.wk.travessia; }
int sim_rodar_ate_fase_wakanda(int fase, double lim) {
    double fim = S.now + lim;
#define NA_FASE (pet_em_wakanda(&g_pet) && g_pet.wk.fase == fase && g_pet.wk.t >= 1)
    while (!NA_FASE && S.now < fim) rodar_ate(S.now + 5);
    return NA_FASE;
#undef NA_FASE
}
int sim_rodar_ate_janela_wakanda(double lim) {
    double fim = S.now + lim;
    while (!conta_classe(L"pixel-pet-feixe") && !conta_classe(L"pixel-pet-wakanda") && S.now < fim) rodar_ate(S.now + 5);
    return conta_classe(L"pixel-pet-feixe") + conta_classe(L"pixel-pet-wakanda") > 0;
}
int sim_wakandas(void) { return M.wakandas; }
double sim_max_wakanda(void) { return M.max_wk; }
int sim_janelas_wakanda(void) { return conta_classe(L"pixel-pet-wakanda"); }
int sim_janelas_feixe(void) { return conta_classe(L"pixel-pet-feixe"); }
int sim_atores_visiveis(void) {
    int n = 0;
    for (int a = 0; a < N_WKA; a++) n += f_IsWindowVisible(g_wwk[a]) != 0;
    return n;
}
int sim_feixe_ret(int r[4]) {
    int i = idx_de(g_wfeixe);
    if (i < 0 || !S.j[i].visivel) return 0;
    r[0] = S.j[i].x; r[1] = S.j[i].y; r[2] = S.j[i].x + S.j[i].w; r[3] = S.j[i].y + S.j[i].h;
    return 1;
}
int sim_ator_ret(int a, int r[4]) {
    int i = a >= 0 && a < N_WKA ? idx_de(g_wwk[a]) : -1;
    if (i < 0 || !S.j[i].visivel) return 0;
    r[0] = S.j[i].x; r[1] = S.j[i].y; r[2] = S.j[i].x + S.j[i].w; r[3] = S.j[i].y + S.j[i].h;
    return 1;
}
/* algum pixel opaco dos atores ou do feixe fora da união das áreas de trabalho */
int sim_wakanda_fora_das_telas(void) {
    for (int i = 1; i < MAXJ; i++) {
        const JanelaF *j = &S.j[i];
        if (!j->vivo || !j->visivel || !j->px) continue;
        if (lstrcmpW(j->cls, L"pixel-pet-wakanda") && lstrcmpW(j->cls, L"pixel-pet-feixe")) continue;
        for (int y = 0; y < j->ph; y++)
            for (int x = 0; x < j->pw; x++) {
                if (!(j->px[y * j->pw + x] >> 24)) continue;
                int dentro = 0;
                for (int k = 0; k < S.nmon && !dentro; k++)
                    dentro = j->x + x >= S.work[k].left && j->x + x < S.work[k].right && j->y + y >= S.work[k].top && j->y + y < S.work[k].bottom;
                if (!dentro) return 1;
            }
    }
    return 0;
}
/* as janelas da cena (atores e feixe): clique passa, sem foco, fora da barra e do Alt+Tab, no topo; quantas */
int sim_wakanda_estilo_ok(int *n) {
    DWORD quer = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
    int ok = 1, k = 0;
    for (int i = 1; i < MAXJ; i++) {
        const JanelaF *j = &S.j[i];
        if (!j->vivo || (lstrcmpW(j->cls, L"pixel-pet-wakanda") && lstrcmpW(j->cls, L"pixel-pet-feixe"))) continue;
        k++;
        ok &= (j->ex & quer) == quer && !(j->ex & WS_EX_APPWINDOW);
    }
    if (n) *n = k;
    return ok;
}
/* os atores acima do feixe na ordem z (eles sobem dentro dele) */
int sim_atores_acima_do_feixe(void) {
    int f = idx_de(g_wfeixe), ok = f >= 0;
    for (int a = 0; a < N_WKA && ok; a++) {
        int i = idx_de(g_wwk[a]);
        if (i >= 0 && S.j[i].visivel) ok = S.j[i].z > S.j[f].z;
    }
    return ok;
}
int sim_domm_capa(void) { return wakanda_quadro_domm(&g_pet) >= 0; }

void sim_medir_cena(int sim) {
    S.medir_cena = sim;
    S.cena_sujo = 1;
}
void sim_cena_medidas(SimTrovao *m) {
    *m = (SimTrovao){ .desenhos = S.cena_composicoes, .grandes = S.cena_ngrande, .delta_max = S.cena_delta_max,
                      .brancos_max = S.cena_brancos_feixe, .tinta = S.cena_feixe_px };
    for (int i = 0; i < S.cena_ngrande; i++) {
        int k = 0;
        for (int j = i; j < S.cena_ngrande && S.cena_grande[j] - S.cena_grande[i] < 1000; j++) k++;
        if (k > m->grandes_por_s) m->grandes_por_s = k;
    }
}

void sim_fuzz_wakanda(unsigned semente, double ms) {
    g_menus = MENUS_WK;
    g_nmenus = (int)(sizeof MENUS_WK / sizeof *MENUS_WK);
    g_cena_fuzz = IDM_WAKANDA;
    fz = semente * 2246822519u | 1;
    unsigned s = frnd();
    int x = faixa(0, 3) ? faixa(1930, 3740) : faixa(10, 1830), musica = faixa(0, 1), bola = faixa(0, 4) == 0, quant = faixa(0, 1);
    montar(s, x, musica, bola, quant);
    /* começa com a cena pedida no menu, com até 8 s de digitação por cima */
    sim_rodar(faixa(500, 3000));
    sim_comando(IDM_WAKANDA);
    sim_digitar(faixa(0, 8000));
    sim_rodar_ate_janela_wakanda(8000);
    double t = S.now, fim = S.now + ms;
    while (t < fim) {
        t += faixa(100, 6000);
        evento_aleatorio(t);
    }
    rodar_ate(fim + 30000); /* e 30 s sem ninguém mexer */
    g_menus = MENUS;
    g_nmenus = (int)(sizeof MENUS / sizeof *MENUS);
    g_cena_fuzz = IDM_LUTAR;
}

/* ---------------- Cena do martelo ---------------- */
int sim_id_martelo(void) { return IDM_MARTELO; }
int sim_menu_martelo(void) {
    menu_da_janela(0);
    return S.menu_martelo == 0xFFFFFFFFu ? -1 : (S.menu_martelo & MF_GRAYED) ? 1 : 0;
}
int sim_em_martelo(void) { return pet_em_martelo(&g_pet); }
int sim_fase_martelo(void) { return pet_em_martelo(&g_pet) ? g_pet.mt.fase : -1; }
int sim_martelo_travessia(void) { return g_pet.mt.travessia; }
int sim_martelo_lado(void) { return g_pet.mt.lado; }
int sim_rodar_ate_fase_martelo(int fase, double lim) {
    double fim = S.now + lim;
#define NA_FASE (pet_em_martelo(&g_pet) && g_pet.mt.fase == fase && g_pet.mt.t >= 1)
    while (!NA_FASE && S.now < fim) rodar_ate(S.now + 5);
    return NA_FASE;
#undef NA_FASE
}
int sim_martelos(void) { return M.martelos; }
double sim_max_martelo(void) { return M.max_mt; }
int sim_janelas_martelo(void) { return conta_classe(L"pixel-pet-martelo"); }
int sim_martelo_visiveis(void) {
    int n = 0;
    for (int a = 0; a < N_MTA; a++) n += f_IsWindowVisible(g_wmt[a]) != 0;
    return n;
}
int sim_martelo_ret(int a, int r[4]) {
    int i = a >= 0 && a < N_MTA ? idx_de(g_wmt[a]) : -1;
    if (i < 0 || !S.j[i].visivel) return 0;
    r[0] = S.j[i].x; r[1] = S.j[i].y; r[2] = S.j[i].x + S.j[i].w; r[3] = S.j[i].y + S.j[i].h;
    return 1;
}
/* algum pixel opaco dos atores ou do feixe fora da união das áreas de trabalho */
int sim_martelo_fora_das_telas(void) {
    for (int i = 1; i < MAXJ; i++) {
        const JanelaF *j = &S.j[i];
        if (!j->vivo || !j->visivel || !j->px) continue;
        if (lstrcmpW(j->cls, L"pixel-pet-martelo") && lstrcmpW(j->cls, L"pixel-pet-feixe")) continue;
        for (int y = 0; y < j->ph; y++)
            for (int x = 0; x < j->pw; x++) {
                if (!(j->px[y * j->pw + x] >> 24)) continue;
                int dentro = 0;
                for (int k = 0; k < S.nmon && !dentro; k++)
                    dentro = j->x + x >= S.work[k].left && j->x + x < S.work[k].right && j->y + y >= S.work[k].top && j->y + y < S.work[k].bottom;
                if (!dentro) return 1;
            }
    }
    return 0;
}
/* as janelas dos atores: clique passa, sem foco, fora da barra e do Alt+Tab, no topo; quantas */
int sim_martelo_estilo_ok(int *n) {
    DWORD quer = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
    int ok = 1, k = 0;
    for (int i = 1; i < MAXJ; i++) {
        const JanelaF *j = &S.j[i];
        if (!j->vivo || lstrcmpW(j->cls, L"pixel-pet-martelo")) continue;
        k++;
        ok &= (j->ex & quer) == quer && !(j->ex & WS_EX_APPWINDOW);
    }
    if (n) *n = k;
    return ok;
}
/* de baixo pra cima na ordem z, entre as visíveis: o feixe, depois os atores na ordem MTA_* */
int sim_martelo_ordem_ok(void) {
    int f = idx_de(g_wfeixe), z = f >= 0 && S.j[f].visivel ? S.j[f].z : -1;
    for (int a = 0; a < N_MTA; a++) {
        int i = idx_de(g_wmt[a]);
        if (i < 0 || !S.j[i].visivel) continue;
        if (S.j[i].z <= z) return 0;
        z = S.j[i].z;
    }
    return 1;
}
int sim_martelo_balao(void) { return g_mt_balao; }

void sim_fuzz_martelo(unsigned semente, double ms) {
    g_menus = MENUS_MT;
    g_nmenus = (int)(sizeof MENUS_MT / sizeof *MENUS_MT);
    g_cena_fuzz = IDM_MARTELO;
    fz = semente * 3266489917u | 1;
    unsigned s = frnd();
    int x = faixa(0, 3) ? faixa(1930, 3740) : faixa(10, 1830), musica = faixa(0, 1), bola = faixa(0, 4) == 0, quant = faixa(0, 1);
    montar(s, x, musica, bola, quant);
    /* começa com a cena pedida no menu, com até 8 s de digitação por cima */
    sim_rodar(faixa(500, 3000));
    sim_comando(IDM_MARTELO);
    sim_digitar(faixa(0, 8000));
    double fim0 = S.now + 8000;
    while (!conta_classe(L"pixel-pet-martelo") && S.now < fim0) rodar_ate(S.now + 5);
    double t = S.now, fim = S.now + ms;
    while (t < fim) {
        t += faixa(100, 6000);
        evento_aleatorio(t);
    }
    rodar_ate(fim + 30000); /* e 30 s sem ninguém mexer */
    g_menus = MENUS;
    g_nmenus = (int)(sizeof MENUS / sizeof *MENUS);
    g_cena_fuzz = IDM_LUTAR;
}

unsigned *sim_quadro_rgba(int l, int t, int w, int h) {
    unsigned *out = calloc((size_t)w * h, 4);
    if (!out) return NULL;
    int ordem[MAXJ], n = 0;
    for (int i = 1; i < MAXJ; i++)
        if (S.j[i].vivo && S.j[i].visivel && S.j[i].px) ordem[n++] = i;
    for (int a = 1; a < n; a++) /* de baixo pra cima */
        for (int b = a; b > 0 && S.j[ordem[b - 1]].z > S.j[ordem[b]].z; b--) { int k = ordem[b]; ordem[b] = ordem[b - 1]; ordem[b - 1] = k; }
    for (int o = 0; o < n; o++) {
        const JanelaF *j = &S.j[ordem[o]];
        for (int y = 0; y < j->ph; y++) {
            int sy = j->y + y - t;
            if (sy < 0 || sy >= h) continue;
            for (int x = 0; x < j->pw; x++) {
                int sx = j->x + x - l;
                unsigned c = j->px[(size_t)y * j->pw + x], a = c >> 24;
                if (sx < 0 || sx >= w || !a) continue;
                unsigned *d = &out[(size_t)sy * w + sx], r = 0;
                for (int s = 0; s < 32; s += 8) { /* pré-multiplicado (AC_SRC_ALPHA): por cima do que já está */
                    unsigned v = ((c >> s) & 255) + ((*d >> s) & 255) * (255 - a) / 255;
                    r |= (v > 255 ? 255 : v) << s;
                }
                *d = r;
            }
        }
    }
    return out;
}

int sim_id_camera(int k) { return IDM_CAM0 + k; }
int sim_cameras_pedidos(void) { return g_cam_pedidos; }
int sim_cameras_abertas(void) {
    int n = 0;
    for (int i = 1; i < MAXJ; i++) n += S.j[i].vivo && S.j[i].visivel && !lstrcmpW(S.j[i].cls, L"pixel-pet-camera");
    return n;
}
void sim_camera_foto(int k, int ok, unsigned px) {
    CamFoto *f = calloc(1, sizeof *f);
    f->camera = k;
    f->w = 384;
    f->h = 216;
    if (ok && (f->px = malloc(384 * 216 * 4))) for (int i = 0; i < 384 * 216; i++) f->px[i] = px;
    wndproc(g_wnd, WM_CAMERA, (WPARAM)ok, (LPARAM)f);
}
unsigned sim_camera_meio(int k) {
    int i = idx_de(g_cams[k].wnd);
    return i < 0 || !S.j[i].px ? 0 : S.j[i].px[S.j[i].ph / 2 * S.j[i].pw + S.j[i].pw / 2];
}
int sim_id_olhar(void) { return IDM_OLHAR_JANELA; }
int sim_id_mini(void) { return IDM_TAM_MINI; }
int sim_id_sentar(void) { return IDM_SENTAR; }
int sim_id_standby(void) { return IDM_STANDBY; }
int sim_id_escalar(void) { return IDM_ESCALAR_AGORA; }
int sim_id_janela(void) { return IDM_JANELA; }
int sim_casa(void) {
    int i = g_casa.wnd ? idx_de(g_casa.wnd) : -1;
    return i >= 0 && S.j[i].visivel;
}
int sim_casa_abertura(void) { return g_casa.ev.abertura; }
int sim_casa_camera(void) { return g_casa.cam; }
void sim_mexeu(void) { S.last_input = (DWORD)S.now; }

int sim_id_ponte(void) { return IDM_PONTE; }
int sim_ponte(void) { return g_ponte.wnd ? g_ponte.modo : 0; }
int sim_ponte_pedidos(void) {
    int p = g_ponte_pedidos;
    g_ponte_pedidos = 0;
    return p;
}
void sim_ponte_foto(int i, int ok) {
    CamFoto *f = calloc(1, sizeof *f);
    f->w = PONTE_FOTO_W;
    f->h = PONTE_FOTO_H;
    if (ok) f->px = calloc(PONTE_FOTO_W * PONTE_FOTO_H, 4);
    wndproc(g_wnd, WM_PONTE_FOTO, (WPARAM)(i | ok << 8), (LPARAM)f);
}
void sim_ponte_rotas(int ok) {
    PonteRotas *r = calloc(1, sizeof *r);
    r->motivo = ok ? PONTE_R_OK : PONTE_R_FALHOU;
    for (int s = 0; s < N_SENTIDOS; s++) {
        r->res[s] = ok ? PONTE_P_OK : -1;
        r->s[s] = (PonteSentido){ PONTE_LENTO, { PONTE_LIVRE, PONTE_LENTO, PONTE_LIVRE }, 240, 4100 };
    }
    wndproc(g_wnd, WM_PONTE_ROTA, 0, (LPARAM)r);
}

int sim_id_aviso(int i) { return IDM_AVISO0 + i; }
void sim_aviso(int tipo, const char *txt) {
    Aviso a = { .tipo = (TipoAviso)tipo, .ref = relogio() };
    lstrcpynA(a.texto, txt, AVISO_TXT);
    fila_por(&g_fila, &a);
}
int sim_resumo_email(void) {
    g_ag.email = 1;
    g_ao[AO_EMAILS] = 1;
    if (!agente_quer_email()) return -1;
    avisos_alternar(AO_EMAILS);
    avisos_alternar(AO_EMAILS);
    int r = g_ao[AO_EMAILS] ? agente_quer_email() : -2;
    avisos_alternar(AO_EMAILS);
    return r;
}
/* o pet i me caça de perto: 1 = fugi dele */
int sim_vizinho_caca(int i) {
    vizinhos_iniciar();
    memset(g_viz_todos, 0, sizeof g_viz_todos);
    g_pet.est = E_PARADO;
    g_viz[i].cx = (LONG)g_pet.x + 2 * g_pet.w;
    g_viz[i].pes = (LONG)g_pet.y + g_pet.h;
    g_viz[i].ms = (LONG)GetTickCount();
    g_viz[i].ativo = g_viz[i].caca = 1;
    vizinhos_tick();
    int r = g_pet.est == E_ANDANDO && g_pet.seguindo == 4;
    g_viz = NULL;
    g_vbola = NULL;
    return r;
}
/* 1 = a janela tem tudo que o menu tinha, em alguma aba; desligado, só Ligar e Fechar */
int sim_janela_completa(void) {
    static const int IDS[] = { IDM_LIGAR, IDM_DORMIR, IDM_SENTAR, IDM_STANDBY, IDM_ESCALAR_AGORA, IDM_CHAMAR, IDM_CRIAR_PLAT, IDM_SKINS_PASTA, IDM_SOLO,
                               IDM_REDE_SALA, IDM_REDE_CRIAR, IDM_REDE_ENTRAR, IDM_CAM0, IDM_CAM0 + N_CAMERAS - 1, IDM_PONTE, IDM_OLHAR_JANELA,
                               IDM_JANELA, IDM_AVISO0 + N_AO - 1, IDM_LEMBRETES_EDITAR, IDM_VERSICULOS_EDITAR, IDM_AG_LIGAR, IDM_AG_EMAIL,
                               IDM_ALVO0, IDM_BICHO0 + N_BICHOS - 1, IDM_TAM_G, IDM_BUSCAR_ATUALIZACAO, IDM_FECHAR,
                               IDM_FORCAR0 + FORCA_ANDAR, IDM_FORCAR0 + N_FORCAS - 1, IDM_AVISO_TESTE, IDM_ADD_PET };
    int ok = 1;
    wndproc(g_wnd, WM_RBUTTONUP, 0, 0);
    int abas = g_ligado ? N_ABAS : 1;
    for (int i = 0; i < NQ(IDS); i++) {
        int achou = 0;
        for (int a = 0; a < abas && !achou; a++) achou = janela_item_em(a, IDS[i]) >= 0;
        if (!achou && (g_ligado || IDS[i] == IDM_LIGAR || IDS[i] == IDM_FECHAR)) { printf("falta o item %d\n", IDS[i]); ok = 0; }
    }
    if (!g_ligado && janela_item(IDM_DORMIR) >= 0) ok = 0;
    for (int a = 0; a < abas; a++) {
        janela_aba(a);
        for (int i = 0; i < g_cfg.n; i++) { /* nada fora da janela nem por cima de outro */
            RECT r = g_cfg.i[i].r, x;
            if (r.left < 0 || r.top < 0 || r.right > g_cfg.w || r.bottom > g_cfg.h) { printf("fora da janela: aba %d item %d\n", a, g_cfg.i[i].id); ok = 0; }
            for (int j = 0; j < i; j++) if (IntersectRect(&x, &r, &g_cfg.i[j].r)) { printf("sobreposto: aba %d itens %d e %d\n", a, g_cfg.i[i].id, g_cfg.i[j].id); ok = 0; }
        }
    }
    if (g_ligado) {
        janela_aba(ABA_PET);
        cfg_clicar(janela_item(IDM_ABA0 + ABA_COMPORTAMENTO)); /* a aba muda e o resto da janela some */
        ok &= janela_item(IDM_ANDAR) >= 0 && janela_item(IDM_BICHO0) < 0 && g_cfg.aba == ABA_COMPORTAMENTO && g_cfg.wnd;
    }
    if (g_cfg.wnd) DestroyWindow(g_cfg.wnd);
    return ok && !g_cfg.i;
}
int sim_avisos_guardados(void) { return g_fila.n; }
const WCHAR *sim_dica(void) { return g_nid.szTip; }
int sim_balao(void) {
    int i = g_balao.wnd ? idx_de(g_balao.wnd) : -1;
    return i >= 0 && S.j[i].visivel && S.j[i].px;
}
int sim_balao_tipo(void) { return g_balao.wnd ? (int)g_balao.a.tipo : -1; }
int sim_balao_junto(void) {
    int i = idx_de(g_balao.wnd);
    int esq;
    Ret r = balao_lugar(&esq);
    return i >= 0 && S.j[i].x == r.l && S.j[i].y == r.t;
}
void sim_balao_clique(void) { balao_proc(g_balao.wnd, WM_LBUTTONUP, 0, 0); }
void sim_lembretes(const char *txt) {
    WCHAR arq[MAX_PATH];
    arq_dados(arq, L"lembretes.md");
    if (txt) {
        DeleteFileW(arq);
        arq_criar(arq, txt);
    }
    g_lemb.minuto = -1;
}
void sim_reuniao(int em_s, const char *assunto) {
    OutlookRes *r = calloc(1, sizeof *r);
    r->agenda_ok = r->nr = 1;
    r->r[0].inicio = relogio() + em_s;
    r->r[0].fim = r->r[0].inicio + 1800;
    lstrcpynA(r->r[0].assunto, assunto, sizeof r->r[0].assunto);
    outlook_chegou(r);
}
int sim_clima_pedidos(void) {
    int p = g_clima_pedidos;
    g_clima_pedidos = 0;
    return p;
}
void sim_clima_chave(void) { g_cl.tem_chave = 1; }
int sim_noite(void) { return rotina_agora() == ROT_NOITE; }

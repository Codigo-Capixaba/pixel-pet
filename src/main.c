#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <mmdeviceapi.h>
#include <tlhelp32.h>
#include <stdlib.h>
#include <string.h>
#include "pet.h"
#include "sprites.h"
#include "bichos.h"

#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((DPI_AWARENESS_CONTEXT)-4)
#endif

/* ID_SENSORES: 1x por segundo, música e digitação (era o timer só do áudio) */
enum { ID_RAPIDO = 1, ID_LENTO = 2, ID_SENSORES = 3 };
enum { IDM_DORMIR = 100, IDM_CHAMAR, IDM_TAM_P, IDM_TAM_M, IDM_TAM_G, IDM_CLAUDE, IDM_MUSICA, IDM_BOLA, IDM_PLAT, IDM_ANDAR, IDM_ESCALAR,
       IDM_DANCAR, IDM_DORMIR_SOZINHO, IDM_CRIAR_PLAT, IDM_FECHAR, IDM_ARREMESSAR, IDM_LIGAR, IDM_BICHO0 = 200 };
#define WM_BANDEJA      (WM_APP + 1)
#define TICK_MS         100
#define TICK_QUEDA_MS   33
#define OCIOSO_MS       (5 * 60 * 1000)
#define VALIDADE_SINAL  (15ULL * 60 * 10000000) /* 15 min em unidades de FILETIME */
#define MAX_JANELAS     256

static HWND g_wnd, g_wbola;
static Pet g_pet;
static Bola g_bola;
static int g_usar_bola, g_usar_plat = 1, g_quadros;
static int g_usar_andar = 1, g_usar_escalar = 1, g_usar_dancar = 1, g_dormir_sozinho = 1;
static int g_bicho; /* índice em BICHOS[] */
static HWND g_wplat[MAX_PLAT];
static PlatUsuario g_uplat;
static HWND g_wuplat[MAX_PLAT_USUARIO];
static Cacos g_cacos;
static HWND g_wcaco[MAX_CACOS];
static Telas g_telas;
static Ret g_janelas[MAX_JANELAS];
static int g_njanelas;
static int g_tamanho = 4, g_esc, g_ml, g_mt, g_ww, g_wh; /* esc = px por pixel do sprite */
static int g_reagir_musica = 1, g_musica_ativa, g_audio_leituras;
static DetectorMusica g_det;
static int g_usar_arremesso = 1, g_digitando;
static DetectorDigitacao g_digit;
static struct { DWORD entrada; POINT cursor; int valida; } g_leitura; /* a leitura anterior */
static int g_ligado = 1, g_apareceu; /* Ligar/Desligar na bandeja; apareceu: já entrou na tela uma vez */
static HWND g_wcesta;
static HDC g_cesta_dc;
static HBITMAP g_cesta_dib;
static HGDIOBJ g_cesta_orig;
static unsigned *g_cesta_px;
static int g_cesta_desenho = -1; /* quadro e lado já desenhados na DIB */
static POINT g_cesta_pos;
/* IAudioMeterInformation: o header do mingw só declara pra C++; basta o começo da vtable */
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG (STDMETHODCALLTYPE *Release)(void *);
    HRESULT (STDMETHODCALLTYPE *GetPeakValue)(void *, float *);
} MedidorVtbl;
typedef struct { const MedidorVtbl *lpVtbl; } Medidor;
static Medidor *g_medidor;
static int g_reagir_claude = 1, g_claude_ativo, g_dormiu_manual, g_rapido, g_fase_z;
static HDC g_memdc;
static HBITMAP g_dib;
static HGDIOBJ g_bmp_original;
static unsigned *g_px;
static HFONT g_fonte;
static HDC g_bola_dc;
static HBITMAP g_bola_dib;
static HGDIOBJ g_bola_orig;
static unsigned *g_bola_px;
static HDC g_plat_dc;
static HBITMAP g_plat_dib;
static HGDIOBJ g_plat_orig;
static unsigned *g_plat_px;
static UINT g_msg_taskbar;
static NOTIFYICONDATAW g_nid;
static WCHAR g_dir_cfg[MAX_PATH], g_ini[MAX_PATH], g_dir_ativo[MAX_PATH];
#define N_AMOSTRAS 8
static struct {
    int ativo, arrastando, n, na_bola; /* na_bola: o arrasto é da bola, não do pet */
    int na_uplat; /* slot da plataforma do usuário sendo arrastada, -1 = nenhuma */
    POINT inicio, off;
    struct { POINT p; ULONGLONG t; } amostra[N_AMOSTRAS]; /* rastro recente do arrasto */
} g_mouse;

static void registrar_amostra(POINT c) {
    g_mouse.amostra[g_mouse.n % N_AMOSTRAS].p = c;
    g_mouse.amostra[g_mouse.n % N_AMOSTRAS].t = GetTickCount64();
    g_mouse.n++;
}

/* velocidade do arremesso em px por tick de queda, medida nos últimos ~80 ms */
static void velocidade_soltura(float *vx, float *vy) {
    *vx = *vy = 0;
    if (g_mouse.n < 2) return;
    ULONGLONG agora = GetTickCount64();
    int ult = (g_mouse.n - 1) % N_AMOSTRAS;
    if (agora - g_mouse.amostra[ult].t > 60) return; /* parou o mouse antes de soltar */
    int ref = ult;
    for (int k = 1; k < N_AMOSTRAS && k < g_mouse.n; k++) {
        int i = (g_mouse.n - 1 - k) % N_AMOSTRAS;
        ref = i;
        if (agora - g_mouse.amostra[i].t >= 80) break;
    }
    ULONGLONG dt = g_mouse.amostra[ult].t - g_mouse.amostra[ref].t;
    if (!dt) return;
    *vx = (float)(g_mouse.amostra[ult].p.x - g_mouse.amostra[ref].p.x) * TICK_QUEDA_MS / (float)dt;
    *vy = (float)(g_mouse.amostra[ult].p.y - g_mouse.amostra[ref].p.y) * TICK_QUEDA_MS / (float)dt;
}

static unsigned g_semente;
static unsigned rnd(void) {
    g_semente ^= g_semente << 13; g_semente ^= g_semente >> 17; g_semente ^= g_semente << 5;
    return g_semente;
}

static unsigned cor(char c) {
    for (int i = 0; i < NQ(PALETA); i++)
        if (PALETA[i].c == c) return 0xFF000000u | PALETA[i].rgb;
    return 0;
}

/* pet e ícone: paleta do bicho; fone e notebook caem na PALETA */
static unsigned cor_pet(char c) {
    const Bicho *b = &BICHOS[g_bicho];
    for (int i = 0; i < b->ncores; i++)
        if (b->paleta[i].c == c) return 0xFF000000u | b->paleta[i].rgb;
    return cor(c);
}

/* ---------- caminhos e config ---------- */

static void montar_caminhos(void) {
    WCHAR base[MAX_PATH];
    if (!GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH)) lstrcpyW(base, L".");
    WCHAR antigo[MAX_PATH];
    wsprintfW(g_dir_cfg, L"%s\\pixel-pet", base);
    wsprintfW(antigo, L"%s\\claude-pet", base);
    MoveFileW(antigo, g_dir_cfg); /* leva a config do nome antigo; falha à toa se já migrou */
    wsprintfW(g_ini, L"%s\\config.ini", g_dir_cfg);
    wsprintfW(g_dir_ativo, L"%s\\ativo", g_dir_cfg);
    CreateDirectoryW(g_dir_cfg, NULL);
    CreateDirectoryW(g_dir_ativo, NULL);
}

static void ler_config(void) {
    g_tamanho = GetPrivateProfileIntW(L"pet", L"tamanho", 4, g_ini);
    if (g_tamanho < 3 || g_tamanho > 5) g_tamanho = 4;
    g_reagir_claude = GetPrivateProfileIntW(L"pet", L"claude", 1, g_ini) != 0;
    g_reagir_musica = GetPrivateProfileIntW(L"pet", L"musica", 1, g_ini) != 0;
    g_usar_bola = GetPrivateProfileIntW(L"pet", L"bola", 0, g_ini) != 0;
    g_usar_plat = GetPrivateProfileIntW(L"pet", L"plataformas", 1, g_ini) != 0;
    g_usar_andar = GetPrivateProfileIntW(L"pet", L"andar", 1, g_ini) != 0;
    g_usar_escalar = GetPrivateProfileIntW(L"pet", L"escalar", 1, g_ini) != 0;
    g_usar_dancar = GetPrivateProfileIntW(L"pet", L"dancar", 1, g_ini) != 0;
    g_dormir_sozinho = GetPrivateProfileIntW(L"pet", L"dormir_sozinho", 1, g_ini) != 0;
    g_usar_arremesso = GetPrivateProfileIntW(L"pet", L"arremessar", 1, g_ini) != 0;
    g_ligado = GetPrivateProfileIntW(L"pet", L"ligado", 1, g_ini) != 0;
    g_bicho = GetPrivateProfileIntW(L"pet", L"bicho", 0, g_ini);
    if (g_bicho < 0 || g_bicho >= N_BICHOS) g_bicho = 0;
}

static void salvar_config(void) {
    WCHAR v[8];
    wsprintfW(v, L"%d", g_tamanho);
    WritePrivateProfileStringW(L"pet", L"tamanho", v, g_ini);
    WritePrivateProfileStringW(L"pet", L"claude", g_reagir_claude ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"pet", L"musica", g_reagir_musica ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"pet", L"bola", g_usar_bola ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"pet", L"plataformas", g_usar_plat ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"pet", L"andar", g_usar_andar ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"pet", L"escalar", g_usar_escalar ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"pet", L"dancar", g_usar_dancar ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"pet", L"dormir_sozinho", g_dormir_sozinho ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"pet", L"arremessar", g_usar_arremesso ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"pet", L"ligado", g_ligado ? L"1" : L"0", g_ini);
    wsprintfW(v, L"%d", g_bicho);
    WritePrivateProfileStringW(L"pet", L"bicho", v, g_ini);
}

/* ---------- modo hook: pixel-pet.exe --hook start|stop (stdin = JSON do Claude Code) ---------- */

static int extrair_session_id(const char *json, WCHAR *out, int max) {
    const char *p = strstr(json, "\"session_id\"");
    if (!p) return 0;
    p = strchr(p + 12, '"');
    if (!p) return 0;
    int n = 0;
    for (p++; *p && *p != '"' && n < max - 1; p++) {
        char c = *p;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')
            out[n++] = (WCHAR)c;
    }
    out[n] = 0;
    return n > 0;
}

/* sobe a árvore de processos até o claude.exe dono do hook; 0 se não achar (ex.: instalação via node) */
static DWORD pid_do_claude(void) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    DWORD alvo = GetCurrentProcessId(), achado = 0;
    for (int nivel = 0; nivel < 8 && alvo && !achado; nivel++) {
        PROCESSENTRY32W pe = { .dwSize = sizeof pe };
        DWORD pai = 0;
        for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe)) {
            if (pe.th32ProcessID != alvo) continue;
            if (nivel > 0 && lstrcmpiW(pe.szExeFile, L"claude.exe") == 0) achado = alvo;
            pai = pe.th32ParentProcessID;
            break;
        }
        alvo = pai;
    }
    CloseHandle(snap);
    return achado;
}

static int processo_vivo(DWORD pid) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return GetLastError() != ERROR_INVALID_PARAMETER; /* acesso negado = existe */
    DWORD codigo = 0;
    int vivo = GetExitCodeProcess(h, &codigo) && codigo == STILL_ACTIVE;
    CloseHandle(h);
    return vivo;
}

/* PID gravado pelo hook no arquivo da sessão; 0 em arquivo antigo, vazio ou sem claude.exe */
static DWORD ler_pid_sessao(const WCHAR *arq) {
    char txt[16] = { 0 };
    DWORD lidos = 0;
    HANDLE f = CreateFileW(arq, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    ReadFile(f, txt, sizeof txt - 1, &lidos, NULL);
    CloseHandle(f);
    return (DWORD)strtoul(txt, NULL, 10);
}

static int modo_hook(const char *acao) {
    static char buf[8192];
    DWORD lidos, total = 0;
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    char lixo[4096];
    /* drena o stdin todo (o JSON do PreToolUse pode ser grande); guarda só o começo */
    while (in && in != INVALID_HANDLE_VALUE) {
        char *dst = total < sizeof buf - 1 ? buf + total : lixo;
        DWORD cap = total < sizeof buf - 1 ? (DWORD)(sizeof buf - 1 - total) : sizeof lixo;
        if (!ReadFile(in, dst, cap, &lidos, NULL) || !lidos) break;
        if (dst == buf + total) total += lidos;
    }
    buf[total] = 0;

    WCHAR sid[128], arq[MAX_PATH];
    while (*acao == ' ' || *acao == '"') acao++;
    int start = strncmp(acao, "start", 5) == 0 && strchr(" \"\r", acao[5]);
    int stop = strncmp(acao, "stop", 4) == 0 && strchr(" \"\r", acao[4]);
    if ((!start && !stop) || !extrair_session_id(buf, sid, 128)) return 0;
    montar_caminhos();
    wsprintfW(arq, L"%s\\%s", g_dir_ativo, sid);
    if (start) {
        HANDLE f = CreateFileW(arq, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (f != INVALID_HANDLE_VALUE) {
            char txt[16];
            DWORD escritos;
            WriteFile(f, txt, (DWORD)wsprintfA(txt, "%lu", pid_do_claude()), &escritos, NULL);
            CloseHandle(f);
        }
    } else {
        DeleteFileW(arq);
    }
    return 0;
}

/* ---------- sinal do Claude Code ---------- */

static int contar_sessoes_ativas(void) {
    WCHAR padrao[MAX_PATH];
    WIN32_FIND_DATAW fd;
    wsprintfW(padrao, L"%s\\*", g_dir_ativo);
    HANDLE h = FindFirstFileW(padrao, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    FILETIME agora_ft;
    GetSystemTimeAsFileTime(&agora_ft);
    ULONGLONG agora = ((ULONGLONG)agora_ft.dwHighDateTime << 32) | agora_ft.dwLowDateTime;
    int n = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        ULONGLONG t = ((ULONGLONG)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
        if (agora - t >= VALIDADE_SINAL) continue; /* sessão que morreu sem Stop expira sozinha */
        /* chat fechado no meio do turno não roda Stop nem SessionEnd: o claude.exe morto denuncia */
        WCHAR arq[MAX_PATH];
        wsprintfW(arq, L"%s\\%s", g_dir_ativo, fd.cFileName);
        DWORD pid = ler_pid_sessao(arq);
        if (pid && !processo_vivo(pid)) { DeleteFileW(arq); continue; }
        n++;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return n;
}

/* ---------- área, janelas e superfície ---------- */

static BOOL CALLBACK enum_monitor(HMONITOR mon, HDC dc, LPRECT r, LPARAM l) {
    (void)dc; (void)r; (void)l;
    MONITORINFO mi = { .cbSize = sizeof mi };
    if (g_telas.n < MAX_TELAS && GetMonitorInfoW(mon, &mi))
        g_telas.r[g_telas.n++] = (Ret){ mi.rcWork.left, mi.rcWork.top, mi.rcWork.right, mi.rcWork.bottom };
    return TRUE;
}

static void atualizar_telas(void) {
    g_telas.n = 0;
    EnumDisplayMonitors(NULL, NULL, enum_monitor, 0);
}

/* área útil da tela onde está o ponto (ou a principal) */
static Ret tela_do_ponto(POINT p) {
    MONITORINFO mi = { .cbSize = sizeof mi };
    GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTOPRIMARY), &mi);
    return (Ret){ mi.rcWork.left, mi.rcWork.top, mi.rcWork.right, mi.rcWork.bottom };
}

static int indice_plataforma(HWND h) {
    for (int i = 0; i < MAX_PLAT; i++)
        if (h && g_wplat[i] == h) return i;
    return -1;
}

static int indice_plat_usuario(HWND h) {
    for (int i = 0; i < MAX_PLAT_USUARIO; i++)
        if (h && g_wuplat[i] == h) return i;
    return -1;
}

static BOOL CALLBACK enum_janela(HWND h, LPARAM l) {
    (void)l;
    if (h == g_wnd || h == g_wbola || indice_plataforma(h) >= 0 || indice_plat_usuario(h) >= 0 || !IsWindowVisible(h) || IsIconic(h)) return TRUE;
    LONG ex = GetWindowLongW(h, GWL_EXSTYLE);
    if (ex & WS_EX_TRANSPARENT) return TRUE;
    if ((ex & WS_EX_TOOLWINDOW) && GetWindowTextLengthW(h) == 0) return TRUE;
    DWORD cloaked = 0;
    DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked);
    if (cloaked) return TRUE;
    RECT r;
    if (FAILED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r))) GetWindowRect(h, &r);
    if (r.right - r.left < 100 || r.bottom - r.top < 40) return TRUE;
    if (g_njanelas < MAX_JANELAS) g_janelas[g_njanelas++] = (Ret){ r.left, r.top, r.right, r.bottom };
    return TRUE;
}

static void atualizar_janelas(void) {
    g_njanelas = 0;
    EnumWindows(enum_janela, 0);
}

/* plataformas vivas na frente: estão acima de tudo na ordem z */
static int chao_em(int x_centro, int y_pes) {
    static Ret sup[MAX_PLAT + MAX_PLAT_USUARIO + MAX_JANELAS];
    int k = escada_vivas(&g_pet.escada, sup);
    k += plat_vivas(&g_uplat, sup + k);
    memcpy(sup + k, g_janelas, (size_t)g_njanelas * sizeof *sup);
    return superficie_abaixo(x_centro, y_pes, sup, k + g_njanelas, &g_telas);
}

static int chao_atual(void) {
    return chao_em((int)g_pet.x + g_pet.w / 2, (int)g_pet.y + g_pet.h);
}

static int chao_bola(void) {
    return superficie_abaixo((int)g_bola.x + g_bola.d / 2, (int)g_bola.y + g_bola.d, g_janelas, g_njanelas, &g_telas);
}

static int no_ar(void) { return pet_no_ar(&g_pet); } /* inclui o voo do arremesso: 30 fps */
static int caindo(void) { return g_pet.est == E_CAINDO || g_pet.est == E_SALTO; } /* o chão pode mudar */

static int bola_ativa(void) {
    return g_wbola && bola_precisa_timer(&g_bola);
}

/* ---------- render ---------- */

static void ponto(int x, int y, unsigned c) {
    if (x >= 0 && y >= 0 && x < g_ww && y < g_wh) g_px[y * g_ww + x] = c;
}

static void bloco(int x, int y, int s, unsigned c) {
    for (int j = 0; j < s; j++)
        for (int i = 0; i < s; i++) ponto(x + i, y + j, c);
}

static void desenhar_sprite(const char *const *linhas, int w, int h, int x0, int y0, int s, int espelhar,
                            unsigned (*cor_de)(char)) {
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            char c = linhas[y][espelhar ? w - 1 - x : x];
            if (c != '.') bloco(x0 + x * s, y0 + y * s, s, cor_de(c));
        }
}

/* k quartos de volta no sentido horário (deitado, o quadro fica 16x20), com os pés no mesmo lugar */
static void desenhar_girado(const char *const *linhas, int k, int x0, int y0, int s, int espelhar) {
    int w = (k & 1) ? SPR_H : SPR_W, h = (k & 1) ? SPR_W : SPR_H;
    x0 += (SPR_W - w) * s / 2;
    y0 += (SPR_H - h) * s;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int d = espelhar ? w - 1 - x : x, sx = d, sy = y;
            if (k == 1) { sx = y; sy = SPR_H - 1 - d; }
            else if (k == 2) { sx = SPR_W - 1 - d; sy = SPR_H - 1 - y; }
            else if (k == 3) { sx = SPR_W - 1 - y; sy = d; }
            char c = linhas[sy][sx];
            if (c != '.') bloco(x0 + x * s, y0 + y * s, s, cor_pet(c));
        }
}

/* bicho sem arremesso desenhado (só o Basquete tem): mira agachado, sobe no quadro de pulo, gira o
   de queda de 90 em 90 graus, comemora acenando e senta quando erra */
static const char *const *quadro_generico(const Pose *ps, int papel, int *giro) {
    int pose = P_PARADO, i = 0;
    *giro = 0;
    if (papel >= ARQ_GIRO && papel < ARQ_GIRO + 4) {
        pose = P_CAINDO;
        *giro = papel - ARQ_GIRO;
    } else if (papel == ARQ_MIRA || papel == ARQ_POUSO) {
        pose = P_POUSO;
    } else if (papel == ARQ_SOBE) {
        pose = P_PULO;
        i = 2;
    } else if (papel == ARQ_FESTA || papel == ARQ_FESTA + 1) {
        pose = P_ACENO;
        i = papel - ARQ_FESTA;
    } else if (papel == ARQ_ERROU) {
        pose = P_SENTADO;
    }
    return ps[pose].q[i % ps[pose].n];
}

static void desenhar_balao(int x_cabeca, int y_base) {
    static const WCHAR txt[] = L"Cerebrando\x2026";
    SIZE t;
    HGDIOBJ fonte_antiga = SelectObject(g_memdc, g_fonte);
    GetTextExtentPoint32W(g_memdc, txt, lstrlenW(txt), &t);
    int pad = g_esc * 2, bw = t.cx + pad * 2, bh = t.cy + pad;
    int x = x_cabeca;
    /* sem espaço à direita na tela: balão vai pro lado esquerdo da cabeça */
    POINT cabeca = { (LONG)g_pet.x + g_pet.w / 2, (LONG)g_pet.y };
    if (g_pet.x + g_pet.w + bw > tela_do_ponto(cabeca).r) x = g_ml - bw + g_esc * 2;
    int y = y_base - bh;
    if (y < 0) y = 0;
    unsigned borda = cor('D'), fundo = 0xFFFFFFFFu;
    for (int j = 0; j < bh; j++)
        for (int i = 0; i < bw; i++) {
            int canto = (i == 0 || i == bw - 1) && (j == 0 || j == bh - 1);
            if (canto) continue;
            int b = i == 0 || j == 0 || i == bw - 1 || j == bh - 1;
            ponto(x + i, y + j, b ? borda : fundo);
        }
    SetBkMode(g_memdc, TRANSPARENT);
    SetTextColor(g_memdc, RGB(0x2B, 0x1D, 0x17));
    TextOutW(g_memdc, x + pad, y + pad / 2, txt, lstrlenW(txt));
    SelectObject(g_memdc, fonte_antiga);
    /* GDI zera o alpha do que escreve: o balão inteiro é opaco */
    for (int j = 1; j < bh - 1; j++)
        for (int i = 1; i < bw - 1; i++)
            if (x + i >= 0 && x + i < g_ww && y + j >= 0 && y + j < g_wh) g_px[(y + j) * g_ww + x + i] |= 0xFF000000u;
}

/* cria, posiciona ou destrói a janela de uma tábua; todas usam a mesma DIB */
static void sincronizar_tabua(HWND *wnd, int quer, const Ret *r) {
    quer = quer && g_plat_px && g_ligado;
    if (quer && !*wnd) {
        *wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
                               L"pixel-pet-plat", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
        if (!*wnd) return;
        POINT pos = { r->l, r->t }, zero = { 0, 0 };
        SIZE tam = { PLAT_SW * g_esc, PLAT_SH * g_esc };
        BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
        UpdateLayeredWindow(*wnd, NULL, &pos, &tam, g_plat_dc, &zero, 0, &bf, ULW_ALPHA);
        ShowWindow(*wnd, SW_SHOWNOACTIVATE);
    } else if (quer) {
        RECT atual;
        GetWindowRect(*wnd, &atual);
        if (atual.left != r->l || atual.top != r->t)
            SetWindowPos(*wnd, NULL, r->l, r->t, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    } else if (*wnd) {
        DestroyWindow(*wnd);
        *wnd = NULL;
    }
}

/* cada pedaço é uma fatia da mesma DIB da tábua, lida com deslocamento na origem */
static void render_cacos(void) {
    for (int i = 0; i < MAX_CACOS; i++) {
        const Caco *c = &g_cacos.c[i];
        int alpha = caco_alpha(c);
        if (!alpha || !g_plat_px) {
            if (g_wcaco[i]) { DestroyWindow(g_wcaco[i]); g_wcaco[i] = NULL; }
            continue;
        }
        if (!g_wcaco[i]) {
            g_wcaco[i] = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                                         L"pixel-pet-plat", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
            if (!g_wcaco[i]) continue;
            ShowWindow(g_wcaco[i], SW_SHOWNOACTIVATE);
        }
        POINT pos = { (LONG)c->x, (LONG)c->y }, src = { c->sx, 0 };
        SIZE tam = { c->w, c->h };
        BLENDFUNCTION bf = { AC_SRC_OVER, 0, (BYTE)alpha, AC_SRC_ALPHA };
        UpdateLayeredWindow(g_wcaco[i], NULL, &pos, &tam, g_plat_dc, &src, 0, &bf, ULW_ALPHA);
    }
}

static void quebrar_tabua(const Ret *r) {
    cacos_quebrar(&g_cacos, r, g_esc, rnd);
    render_cacos();
}

static void soltar_dib_cesta(void) {
    if (g_wcesta) { DestroyWindow(g_wcesta); g_wcesta = NULL; }
    if (g_cesta_dib) {
        SelectObject(g_cesta_dc, g_cesta_orig);
        DeleteObject(g_cesta_dib);
        g_cesta_dib = NULL;
    }
    g_cesta_px = NULL;
    g_cesta_desenho = -1;
}

/* A cesta é uma janela só dela, criada quando o arremesso começa e destruída quando acaba:
   transparente a clique (WS_EX_TRANSPARENT), sem foco (WS_EX_NOACTIVATE) e por isso fora da lista
   de janelas que viram chão. Fica acima do pet na ordem z: rede e aro passam na frente da bola. */
static void sincronizar_cesta(void) {
    int quer = g_ligado && pet_cesta_visivel(&g_pet);
    if (!quer) {
        if (g_wcesta) { DestroyWindow(g_wcesta); g_wcesta = NULL; }
        return;
    }
    int w = CESTA_SW * g_esc, h = CESTA_SH * g_esc;
    if (!g_cesta_px) {
        if (!g_cesta_dc) g_cesta_dc = CreateCompatibleDC(NULL);
        BITMAPINFO bi = { 0 };
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        g_cesta_dib = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&g_cesta_px, NULL, 0);
        if (!g_cesta_dib) { g_cesta_px = NULL; return; }
        HGDIOBJ antigo = SelectObject(g_cesta_dc, g_cesta_dib);
        if (!g_cesta_orig) g_cesta_orig = antigo;
        g_cesta_desenho = -1;
    }
    int nova = !g_wcesta;
    if (nova) {
        g_wcesta = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                                   L"pixel-pet-cesta", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
        if (!g_wcesta) return;
    }
    /* desenhada com a tabela à direita; com a cesta à esquerda do pet, espelhada */
    int quadro = cesta_quadro(&g_pet), esp = g_pet.arr.lado < 0, chave = quadro * 2 + esp;
    POINT pos = { g_pet.arr.r.l, g_pet.arr.r.t };
    if (!nova && chave == g_cesta_desenho && pos.x == g_cesta_pos.x && pos.y == g_cesta_pos.y) return;
    if (chave != g_cesta_desenho) {
        memset(g_cesta_px, 0, (size_t)w * h * 4);
        for (int y = 0; y < CESTA_SH; y++)
            for (int x = 0; x < CESTA_SW; x++) {
                char c = SPR_CESTA[quadro][y][esp ? CESTA_SW - 1 - x : x];
                if (c == '.') continue;
                unsigned cc = cor(c);
                for (int j = 0; j < g_esc; j++)
                    for (int i = 0; i < g_esc; i++) g_cesta_px[(y * g_esc + j) * w + x * g_esc + i] = cc;
            }
        g_cesta_desenho = chave;
    }
    g_cesta_pos = pos;
    POINT zero = { 0, 0 };
    SIZE tam = { w, h };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_wcesta, NULL, &pos, &tam, g_cesta_dc, &zero, 0, &bf, ULW_ALPHA);
    if (nova) ShowWindow(g_wcesta, SW_SHOWNOACTIVATE);
    SetWindowPos(g_wcesta, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

static void sincronizar_plataformas(void) {
    for (int i = 0; i < MAX_PLAT; i++)
        sincronizar_tabua(&g_wplat[i], escada_visivel(&g_pet.escada, i), &g_pet.escada.r[i]);
    for (int i = 0; i < MAX_PLAT_USUARIO; i++)
        sincronizar_tabua(&g_wuplat[i], g_uplat.viva[i], &g_uplat.r[i]);
}

static void render(void) {
    sincronizar_plataformas();
    sincronizar_cesta();
    if (!g_px || !g_ligado) return;
    memset(g_px, 0, (size_t)g_ww * g_wh * 4);
    const Pet *p = &g_pet;
    int t = p->tempo_estado, oy = 0, esp = p->dir < 0, giro = 0;
    const char *const *q;

    int fone = pet_com_fone(p);
    const Bicho *b = &BICHOS[g_bicho];
/* com música, cada pose tem a variante de fone (mesma quantidade de quadros) */
#define QUADRO(ps, i) (fone ? b->fone[ps].q[(i) % b->fone[ps].n] : b->pose[ps].q[(i) % b->pose[ps].n])
    switch (p->est) {
    case E_ANDANDO:     q = QUADRO(P_ANDAR, t / 2); break;
    case E_SENTADO:     q = QUADRO(P_SENTADO, 0); break;
    case E_DORMINDO:    q = QUADRO(P_DORMINDO, g_fase_z & 1); break;
    case E_PEGO:        q = QUADRO(P_PEGO, p->ticks / 3); break;
    case E_CAINDO:      q = QUADRO(P_CAINDO, 0); break;
    case E_SALTO:       q = p->vy < 0 ? QUADRO(P_PULO, 2) : QUADRO(P_CAINDO, 0); break;
    case E_POUSO:       q = QUADRO(P_POUSO, 0); break;
    case E_ACENO:       q = QUADRO(P_ACENO, t < p->duracao - 2 ? (t / 3) % 2 : 2); break;
    case E_TRABALHANDO: q = QUADRO(P_TRABALHANDO, p->ticks / 2); break;
    case E_PULO:
        if (t < 2) q = QUADRO(P_PULO, 0);
        else if (t < 8) {
            float u = (t - 4.5f) / 3.5f;
            q = QUADRO(P_PULO, 1);
            oy = -(int)(g_esc * 7 * (1 - u * u));
        } else q = QUADRO(P_PULO, 2);
        break;
    case E_ESCALANDO:   q = QUADRO(P_ESCALANDO, t / 3); esp = 0; break;
    case E_CORRENDO:    q = QUADRO(P_ANDAR, t); break;
    case E_CHUTANDO:    q = QUADRO(P_CHUTANDO, 0); break;
    case E_OUVINDO:     q = b->pose[P_OUVINDO].q[(p->ticks / 3) % b->pose[P_OUVINDO].n]; break;
    case E_ARREMESSO: {
        int papel = arremesso_quadro(p);
        const Pose *ps = fone ? b->fone : b->pose;
        q = papel < N_ARQ && ps[P_ARREMESSO].n == N_ARQ ? ps[P_ARREMESSO].q[papel] : quadro_generico(ps, papel, &giro);
        break;
    }
    default:            q = QUADRO(P_PARADO, 0); break;
    }
#undef QUADRO

    if (giro) desenhar_girado(q, giro, g_ml, g_mt + oy, g_esc, esp);
    else desenhar_sprite(q, SPR_W, SPR_H, g_ml, g_mt + oy, g_esc, esp, cor_pet);

    if (fone) {
        /* duas notinhas subindo, defasadas, uma de cada lado da cabeça */
        int s = (g_esc + 1) / 2;
        for (int k = 0; k < 2; k++) {
            int fase = (p->ticks + k * 10) % 20;
            int nx = k ? g_ml - NOTA_W * s : g_ml + g_pet.w;
            desenhar_sprite(SPR_NOTA, NOTA_W, NOTA_H, nx, g_mt + 4 * g_esc - fase * g_esc, s, 0, cor);
        }
    }

    if (p->est == E_DORMINDO) {
        /* dois Z subindo e indo pro lado, defasados, como as notinhas */
        int s = (g_esc + 1) / 2;
        for (int k = 0; k < 2; k++) {
            int fase = (g_fase_z + k * 10) % 20;
            int zx = g_ml + g_pet.w * 3 / 4 + fase * s / 2;
            int zy = g_mt + 2 * g_esc - fase * g_esc * 3 / 4;
            desenhar_sprite(SPR_LETRA_Z, Z_T, Z_T, zx, zy, s, 0, cor);
        }
    }

    if (p->est == E_PENSANDO) {
        int s = g_esc;
        int ex = g_ml + g_pet.w / 2 - EST_T * s / 2, ey = g_mt - EST_T * s - s;
        desenhar_sprite(SPR_ESTRELA[(t / 2) % NQ(SPR_ESTRELA)], EST_T, EST_T, ex, ey, s, 0, cor);
        desenhar_balao(g_ml + g_pet.w - g_esc * 3, ey + EST_T * s / 2);
    }

    POINT pos = { (LONG)p->x - g_ml, (LONG)p->y - g_mt }, zero = { 0, 0 };
    SIZE tam = { g_ww, g_wh };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_wnd, NULL, &pos, &tam, g_memdc, &zero, 0, &bf, ULW_ALPHA);
}

static void render_bola(void) {
    if (!g_wbola || !g_bola_px) return;
    int d = g_bola.d, s = d / BOLA_T;
    memset(g_bola_px, 0, (size_t)d * d * 4);
    const char *const *q = SPR_BOLA[((int)g_bola.x / (d / 2)) & 1]; /* troca a cada meia volta */
    for (int y = 0; y < BOLA_T; y++)
        for (int x = 0; x < BOLA_T; x++) {
            if (q[y][x] == '.') continue;
            unsigned c = cor(q[y][x]);
            for (int j = 0; j < s; j++)
                for (int i = 0; i < s; i++) g_bola_px[(y * s + j) * d + x * s + i] = c;
        }
    POINT pos = { (LONG)g_bola.x, (LONG)g_bola.y }, zero = { 0, 0 };
    SIZE tam = { d, d };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_wbola, NULL, &pos, &tam, g_bola_dc, &zero, 0, &bf, ULW_ALPHA);
}

static void criar_superficie_bola(void) {
    if (!g_wbola) return;
    int fundo = (int)g_bola.y + g_bola.d;
    g_bola.d = BOLA_T * g_esc;
    g_bola.y = (float)(fundo - g_bola.d);
    if (!g_bola_dc) g_bola_dc = CreateCompatibleDC(NULL);
    if (g_bola_dib) {
        SelectObject(g_bola_dc, g_bola_orig);
        DeleteObject(g_bola_dib);
        g_bola_dib = NULL;
    }
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = g_bola.d;
    bi.bmiHeader.biHeight = -g_bola.d;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    g_bola_dib = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&g_bola_px, NULL, 0);
    if (!g_bola_dib) g_bola_px = NULL;
    else {
        HGDIOBJ antigo = SelectObject(g_bola_dc, g_bola_dib);
        if (!g_bola_orig) g_bola_orig = antigo;
    }
}

/* uma DIB só, desenhada uma vez: todas as plataformas são iguais */
static void criar_superficie_plat(void) {
    int w = PLAT_SW * g_esc, h = PLAT_SH * g_esc;
    g_cacos = (Cacos){ 0 }; /* a fatia de cada pedaço aponta pra DIB na escala antiga */
    render_cacos();
    if (!g_plat_dc) g_plat_dc = CreateCompatibleDC(NULL);
    if (g_plat_dib) {
        SelectObject(g_plat_dc, g_plat_orig);
        DeleteObject(g_plat_dib);
        g_plat_dib = NULL;
        g_plat_px = NULL;
    }
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    g_plat_dib = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&g_plat_px, NULL, 0);
    if (!g_plat_dib) { g_plat_px = NULL; return; }
    HGDIOBJ antigo = SelectObject(g_plat_dc, g_plat_dib);
    if (!g_plat_orig) g_plat_orig = antigo;
    memset(g_plat_px, 0, (size_t)w * h * 4);
    for (int y = 0; y < PLAT_SH; y++)
        for (int x = 0; x < PLAT_SW; x++) {
            if (SPR_PLAT[y][x] == '.') continue;
            unsigned c = cor(SPR_PLAT[y][x]);
            for (int j = 0; j < g_esc; j++)
                for (int i = 0; i < g_esc; i++) g_plat_px[(y * g_esc + j) * w + x * g_esc + i] = c;
        }
}

static void criar_superficie(void) {
    escada_encerrar(&g_pet); /* escala nova: as plataformas teriam outro tamanho */
    /* destruir a tábua com a captura dispara WM_CAPTURECHANGED no meio do sincronizar */
    if (g_mouse.ativo && g_mouse.na_uplat >= 0) { g_mouse.ativo = 0; g_mouse.na_uplat = -1; }
    g_uplat = (PlatUsuario){ 0 };
    sincronizar_plataformas();
    UINT dpi = GetDpiForWindow(g_wnd);
    if (!dpi) dpi = 96;
    g_esc = MulDiv(g_tamanho, dpi, 96);
    if (g_esc < 2) g_esc = 2;
    g_ml = 32 * g_esc;
    g_mt = 14 * g_esc;
    int pes = (int)g_pet.y + g_pet.h;
    g_pet.w = SPR_W * g_esc;
    g_pet.h = SPR_H * g_esc;
    g_pet.y = (float)(pes - g_pet.h);
    soltar_dib_cesta();
    if (g_pet.est == E_ARREMESSO) pet_soltar(&g_pet, &g_telas, 0, 0); /* cesta e arco eram da escala antiga */
    g_ww = g_pet.w + 2 * g_ml;
    g_wh = g_pet.h + g_mt;

    if (!g_memdc) g_memdc = CreateCompatibleDC(NULL);
    if (g_dib) {
        SelectObject(g_memdc, g_bmp_original); /* objeto selecionado num DC não pode ser apagado */
        DeleteObject(g_dib);
        g_dib = NULL;
        g_px = NULL;
    }
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = g_ww;
    bi.bmiHeader.biHeight = -g_wh;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    g_dib = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&g_px, NULL, 0);
    if (!g_dib) g_px = NULL;
    else {
        HGDIOBJ antigo = SelectObject(g_memdc, g_dib);
        if (!g_bmp_original) g_bmp_original = antigo;
    }

    if (g_fonte) DeleteObject(g_fonte);
    g_fonte = CreateFontW(-MulDiv(9, dpi, 72), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                          CLEARTYPE_QUALITY, 0, L"Segoe UI");
    criar_superficie_bola();
    criar_superficie_plat();
}

/* ---------- timers ---------- */

static void agendar_lento(void) {
    if (!g_ligado) return;
    /* dormindo, 5 fps só pros Z subirem; o resto do sono roda 1x por segundo */
    SetTimer(g_wnd, ID_LENTO, g_pet.est == E_DORMINDO ? 200 : 3000 + rnd() % 5000, NULL);
}

/* 30 fps só com o bicho (ou a bola) na mão ou no ar; o resto se vira com 10 fps. */
static int intervalo_desejado(void) {
    return no_ar() || g_pet.est == E_PEGO || bola_ativa() || cacos_ativos(&g_cacos) ? TICK_QUEDA_MS : TICK_MS;
}

static int precisa_timer(void) {
    return pet_precisa_timer(&g_pet) || bola_ativa() || cacos_ativos(&g_cacos);
}

static void ligar_rapido(void) {
    if (!g_ligado) return;
    int iv = intervalo_desejado();
    if (g_rapido == iv) return;
    SetTimer(g_wnd, ID_RAPIDO, iv, NULL);
    g_rapido = iv;
}

static void parar_rapido_se_pode(void) {
    if (!g_rapido || precisa_timer()) return;
    KillTimer(g_wnd, ID_RAPIDO);
    g_rapido = 0;
    agendar_lento();
}

/* ---------- música: pico de áudio da saída padrão ---------- */

static const GUID CLSID_ENUMERADOR = { 0xBCDE0395, 0xE52F, 0x467C, { 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E } };
static const GUID IID_ENUMERADOR = { 0xA95664D2, 0x9614, 0x4F35, { 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6 } };
static const GUID IID_MEDIDOR = { 0xC02216F6, 0x8C67, 0x4B5B, { 0x9D, 0x00, 0xD0, 0x08, 0xE7, 0x3E, 0x00, 0x64 } };

static void soltar_medidor(void) {
    if (g_medidor) g_medidor->lpVtbl->Release(g_medidor);
    g_medidor = NULL;
}

static void pegar_medidor(void) {
    IMMDeviceEnumerator *en = NULL;
    IMMDevice *dev = NULL;
    if (FAILED(CoCreateInstance(&CLSID_ENUMERADOR, NULL, CLSCTX_ALL, &IID_ENUMERADOR, (void **)&en))) return;
    if (SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, eRender, eConsole, &dev))) {
        IMMDevice_Activate(dev, &IID_MEDIDOR, CLSCTX_ALL, NULL, (void **)&g_medidor);
        IMMDevice_Release(dev);
    }
    IMMDeviceEnumerator_Release(en);
}

static float ler_pico(void) {
    /* renova de tempos em tempos: a saída padrão muda ao plugar fone/caixa */
    if (g_audio_leituras++ % 30 == 0) soltar_medidor();
    if (!g_medidor) pegar_medidor();
    float pico = 0;
    if (g_medidor && FAILED(g_medidor->lpVtbl->GetPeakValue(g_medidor, &pico))) {
        soltar_medidor();
        pico = 0;
    }
    return pico;
}

static void aplicar_musica(int ativo) {
    if (ativo == g_musica_ativa) return;
    g_musica_ativa = ativo;
    pet_set_musica(&g_pet, ativo);
    if (precisa_timer()) ligar_rapido();
    render();
    parar_rapido_se_pode();
}

/* ---------- digitação, sem ler tecla nenhuma ---------- */

/* GetLastInputInfo só diz QUANDO foi a última entrada (teclado ou mouse, sem dizer qual nem o quê).
   Houve entrada desde a leitura anterior e o cursor não andou: conta como digitando. Clique e roda
   do mouse também mexem nesse relógio sem mover o cursor; o detector pede leituras seguidas pra não
   confundir. Distância em px lógicos, igual em qualquer DPI. */
static int ler_digitacao(void) {
    LASTINPUTINFO li = { sizeof li, 0 };
    POINT c;
    if (!GetLastInputInfo(&li) || !GetCursorPos(&c)) return detector_digitacao(&g_digit, 0, 0);
    int entrada = 0, mexeu = 0;
    if (g_leitura.valida) {
        int dx = abs(c.x - g_leitura.cursor.x), dy = abs(c.y - g_leitura.cursor.y);
        UINT dpi = GetDpiForWindow(g_wnd);
        entrada = li.dwTime != g_leitura.entrada;
        mexeu = MulDiv(dx > dy ? dx : dy, 96, dpi ? (int)dpi : 96);
    }
    g_leitura.entrada = li.dwTime;
    g_leitura.cursor = c;
    g_leitura.valida = 1;
    return detector_digitacao(&g_digit, entrada, mexeu);
}

static void aplicar_digitando(int ativo) {
    if (ativo == g_digitando) return;
    g_digitando = ativo;
    pet_set_digitando(&g_pet, ativo);
    if (precisa_timer()) ligar_rapido();
    render();
    parar_rapido_se_pode();
}

/* esquece a digitação: mouse em uso (arrastou o pet), opção desligada ou pet desligado */
static void zerar_digitacao(void) {
    g_digit = (DetectorDigitacao){ 0 };
    g_leitura.valida = 0;
    aplicar_digitando(0);
}

static void tick_sensores(void) {
    if (g_reagir_musica) aplicar_musica(detector_musica(&g_det, ler_pico()));
    if (g_usar_arremesso) aplicar_digitando(ler_digitacao());
}

/* um timer de 1 s para os dois sensores; parado se nenhum está ligado ou o pet está desligado */
static void configurar_sensores(void) {
    if (!g_reagir_musica || !g_ligado) {
        soltar_medidor();
        g_det = (DetectorMusica){ 0 };
        aplicar_musica(0);
    }
    if (!g_usar_arremesso || !g_ligado) zerar_digitacao();
    if (g_ligado && (g_reagir_musica || g_usar_arremesso)) SetTimer(g_wnd, ID_SENSORES, 1000, NULL);
    else KillTimer(g_wnd, ID_SENSORES);
}

static void aplicar_sinal_claude(void) {
    int ativo = g_ligado && g_reagir_claude && contar_sessoes_ativas() > 0;
    if (ativo == g_claude_ativo) return;
    g_claude_ativo = ativo;
    pet_set_trabalhando(&g_pet, ativo);
    if (precisa_timer()) ligar_rapido();
    render();
    parar_rapido_se_pode();
}

static void tick_rapido(void) {
    g_quadros++;
    if (caindo() || bola_ativa() ? g_quadros % 3 == 0 : g_quadros % 20 == 0) atualizar_janelas();
    if (g_wbola && g_bola.est != BOLA_PEGA) {
        int parada = g_bola.est == BOLA_PARADA;
        bola_tick(&g_bola, chao_bola(), &g_telas);
        if (!parada || g_bola.est != BOLA_PARADA) render_bola();
    }
    if (cacos_ativos(&g_cacos)) {
        for (int i = 0; i < MAX_CACOS; i++) {
            Caco *c = &g_cacos.c[i];
            if (c->viva) caco_tick(c, chao_em((int)c->x + c->w / 2, (int)c->y + c->h), &g_telas);
        }
        render_cacos();
    }
    /* timer a 30 fps só por causa da bola: o pet segue no passo dele, de 10 fps */
    int passo_pet = g_rapido != TICK_QUEDA_MS || no_ar() || g_pet.est == E_PEGO || g_quadros % 3 == 0;
    if (g_pet.est == E_PEGO) {
        g_pet.ticks++;
    } else if (passo_pet) {
        Estado antes = g_pet.est;
        pet_tick(&g_pet, chao_atual(), &g_telas, rnd);
        if ((antes == E_CAINDO || antes == E_SALTO) && !caindo()) atualizar_janelas();
        if (g_wbola) pet_com_bola(&g_pet, &g_bola, &g_telas, rnd);
        if (g_claude_ativo && g_pet.ticks % 600 == 0) { g_claude_ativo = -1; aplicar_sinal_claude(); }
    }
    if (passo_pet) render();
    parar_rapido_se_pode();
    if (g_rapido) ligar_rapido();
}

/* com o timer rápido desligado, ninguém percebe a janela de baixo sumir */
static void checar_chao(void) {
    atualizar_janelas();
    pet_tick(&g_pet, chao_atual(), &g_telas, rnd);
    if (g_wbola && g_bola.est == BOLA_PARADA) bola_tick(&g_bola, chao_bola(), &g_telas);
}

/* Roda sempre (3–8 s, ou 1 s dormindo), mesmo com o timer rápido ligado: com música o rápido
   não para, e é aqui que ele decide a próxima ação. A física fica com o rápido quando ligado. */
static void tick_lento(void) {
    LASTINPUTINFO li = { sizeof li, 0 };
    GetLastInputInfo(&li);
    int ocioso = GetTickCount() - li.dwTime > OCIOSO_MS;

    if (g_pet.est == E_DORMINDO) {
        if (++g_fase_z % 5 == 0) {
            if (!ocioso && !g_dormiu_manual) pet_acordar(&g_pet);
            if (!g_rapido) checar_chao();
        }
    } else if (ocioso && g_dormir_sozinho && !g_claude_ativo && !g_musica_ativa) {
        pet_dormir(&g_pet);
    } else {
        if (!g_rapido) checar_chao();
        pet_decidir(&g_pet, &g_telas, rnd);
    }
    render();
    agendar_lento();
    if (precisa_timer()) ligar_rapido();
}

/* ---------- bandeja e menu ---------- */

/* desligado: o ícone fica cinza e meio apagado (alpha do ícone é direto, não pré-multiplicado) */
static unsigned apagar(unsigned c) {
    unsigned r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, l = (r * 30 + g * 59 + b * 11) / 100;
    l = 0x50 + l * 0x70 / 255;
    return 0xA0000000u | l << 16 | l << 8 | l;
}

static HICON criar_icone(void) {
    int s = GetSystemMetrics(SM_CXSMICON);
    int k = s / 16 > 0 ? s / 16 : 1, off = (s - 16 * k) / 2;
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = s;
    bi.bmiHeader.biHeight = -s;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    unsigned *px;
    HBITMAP cores = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&px, NULL, 0);
    memset(px, 0, (size_t)s * s * 4);
    /* corpo sem as pontas dos braços: colunas 2..17 = 16x16 */
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            char c = BICHOS[g_bicho].pose[P_PARADO].q[0][y][x + 2];
            if (c == '.') continue;
            for (int j = 0; j < k; j++)
                for (int i = 0; i < k; i++) px[(off + y * k + j) * s + off + x * k + i] = g_ligado ? cor_pet(c) : apagar(cor_pet(c));
        }
    HBITMAP mascara = CreateBitmap(s, s, 1, 1, NULL);
    ICONINFO ii = { TRUE, 0, 0, mascara, cores };
    HICON ic = CreateIconIndirect(&ii);
    DeleteObject(cores);
    DeleteObject(mascara);
    return ic;
}

static void adicionar_bandeja(void) {
    g_nid.cbSize = sizeof g_nid;
    g_nid.hWnd = g_wnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_BANDEJA;
    if (!g_nid.hIcon) g_nid.hIcon = criar_icone();
    lstrcpyW(g_nid.szTip, g_ligado ? L"Pixel Pet" : L"Pixel Pet (desligado)");
    Shell_NotifyIconW(NIM_ADD, &g_nid);
}

static void atualizar_icone(void) {
    HICON antigo = g_nid.hIcon;
    g_nid.hIcon = criar_icone();
    lstrcpyW(g_nid.szTip, g_ligado ? L"Pixel Pet" : L"Pixel Pet (desligado)");
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
    if (antigo) DestroyIcon(antigo);
}

static void trocar_bicho(int i) {
    g_bicho = i;
    salvar_config();
    atualizar_icone();
    render();
}

static void mudar_tamanho(int t) {
    g_tamanho = t;
    salvar_config();
    criar_superficie();
    pet_soltar(&g_pet, &g_telas, 0, 0);
    if (g_wbola) bola_soltar(&g_bola, &g_telas, 0, 0);
    ligar_rapido();
}

/* cai do topo da tela, do lado do pet que tiver espaço */
static void soltar_bola_perto_do_pet(void) {
    POINT c = { (LONG)g_pet.x + g_pet.w / 2, (LONG)g_pet.y + g_pet.h / 2 };
    Ret m = tela_do_ponto(c);
    float x = g_pet.x + g_pet.w + g_bola.d;
    if (x + g_bola.d > m.r) x = g_pet.x - 2 * g_bola.d;
    g_bola.x = x;
    g_bola.y = (float)m.t;
    bola_soltar(&g_bola, &g_telas, 0, 0);
    render_bola();
}

static void mostrar_bola(int sim) {
    if (sim && !g_wbola) {
        g_wbola = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
                                  L"pixel-pet-bola", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL,
                                  GetModuleHandleW(NULL), NULL);
        if (!g_wbola) return;
        bola_init(&g_bola, BOLA_T * g_esc, 0, 0);
        criar_superficie_bola();
        soltar_bola_perto_do_pet();
        ShowWindow(g_wbola, SW_SHOWNOACTIVATE);
        ligar_rapido();
    } else if (!sim && g_wbola) {
        if (g_mouse.na_bola) g_mouse.ativo = 0;
        DestroyWindow(g_wbola);
        g_wbola = NULL;
        SelectObject(g_bola_dc, g_bola_orig);
        DeleteObject(g_bola_dib);
        g_bola_dib = NULL;
        g_bola_px = NULL;
    }
    g_pet.bola = g_wbola != NULL;
    pet_com_bola(&g_pet, &g_bola, &g_telas, rnd); /* desligou no meio da corrida: para */
    render();
}

/* cai no meio da tela onde está o mouse */
static void chamar_aqui(void) {
    POINT c;
    GetCursorPos(&c);
    Ret m = tela_do_ponto(c);
    g_pet.x = (float)((m.l + m.r - g_pet.w) / 2);
    g_pet.y = (float)m.t;
    g_dormiu_manual = 0;
    pet_soltar(&g_pet, &g_telas, 0, 0);
    if (g_wbola) soltar_bola_perto_do_pet();
    ligar_rapido();
}

/* Menu escuro/claro igual ao Windows: API não documentada do uxtheme (ordinais estáveis desde o
   Windows 10 1903, a mesma do Explorer). Sem ela o menu fica claro, como sempre foi. */
typedef void (WINAPI *FnVoid)(void);
static FnVoid g_tema_atualizar, g_tema_limpar_menus;

static void seguir_tema_do_windows(void) {
    HMODULE ux = LoadLibraryExW(L"uxtheme.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!ux) return;
    typedef int (WINAPI *FnModo)(int);
    typedef BOOL (WINAPI *FnJanela)(HWND, BOOL);
    FnModo modo = (FnModo)(void *)GetProcAddress(ux, MAKEINTRESOURCEA(135));     /* SetPreferredAppMode */
    FnJanela janela = (FnJanela)(void *)GetProcAddress(ux, MAKEINTRESOURCEA(133)); /* AllowDarkModeForWindow */
    g_tema_atualizar = (FnVoid)(void *)GetProcAddress(ux, MAKEINTRESOURCEA(104));   /* RefreshImmersiveColorPolicyState */
    g_tema_limpar_menus = (FnVoid)(void *)GetProcAddress(ux, MAKEINTRESOURCEA(136)); /* FlushMenuThemes */
    if (modo) modo(1); /* AllowDark: segue o tema do sistema */
    if (janela) janela(g_wnd, TRUE);
    if (g_tema_atualizar) g_tema_atualizar();
    if (g_tema_limpar_menus) g_tema_limpar_menus();
}

static void tema_mudou(void) {
    if (g_tema_atualizar) g_tema_atualizar();
    if (g_tema_limpar_menus) g_tema_limpar_menus();
}

static void aplicar_acoes(void) {
    g_pet.andar = g_usar_andar;
    g_pet.escalar = g_usar_escalar;
    g_pet.dancar = g_usar_dancar;
    g_pet.plataformas = g_usar_plat;
    g_pet.arremessar = g_usar_arremesso;
    salvar_config();
}

/* sinal do Claude, sensores, bola e timers: no começo e ao Ligar */
static void acordar_tudo(void) {
    g_claude_ativo = -1;
    aplicar_sinal_claude();
    configurar_sensores();
    if (g_usar_bola && !g_wbola) mostrar_bola(1);
    agendar_lento();
    ligar_rapido();
}

/* Desligar: some tudo (pet com o balão, bola, tábuas, cacos e cesta), param os timers e os sensores,
   o processo segue vivo só com o ícone cinza. As tábuas que você criou voltam no Ligar. */
static void desligar(void) {
    if (g_mouse.ativo) {
        g_mouse.ativo = 0;
        g_mouse.na_uplat = -1;
        ReleaseCapture();
    }
    mostrar_bola(0);
    g_ligado = 0;
    salvar_config();
    pet_desligar(&g_pet);
    g_claude_ativo = 0;
    configurar_sensores();
    KillTimer(g_wnd, ID_RAPIDO);
    KillTimer(g_wnd, ID_LENTO);
    g_rapido = 0;
    g_cacos = (Cacos){ 0 };
    render_cacos();
    render(); /* desligado: só esconde tábuas e cesta */
    ShowWindow(g_wnd, SW_HIDE);
    atualizar_icone();
}

/* Ligar: volta de onde estava, caindo até o chão de agora; se nunca apareceu (abriu desligado),
   cai no meio da tela do mouse */
static void ligar(void) {
    g_ligado = 1;
    salvar_config();
    atualizar_telas();
    atualizar_janelas();
    g_dormiu_manual = 0;
    pet_ligar(&g_pet, &g_telas);
    if (!g_apareceu) chamar_aqui();
    g_apareceu = 1;
    render();
    ShowWindow(g_wnd, SW_SHOWNOACTIVATE);
    atualizar_icone();
    acordar_tudo();
}

static void abrir_menu(void) {
    HMENU m = CreatePopupMenu(), tam = CreatePopupMenu(), acoes = CreatePopupMenu(), bichos = CreatePopupMenu();
    int dormindo = g_pet.est == E_DORMINDO;
    AppendMenuW(m, MF_STRING, IDM_LIGAR, g_ligado ? L"Desligar" : L"Ligar");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    if (!g_ligado) goto fim; /* desligado: só Ligar e Fechar */
    AppendMenuW(m, MF_STRING, IDM_DORMIR, dormindo ? L"Acordar" : L"Dormir");
    AppendMenuW(m, MF_STRING, IDM_CHAMAR, L"Chamar aqui");
    AppendMenuW(m, MF_STRING, IDM_CRIAR_PLAT, L"Criar plataforma");
    AppendMenuW(tam, MF_STRING | (g_tamanho == 3 ? MF_CHECKED : 0), IDM_TAM_P, L"Pequeno");
    AppendMenuW(tam, MF_STRING | (g_tamanho == 4 ? MF_CHECKED : 0), IDM_TAM_M, L"M\x00e9" L"dio");
    AppendMenuW(tam, MF_STRING | (g_tamanho == 5 ? MF_CHECKED : 0), IDM_TAM_G, L"Grande");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)tam, L"Tamanho");
    for (int i = 0; i < N_BICHOS; i++)
        AppendMenuW(bichos, MF_STRING | (g_bicho == i ? MF_CHECKED : 0), IDM_BICHO0 + i, BICHOS[i].nome);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)bichos, L"Bichinho");
    AppendMenuW(acoes, MF_STRING | (g_usar_andar ? MF_CHECKED : 0), IDM_ANDAR, L"Andar");
    AppendMenuW(acoes, MF_STRING | (g_usar_escalar ? MF_CHECKED : 0), IDM_ESCALAR, L"Escalar a borda");
    AppendMenuW(acoes, MF_STRING | (g_usar_plat ? MF_CHECKED : 0), IDM_PLAT, L"Plataformas");
    AppendMenuW(acoes, MF_STRING | (g_usar_bola ? MF_CHECKED : 0), IDM_BOLA, L"Bola");
    AppendMenuW(acoes, MF_STRING | (g_usar_dancar ? MF_CHECKED : 0), IDM_DANCAR, L"Dan\x00e7" L"ar com m\x00fasica");
    AppendMenuW(acoes, MF_STRING | (g_dormir_sozinho ? MF_CHECKED : 0), IDM_DORMIR_SOZINHO, L"Dormir sozinho (5 min sem uso)");
    AppendMenuW(acoes, MF_SEPARATOR, 0, NULL);
    AppendMenuW(acoes, MF_STRING | (g_reagir_claude ? MF_CHECKED : 0), IDM_CLAUDE, L"Reagir ao Claude Code");
    AppendMenuW(acoes, MF_STRING | (g_reagir_musica ? MF_CHECKED : 0), IDM_MUSICA, L"Reagir a m\x00fasica");
    AppendMenuW(acoes, MF_STRING | (g_usar_arremesso ? MF_CHECKED : 0), IDM_ARREMESSAR, L"Arremessar enquanto digito");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)acoes, L"A\x00e7\x00f5" L"es autom\x00e1ticas");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
fim:
    AppendMenuW(m, MF_STRING, IDM_FECHAR, L"Fechar");

    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(g_wnd); /* sem isso o menu não fecha ao clicar fora */
    int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, g_wnd, NULL);
    PostMessageW(g_wnd, WM_NULL, 0, 0);
    DestroyMenu(m);
    if (!g_ligado) { DestroyMenu(tam); DestroyMenu(acoes); DestroyMenu(bichos); } /* não entraram no menu */

    switch (id) {
    case IDM_LIGAR:
        if (g_ligado) desligar();
        else ligar();
        break;
    case IDM_DORMIR:
        if (dormindo) { g_dormiu_manual = 0; pet_acordar(&g_pet); }
        else { g_dormiu_manual = 1; pet_dormir(&g_pet); }
        render();
        if (precisa_timer()) ligar_rapido();
        else { KillTimer(g_wnd, ID_RAPIDO); g_rapido = 0; agendar_lento(); }
        break;
    case IDM_CHAMAR: chamar_aqui(); break;
    case IDM_CRIAR_PLAT:
        /* pela bandeja o cursor está na barra de tarefas: colada no chão a tábua não serviria */
        if (tela_em(&g_telas, pt.x, pt.y) < 0) {
            pt.x = (LONG)g_pet.x + g_pet.w / 2;
            pt.y = (LONG)g_pet.y - g_pet.h;
        }
        plat_criar(&g_uplat, pt.x, pt.y, &g_pet, &g_telas);
        render();
        ligar_rapido();
        break;
    case IDM_TAM_P: mudar_tamanho(3); break;
    case IDM_TAM_M: mudar_tamanho(4); break;
    case IDM_TAM_G: mudar_tamanho(5); break;
    case IDM_CLAUDE:
        g_reagir_claude = !g_reagir_claude;
        salvar_config();
        g_claude_ativo = -1;
        aplicar_sinal_claude();
        break;
    case IDM_MUSICA:
        g_reagir_musica = !g_reagir_musica;
        salvar_config();
        configurar_sensores();
        break;
    case IDM_ARREMESSAR:
        g_usar_arremesso = !g_usar_arremesso;
        aplicar_acoes();
        configurar_sensores(); /* desligado no meio: ele termina o arremesso no próximo toque no chão */
        ligar_rapido();
        break;
    case IDM_BOLA:
        g_usar_bola = !g_usar_bola;
        salvar_config();
        mostrar_bola(g_usar_bola);
        break;
    case IDM_PLAT:
        g_usar_plat = !g_usar_plat;
        salvar_config();
        g_pet.plataformas = g_usar_plat;
        if (!g_usar_plat) escada_encerrar(&g_pet);
        render();
        break;
    case IDM_ANDAR: g_usar_andar = !g_usar_andar; aplicar_acoes(); break;
    case IDM_ESCALAR: g_usar_escalar = !g_usar_escalar; aplicar_acoes(); break;
    case IDM_DANCAR: g_usar_dancar = !g_usar_dancar; aplicar_acoes(); break;
    case IDM_DORMIR_SOZINHO: g_dormir_sozinho = !g_dormir_sozinho; aplicar_acoes(); break;
    case IDM_FECHAR: DestroyWindow(g_wnd); break;
    default:
        if (id >= IDM_BICHO0 && id < IDM_BICHO0 + N_BICHOS) trocar_bicho(id - IDM_BICHO0);
        break;
    }
}

/* ---------- janela ---------- */

static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_TIMER:
        if (!g_ligado) { KillTimer(h, w); return 0; } /* algum que já estava na fila */
        if (w == ID_RAPIDO) tick_rapido();
        else if (w == ID_LENTO) tick_lento();
        else if (w == ID_SENSORES) tick_sensores();
        return 0;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_LBUTTONDOWN:
        if (indice_plataforma(h) >= 0) {
            quebrar_tabua(&g_pet.escada.r[indice_plataforma(h)]);
            pet_plataforma_clicada(&g_pet, indice_plataforma(h));
            render();
            ligar_rapido();
            return 0;
        }
        SetCapture(h);
        GetCursorPos(&g_mouse.inicio);
        g_mouse.ativo = 1;
        g_mouse.arrastando = 0;
        g_mouse.n = 0;
        g_mouse.na_bola = h == g_wbola;
        g_mouse.na_uplat = indice_plat_usuario(h);
        if (g_mouse.na_uplat >= 0) {
            g_mouse.off.x = g_mouse.inicio.x - g_uplat.r[g_mouse.na_uplat].l;
            g_mouse.off.y = g_mouse.inicio.y - g_uplat.r[g_mouse.na_uplat].t;
            return 0;
        }
        g_mouse.off.x = g_mouse.inicio.x - (LONG)(g_mouse.na_bola ? g_bola.x : g_pet.x);
        g_mouse.off.y = g_mouse.inicio.y - (LONG)(g_mouse.na_bola ? g_bola.y : g_pet.y);
        return 0;
    case WM_MOUSEMOVE:
        if (g_mouse.ativo) {
            POINT c;
            GetCursorPos(&c);
            int passou = abs(c.x - g_mouse.inicio.x) > 4 || abs(c.y - g_mouse.inicio.y) > 4;
            if (g_mouse.na_uplat >= 0) {
                if (passou) g_mouse.arrastando = 1;
                if (g_mouse.arrastando) {
                    plat_mover(&g_uplat, g_mouse.na_uplat, c.x - g_mouse.off.x, c.y - g_mouse.off.y, &g_telas, &g_pet);
                    render();
                }
                return 0;
            }
            if (!g_mouse.arrastando && passou) {
                g_mouse.arrastando = 1;
                if (g_mouse.na_bola) bola_pegar(&g_bola);
                else { g_dormiu_manual = 0; pet_pegar(&g_pet); }
                zerar_digitacao(); /* arrastando com o mouse: não está digitando */
                ligar_rapido();
            }
            if (g_mouse.arrastando) {
                registrar_amostra(c);
                if (g_mouse.na_bola) {
                    g_bola.x = (float)(c.x - g_mouse.off.x);
                    g_bola.y = (float)(c.y - g_mouse.off.y);
                    render_bola();
                } else {
                    g_pet.x = (float)(c.x - g_mouse.off.x);
                    g_pet.y = (float)(c.y - g_mouse.off.y);
                    render();
                }
            }
        }
        return 0;
    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
        if (g_mouse.ativo) {
            int arrastou = g_mouse.arrastando;
            g_mouse.ativo = 0;
            g_mouse.arrastando = 0;
            if (m == WM_LBUTTONUP) ReleaseCapture();
            if (g_mouse.na_uplat >= 0) {
                /* clique sem arrastar quebra; se o pet estava em cima, o rápido faz ele cair */
                if (!arrastou && m == WM_LBUTTONUP) {
                    quebrar_tabua(&g_uplat.r[g_mouse.na_uplat]);
                    plat_remover(&g_uplat, g_mouse.na_uplat);
                }
                g_mouse.na_uplat = -1;
                render();
                ligar_rapido();
                return 0;
            }
            float vx = 0, vy = 0;
            if (arrastou) {
                velocidade_soltura(&vx, &vy);
                atualizar_janelas();
            }
            if (g_mouse.na_bola) {
                if (!g_wbola) return 0;
                /* clique sem arrastar dá um toquinho pra cima */
                if (!arrastou) { vx = (rnd() & 1) ? 4.0f : -4.0f; vy = -14; }
                if (arrastou || m == WM_LBUTTONUP) {
                    bola_soltar(&g_bola, &g_telas, vx, vy);
                    g_dormiu_manual = 0;
                    pet_chamar_pra_bola(&g_pet, rnd);
                    render();
                }
                render_bola();
            } else {
                if (arrastou) pet_soltar(&g_pet, &g_telas, vx, vy);
                else if (m == WM_LBUTTONUP) { g_dormiu_manual = 0; pet_clique(&g_pet, rnd); }
                render();
            }
            ligar_rapido();
        }
        return 0;
    case WM_RBUTTONUP:
        abrir_menu();
        return 0;
    case WM_BANDEJA:
        if (LOWORD(l) == WM_RBUTTONUP || LOWORD(l) == WM_LBUTTONUP) abrir_menu();
        return 0;
    case WM_DPICHANGED:
        if (h != g_wnd) return 0; /* bola e plataformas seguem a escala do pet */
        criar_superficie();
        render();
        ligar_rapido(); /* a tábua embaixo dele pode ter sumido */
        return 0;
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
        if (h == g_wnd && m == WM_SETTINGCHANGE && l && lstrcmpW((LPCWSTR)l, L"ImmersiveColorSet") == 0) tema_mudou();
        if (h == g_wnd && (m == WM_DISPLAYCHANGE || w == SPI_SETWORKAREA)) {
            atualizar_telas();
            if (!g_ligado) return 0; /* o Ligar solta ele nas telas de então */
            pet_soltar(&g_pet, &g_telas, 0, 0);
            if (g_wbola) bola_soltar(&g_bola, &g_telas, 0, 0);
            ligar_rapido();
        }
        return 0;
    case WM_DESTROY:
        if (h != g_wnd) return 0;
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        PostQuitMessage(0);
        return 0;
    }
    if (m == g_msg_taskbar && m) {
        adicionar_bandeja(); /* Explorer reiniciou */
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    (void)prev; (void)show;
    /* qualquer "--hook ..." termina aqui: nunca abrir o pet a partir de um hook */
    if (strncmp(cmd, "--hook", 6) == 0 && (cmd[6] == 0 || cmd[6] == ' ')) return modo_hook(cmd + 6);

    HANDLE mutex = CreateMutexW(NULL, TRUE, L"Local\\pixel-pet");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    g_semente = GetTickCount() | 1;
    montar_caminhos();
    ler_config();
    atualizar_telas();

    WNDCLASSW wc = { 0 };
    wc.lpfnWndProc = wndproc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(NULL, IDC_HAND);
    wc.lpszClassName = L"pixel-pet";
    RegisterClassW(&wc);
    wc.lpszClassName = L"pixel-pet-bola";
    RegisterClassW(&wc);
    wc.lpszClassName = L"pixel-pet-plat";
    RegisterClassW(&wc);
    wc.lpszClassName = L"pixel-pet-cesta";
    RegisterClassW(&wc);
    wc.lpszClassName = L"pixel-pet";
    g_wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
                            wc.lpszClassName, L"Pixel Pet", WS_POPUP, 0, 0, 1, 1, NULL, NULL, inst, NULL);
    g_msg_taskbar = RegisterWindowMessageW(L"TaskbarCreated");

    pet_init(&g_pet, SPR_W, SPR_H, 0, 0);
    g_pet.chao_em = chao_em; /* a cesta só aparece onde o chão continua embaixo dela */
    aplicar_acoes();
    criar_superficie();
    if (g_ligado) {
        atualizar_janelas();
        chamar_aqui(); /* entra caindo do topo, na tela do mouse */
        g_apareceu = 1;
        render();
        ShowWindow(g_wnd, SW_SHOWNOACTIVATE);
    } else {
        pet_desligar(&g_pet); /* salvo desligado: só o ícone cinza, até o Ligar */
    }
    seguir_tema_do_windows();
    adicionar_bandeja();
    if (g_ligado) acordar_tudo();

    HANDLE vigia = FindFirstChangeNotificationW(g_dir_ativo, FALSE,
                                                FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE);
    int n = vigia != INVALID_HANDLE_VALUE ? 1 : 0;
    MSG msg;
    for (;;) {
        DWORD r = MsgWaitForMultipleObjects(n, &vigia, FALSE, INFINITE, QS_ALLINPUT);
        if (n && r == WAIT_OBJECT_0) {
            aplicar_sinal_claude();
            FindNextChangeNotification(vigia);
            continue;
        }
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                if (n) FindCloseChangeNotification(vigia);
                ReleaseMutex(mutex);
                return 0;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
}

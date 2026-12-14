#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <mmdeviceapi.h>
#include <tlhelp32.h>
#include <bcrypt.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "pet.h"
#include "bomba.h"
#include "rede_cli.h"
#include "rede_srv.h"
#include "sprites.h"
#include "bichos.h"
#include "hd.h"
_Static_assert(HD_N_POSES == N_POSES && HD_SPR_W == SPR_W && HD_SPR_H == SPR_H && HD_P_PARADO == P_PARADO, "hd.h dessincronizado");
#include "versao.h"
#include "atualizar.h"

#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((DPI_AWARENESS_CONTEXT)-4)
#endif

/* ID_SENSORES: 1x por segundo, música e digitação (era o timer só do áudio) */
enum { ID_RAPIDO = 1, ID_LENTO = 2, ID_SENSORES = 3, ID_REDE = 4, ID_JOGO = 5, ID_SOLO = 6 };
enum { IDM_DORMIR = 100, IDM_CHAMAR, IDM_TAM_P, IDM_TAM_M, IDM_TAM_G, IDM_CLAUDE, IDM_MUSICA, IDM_BOLA, IDM_PLAT, IDM_ANDAR, IDM_ESCALAR,
       IDM_DANCAR, IDM_DORMIR_SOZINHO, IDM_CRIAR_PLAT, IDM_JOGO, IDM_SOLO, IDM_REDE_SALA, IDM_REDE_CRIAR, IDM_REDE_ENTRAR, IDM_REDE_SAIR, IDM_ATUALIZAR, IDM_FECHAR,
       IDM_ARREMESSAR, IDM_LIGAR,
       IDM_LUTAR = 124, /* Lutar agora: também por WM_COMMAND de fora, na janela principal (classe pixel-pet) */
       IDM_WAKANDA = 125, /* Chegada em Wakanda: idem */
       IDM_MARTELO = 126, /* Cena do martelo: idem */
       IDM_VOLEI, IDM_BUSCAR_ATUALIZACAO,
       IDM_EXTRA0 = 400, /* 400 + 32 * (extra - 1) + (0 = desligado, 1 + bicho) */
       IDM_BICHO0 = 200 };
#define WM_BANDEJA      (WM_APP + 1)
#define WM_REDE         (WM_APP + 2)
#define TICK_MS         100
#define TICK_QUEDA_MS   33
#define OCIOSO_MS       (5 * 60 * 1000)
#define AVISO_TICKS     70 /* ~7 s de balão a 10 fps */
#define VALIDADE_SINAL  (15ULL * 60 * 10000000) /* 15 min em unidades de FILETIME */
#define MAX_JANELAS     256

static HWND g_wnd, g_wbola;
static HANDLE g_mutex;
/* pets extras: processos filhos (--extra N, N = 1 ou 2), cada um com mutex e config-N.ini próprios */
static int g_extra;      /* 0 = pet principal; 1..2 = este processo é um extra */
static HANDLE g_pai;     /* no extra: o principal, pra fechar junto */
static HANDLE g_filho[3]; /* no principal: os extras em execução */
static Pet g_pet;
static Bola g_bola;
static int g_usar_bola, g_usar_volei, g_usar_plat = 1, g_quadros; /* volei: a bola ligada é a de vôlei */
static int g_usar_andar = 1, g_usar_escalar = 1, g_usar_dancar = 1, g_dormir_sozinho = 1;
static int g_bicho; /* índice em BICHOS[] */
static char g_relay[256]; /* [rede] relay no config.ini */
static const WCHAR *g_aviso_txt;  /* o balão do pensando diz isso em vez do texto do bicho */
static const WCHAR *g_aviso_pend; /* aviso esperando o pet ficar à toa */
static int g_aviso_dado;     /* já avisou nesta execução */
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
static HWND g_wraio; /* janela do raio (bicho com ACAO_RAIO), no mesmo padrão da cesta */
static HDC g_raio_dc;
static HBITMAP g_raio_dib;
static HGDIOBJ g_raio_orig;
static unsigned *g_raio_px;
static HWND g_wluta; /* janela da luta com o Tór (ACAO_RAIO); a DIB e o DC só existem durante a cena */
static HDC g_luta_dc;
static HBITMAP g_luta_dib;
static HGDIOBJ g_luta_orig;
static unsigned *g_luta_px;
static int g_luta_dw, g_luta_dh, g_luta_w, g_luta_h; /* tamanho da DIB; parte usada neste quadro */
static Ret g_luta_ret;                               /* onde a janela está na tela */
/* raios do céu na investida: janela do tamanho da área de trabalho inteira, com a DIB, o DC, a grade do
   pet.c e, por coluna da grade, as linhas pintadas no desenho que está na tela (pra apagar só elas) */
static HWND g_wtrovao;
static HDC g_trovao_dc;
static HBITMAP g_trovao_dib;
static HGDIOBJ g_trovao_orig;
static unsigned *g_trovao_px;
static char *g_trovao_grade;
static int (*g_trovao_sujo)[2];
static int g_trovao_gw, g_trovao_gh, g_trovao_w, g_trovao_h, g_trovao_troca, g_trovao_falhou;
static double g_trovao_quando; /* quando o desenho atual foi pra tela (ms) */
static Ret g_trovao_ret;
/* rede de segurança da luta (vigiar_luta): quando a cena começou (0 = fora dela), última conferência,
   conferências seguidas com a janela da luta viva sem cena, e o último tick do timer rápido (pro log) */
static DWORD g_luta_desde, g_vigia_luta, g_ultimo_rapido;
static int g_luta_sem_cena;
/* Chegada em Wakanda: uma janela por ator (Grut, Tór, Roque) e a do feixe, criadas na cena e destruídas no fim
   (ou num aborto). Os atores pintam numa DIB só (a grade dos efeitos, LUTA_GW x LUTA_GH pixels do sprite), uma
   vez cada, antes do UpdateLayeredWindow de cada janela; o feixe tem a DIB e a grade dele. A rede de segurança
   conta o tempo da cena (g_wk_desde) e as conferências com janela da cena viva fora dela. */
static HWND g_wwk[N_WKA], g_wfeixe;
static HDC g_wk_dc, g_feixe_dc;
static HBITMAP g_wk_dib, g_feixe_dib;
static HGDIOBJ g_wk_orig, g_feixe_orig;
static unsigned *g_wk_px, *g_feixe_px;
static int g_wk_dw, g_wk_dh, g_feixe_gw, g_feixe_gh, g_feixe_falhou;
static char *g_feixe_grade;
static Ret g_wk_ret[N_WKA], g_feixe_ret;
static DWORD g_wk_desde;
static int g_wk_sem_cena;
/* Cena do martelo: uma janela por ator (portal, Tór, Tanus, Capitão e martelo, de baixo pra cima), criadas no
   começo da cena e destruídas no fim (ou num aborto); o feixe da saída é a janela do feixe da Wakanda. Os
   atores pintam numa DIB só, que cresce até o maior (o Tór com o balão), uma vez cada, antes do
   UpdateLayeredWindow de cada janela. A rede de segurança conta o tempo da cena (g_mt_desde) e as conferências
   com janela dela viva fora dela. */
static HWND g_wmt[N_MTA];
static HDC g_mt_dc;
static HBITMAP g_mt_dib;
static HGDIOBJ g_mt_orig;
static unsigned *g_mt_px;
static int g_mt_dw, g_mt_dh, g_mt_balao; /* tamanho da DIB; o balão do Tór foi pintado no último quadro */
static Ret g_mt_ret[N_MTA];
static DWORD g_mt_desde;
static int g_mt_sem_cena;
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
static WCHAR g_dir_cfg[MAX_PATH], g_ini[MAX_PATH], g_dir_ativo[MAX_PATH], g_dir_sessoes[MAX_PATH];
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

static unsigned cor_volei(char c) {
    for (int i = 0; i < NQ(PALETA_VOLEI); i++)
        if (PALETA_VOLEI[i].c == c) return 0xFF000000u | PALETA_VOLEI[i].rgb;
    return cor(c);
}

/* pet e ícone: paleta do bicho; fone e notebook caem na PALETA */
static int g_bicho_cor = -1; /* paleta do pet de um colega enquanto ele é desenhado; -1 = o meu */
static unsigned cor_pet(char c) {
    const Bicho *b = &BICHOS[g_bicho_cor >= 0 ? g_bicho_cor : g_bicho];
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
    if (g_extra) wsprintfW(g_ini, L"%s\\config-%d.ini", g_dir_cfg, g_extra);
    else wsprintfW(g_ini, L"%s\\config.ini", g_dir_cfg);
    wsprintfW(g_dir_ativo, L"%s\\ativo", g_dir_cfg);
    CreateDirectoryW(g_dir_cfg, NULL);
    CreateDirectoryW(g_dir_ativo, NULL);

    /* só leitura: a pasta é do Claude Code, o pet nunca cria nada lá */
    DWORD n = GetEnvironmentVariableW(L"CLAUDE_CONFIG_DIR", base, MAX_PATH);
    if (n > 0 && n < MAX_PATH) wsprintfW(g_dir_sessoes, L"%s\\sessions", base);
    else if ((n = GetEnvironmentVariableW(L"USERPROFILE", base, MAX_PATH)) > 0 && n < MAX_PATH)
        wsprintfW(g_dir_sessoes, L"%s\\.claude\\sessions", base);
}

static void ler_config(void) {
    g_tamanho = GetPrivateProfileIntW(L"pet", L"tamanho", 4, g_ini);
    if (g_tamanho < 3 || g_tamanho > 5) g_tamanho = 4;
    g_reagir_claude = GetPrivateProfileIntW(L"pet", L"claude", 1, g_ini) != 0;
    g_reagir_musica = GetPrivateProfileIntW(L"pet", L"musica", 1, g_ini) != 0;
    g_usar_bola = GetPrivateProfileIntW(L"pet", L"bola", 0, g_ini) != 0;
    g_usar_volei = GetPrivateProfileIntW(L"pet", L"volei", 0, g_ini) != 0;
    g_usar_plat = GetPrivateProfileIntW(L"pet", L"plataformas", 1, g_ini) != 0;
    g_usar_andar = GetPrivateProfileIntW(L"pet", L"andar", 1, g_ini) != 0;
    g_usar_escalar = GetPrivateProfileIntW(L"pet", L"escalar", 1, g_ini) != 0;
    g_usar_dancar = GetPrivateProfileIntW(L"pet", L"dancar", 1, g_ini) != 0;
    g_dormir_sozinho = GetPrivateProfileIntW(L"pet", L"dormir_sozinho", 1, g_ini) != 0;
    g_usar_arremesso = GetPrivateProfileIntW(L"pet", L"arremessar", 1, g_ini) != 0;
    g_ligado = GetPrivateProfileIntW(L"pet", L"ligado", 1, g_ini) != 0;
    WCHAR relay[256];
    GetPrivateProfileStringW(L"rede", L"relay", L"ws://127.0.0.1:8080", relay, 256, g_ini);
    if (!WideCharToMultiByte(CP_UTF8, 0, relay, -1, g_relay, sizeof g_relay, NULL, NULL)) lstrcpyA(g_relay, "ws://127.0.0.1:8080");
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
    WritePrivateProfileStringW(L"pet", L"volei", g_usar_volei ? L"1" : L"0", g_ini);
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

/* sobe a árvore de processos até o claude.exe ou codex.exe dono do hook; 0 se não achar (ex.: instalação via node) */
static DWORD pid_do_agente(void) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    DWORD alvo = GetCurrentProcessId(), achado = 0;
    for (int nivel = 0; nivel < 8 && alvo && !achado; nivel++) {
        PROCESSENTRY32W pe = { .dwSize = sizeof pe };
        DWORD pai = 0;
        for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe)) {
            if (pe.th32ProcessID != alvo) continue;
            if (nivel > 0 && (lstrcmpiW(pe.szExeFile, L"claude.exe") == 0 || lstrcmpiW(pe.szExeFile, L"codex.exe") == 0)) achado = alvo;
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

/* o início do processo tem que bater: pid reciclado por outro programa não conta */
static int processo_e_o_mesmo(DWORD pid, ULONGLONG inicio) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return GetLastError() == ERROR_ACCESS_DENIED;
    FILETIME criado, fim, kernel, usuario;
    DWORD codigo = 0;
    int ok = GetProcessTimes(h, &criado, &fim, &kernel, &usuario) && GetExitCodeProcess(h, &codigo) && codigo == STILL_ACTIVE;
    CloseHandle(h);
    if (!ok) return 0;
    return !inicio || (((ULONGLONG)criado.dwHighDateTime << 32) | criado.dwLowDateTime) == inicio;
}

static int ler_sessao_claude(const WCHAR *arq, SessaoClaude *out) {
    char txt[8192];
    DWORD lidos = 0;
    HANDLE f = CreateFileW(arq, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    int ok = ReadFile(f, txt, sizeof txt - 1, &lidos, NULL);
    CloseHandle(f);
    if (!ok) return 0;
    txt[lidos] = 0;
    return sessao_claude_ler(txt, out);
}

/* estado que o próprio Claude Code grava: 1 ocupado, 0 ocioso, -1 sem registro de processo vivo (aí vale o hook) */
static int status_sessao_claude(DWORD pid) {
    WCHAR arq[MAX_PATH];
    SessaoClaude sc;
    if (!pid || !g_dir_sessoes[0]) return -1;
    wsprintfW(arq, L"%s\\%lu.json", g_dir_sessoes, pid);
    if (!ler_sessao_claude(arq, &sc) || sc.pid != pid || !processo_e_o_mesmo(pid, sc.inicio)) return -1;
    return sc.ocupado;
}

/* acha o Claude sozinho: qualquer sessão viva marcada como ocupada, sem hook nenhum */
static int contar_sessoes_ocupadas(void) {
    WCHAR padrao[MAX_PATH], arq[MAX_PATH];
    WIN32_FIND_DATAW fd;
    if (!g_dir_sessoes[0]) return 0;
    wsprintfW(padrao, L"%s\\*.json", g_dir_sessoes);
    HANDLE h = FindFirstFileW(padrao, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int n = 0;
    do {
        SessaoClaude sc;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        wsprintfW(arq, L"%s\\%s", g_dir_sessoes, fd.cFileName);
        if (ler_sessao_claude(arq, &sc) && sc.ocupado && processo_e_o_mesmo(sc.pid, sc.inicio)) n++;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return n;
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
            WriteFile(f, txt, (DWORD)wsprintfA(txt, "%lu", pid_do_agente()), &escritos, NULL);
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
        if (status_sessao_claude(pid) >= 0) continue; /* o registro do Claude manda mais que o hook (Esc não roda Stop) */
        n++;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return n + contar_sessoes_ocupadas();
}

/* ---------- área, janelas e superfície ---------- */

/* dpi de um monitor (GetDpiForMonitor do shcore, carregado na primeira vez); 0 = não deu pra saber */
typedef HRESULT (WINAPI *FnDpiMonitor)(HMONITOR, int, UINT *, UINT *);
static int dpi_do_monitor(HMONITOR mon) {
    static FnDpiMonitor fn;
    static int carregou;
    if (!carregou) {
        carregou = 1;
        HMODULE sh = LoadLibraryExW(L"shcore.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (sh) fn = (FnDpiMonitor)(void *)GetProcAddress(sh, "GetDpiForMonitor");
    }
    UINT x = 0, y = 0;
    return fn && fn(mon, 0 /* MDT_EFFECTIVE_DPI */, &x, &y) == S_OK ? (int)x : 0;
}

static BOOL CALLBACK enum_monitor(HMONITOR mon, HDC dc, LPRECT r, LPARAM l) {
    (void)dc; (void)r; (void)l;
    MONITORINFO mi = { .cbSize = sizeof mi };
    if (g_telas.n < MAX_TELAS && GetMonitorInfoW(mon, &mi)) {
        g_telas.dpi[g_telas.n] = dpi_do_monitor(mon); /* dpi diferente entre os monitores: o Tór não atravessa */
        g_telas.r[g_telas.n++] = (Ret){ mi.rcWork.left, mi.rcWork.top, mi.rcWork.right, mi.rcWork.bottom };
    }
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
    WCHAR classe[16];
    if (GetClassNameW(h, classe, 16) && wcsncmp(classe, L"pixel-pet", 9) == 0) return TRUE; /* janelas de outro pet não são chão */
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
    return chao_em((int)g_bola.x + g_bola.d / 2, (int)g_bola.y + g_bola.d);
}

static int a_30fps(void) { return pet_30fps(&g_pet); } /* no ar (inclui o voo do arremesso) ou com o raio voando */
/* o chão pode mudar (no voo também: ele desce até o que estiver embaixo) */
static int caindo(void) { return g_pet.est == E_CAINDO || g_pet.est == E_SALTO || g_pet.est == E_VOANDO || g_pet.est == E_SAQUE; }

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
static void papel_generico(int papel, int *pose, int *qi, int *giro) {
    *pose = P_PARADO;
    *qi = 0;
    *giro = 0;
    if (papel >= ARQ_GIRO && papel < ARQ_GIRO + 4) {
        *pose = P_CAINDO;
        *giro = papel - ARQ_GIRO;
    } else if (papel == ARQ_MIRA || papel == ARQ_POUSO) {
        *pose = P_POUSO;
    } else if (papel == ARQ_SOBE) {
        *pose = P_PULO;
        *qi = 2;
    } else if (papel == ARQ_FESTA || papel == ARQ_FESTA + 1) {
        *pose = P_ACENO;
        *qi = papel - ARQ_FESTA;
    } else if (papel == ARQ_ERROU) {
        *pose = P_SENTADO;
    }
}

/* centrado: em cima da cabeça (bordão do raio); senão começa em x e, sem espaço à direita na tela, vai
   pro lado esquerdo da cabeça (pensando) */
static void desenhar_balao(const WCHAR *txt, int x, int y_base, int centrado) {
    HGDIOBJ fonte_antiga = SelectObject(g_memdc, g_fonte);
    int pad = g_esc * 2, maxw = g_ml - pad * 2;
    WCHAR linhas[6][80];
    int ini[6], tam[6], nl = 0, largura = 0, alt = 0;
    int n = lstrlenW(txt), i0 = 0;
    while (i0 < n && nl < 6) {
        int fim = i0, melhor = -1;
        for (;;) {
            while (fim < n && txt[fim] != L' ') fim++;
            SIZE t;
            GetTextExtentPoint32W(g_memdc, txt + i0, fim - i0, &t);
            if (t.cx > maxw && melhor >= 0) break;
            melhor = fim;
            alt = t.cy;
            if (t.cx > largura) largura = t.cx;
            if (fim >= n) break;
            fim++;
        }
        ini[nl] = i0;
        tam[nl] = melhor - i0 < 79 ? melhor - i0 : 79;
        lstrcpynW(linhas[nl], txt + i0, tam[nl] + 1);
        nl++;
        i0 = melhor + 1;
    }
    int bw = largura + pad * 2, bh = alt * nl + pad;
    POINT cabeca = { (LONG)g_pet.x + g_pet.w / 2, (LONG)g_pet.y };
    if (centrado) {
        x = g_ml + g_pet.w / 2 - bw / 2;
        if (x + bw > g_ww) x = g_ww - bw;
        if (x < 0) x = 0;
    } else if (g_pet.x + g_pet.w + bw > tela_do_ponto(cabeca).r) {
        x = g_ml - bw + g_esc * 2;
    }
    if (!centrado) x = x + bw > g_ww ? g_ww - bw : x;
    if (x < 0) x = 0;
    /* uma linha sobe da base; com mais, o topo fica e o balão cresce pra baixo */
    int y = y_base - (alt + pad);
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
    for (int k = 0; k < nl; k++) TextOutW(g_memdc, x + pad, y + pad / 2 + k * alt, linhas[k], lstrlenW(linhas[k]));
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

static void soltar_dib_raio(void) {
    if (g_wraio) { DestroyWindow(g_wraio); g_wraio = NULL; }
    if (g_raio_dib) {
        SelectObject(g_raio_dc, g_raio_orig);
        DeleteObject(g_raio_dib);
        g_raio_dib = NULL;
    }
    g_raio_px = NULL;
}

/* O raio também tem janela própria, criada quando a bola aparece na mão e destruída depois da
   explosão, no padrão da cesta: clique passa, sem foco, fora da lista de chão e acima do pet (a bola
   cobre a palma). A grade vem do pet.c já desenhada, atirando pra direita; virado pra esquerda, espelha.
   Muda a cada tick, então é redesenhada sempre; a DIB tem o tamanho do maior raio. */
static void sincronizar_raio(void) {
    if (!g_ligado || !pet_raio_visivel(&g_pet)) {
        if (g_wraio) { DestroyWindow(g_wraio); g_wraio = NULL; }
        return;
    }
    int dw = RAIO_GW * g_esc, h = RAIO_GH * g_esc;
    if (!g_raio_px) {
        if (!g_raio_dc) g_raio_dc = CreateCompatibleDC(NULL);
        BITMAPINFO bi = { 0 };
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = dw;
        bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        g_raio_dib = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&g_raio_px, NULL, 0);
        if (!g_raio_dib) { g_raio_px = NULL; return; }
        HGDIOBJ antigo = SelectObject(g_raio_dc, g_raio_dib);
        if (!g_raio_orig) g_raio_orig = antigo;
    }
    int nova = !g_wraio;
    if (nova) {
        g_wraio = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                                  L"pixel-pet-raio", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
        if (!g_wraio) return;
    }
    static char grade[RAIO_GH][RAIO_GW];
    int gw, esp = g_pet.raio.lado < 0;
    Ret r = raio_janela(&g_pet, &gw);
    raio_desenhar(&g_pet, grade);
    memset(g_raio_px, 0, (size_t)dw * h * 4);
    for (int y = 0; y < RAIO_GH; y++)
        for (int x = 0; x < gw; x++) {
            char c = grade[y][esp ? gw - 1 - x : x];
            if (c == '.') continue;
            unsigned cc = cor_pet(c); /* as cores da energia são do bicho */
            for (int j = 0; j < g_esc; j++)
                for (int i = 0; i < g_esc; i++) g_raio_px[(y * g_esc + j) * dw + x * g_esc + i] = cc;
        }
    POINT pos = { r.l, r.t }, zero = { 0, 0 };
    SIZE tam = { gw * g_esc, h };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_wraio, NULL, &pos, &tam, g_raio_dc, &zero, 0, &bf, ULW_ALPHA);
    if (nova) ShowWindow(g_wraio, SW_SHOWNOACTIVATE);
    SetWindowPos(g_wraio, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

#include "cenas_tela.c" /* desenho das cenas do Dr. Domm */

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
    sincronizar_raio();
    sincronizar_trovao();
    sincronizar_luta();
    sincronizar_wakanda(); /* o feixe (também o da Cena do martelo) antes dos atores dela */
    sincronizar_martelo();
    if (!g_px || !g_ligado) return;
    memset(g_px, 0, (size_t)g_ww * g_wh * 4);
    const Pet *p = &g_pet;
    int t = p->tempo_estado, ox = 0, oy = 0, esp = p->dir < 0, giro = 0;
    int fone = pet_com_fone(p), usar_fone = fone, pose = P_PARADO, qi = 0;
    const Bicho *b = &BICHOS[g_bicho];

    switch (p->est) {
    case E_ANDANDO:     pose = P_ANDAR; qi = t / 2; break;
    case E_SENTADO:     pose = P_SENTADO; break;
    case E_DORMINDO:    pose = P_DORMINDO; qi = g_fase_z & 1; break;
    case E_PEGO:        pose = P_PEGO; qi = p->ticks / 3; break;
    case E_CAINDO:      pose = P_CAINDO; break;
    case E_SALTO:       pose = p->vy < 0 ? P_PULO : P_CAINDO; qi = p->vy < 0 ? 2 : 0; break;
    case E_POUSO:       pose = p->sacou ? P_SAQUE : P_POUSO; qi = p->sacou ? 5 : 0; break;
    case E_ACENO:       pose = P_ACENO; qi = t < p->duracao - 2 ? (t / 3) % 2 : 2; break;
    case E_TRABALHANDO: pose = P_TRABALHANDO; qi = p->ticks / 2; break;
    case E_PULO:
        pose = P_PULO;
        if (t < 2) qi = 0;
        else if (t < 8) {
            float u = (t - 4.5f) / 3.5f;
            qi = 1;
            oy = -(int)(g_esc * 7 * (1 - u * u));
        } else qi = 2;
        break;
    case E_ESCALANDO:   pose = P_ESCALANDO; qi = t / 3; esp = 0; break;
    case E_VOANDO:      pose = P_ESCALANDO; qi = t / 3; esp = 0; break; /* a pose do voo parede acima */
    case E_CORRENDO:    pose = P_ANDAR; qi = t; break;
    case E_CHUTANDO:    pose = P_CHUTANDO; break;
    /* vôlei: do pegar ao pouso o pet roda a 30 fps, então os quadros trocam a cada 2-3 ticks */
    case E_SEGURANDO:   pose = t < TEMPO_PEGAR ? P_PEGANDO : P_LEVANTANDO; break;
    case E_LANCANDO:    pose = P_LEVANTANDO; break;
    case E_APROXIMANDO: pose = P_ANDAR; qi = t / 2; break;
    /* saque: 0 impulso, 1 subindo, 2 armando, 3 golpe, 4 braço descendo, 5 pouso */
    case E_IMPULSO:     pose = P_SAQUE; qi = 0; break;
    case E_SAQUE:
        pose = P_SAQUE;
        if (!p->bateu) qi = t < TEMPO_SUBINDO ? 1 : 2;
        else qi = t - (p->bateu - 1) < TEMPO_CORTADA ? 3 : 4;
        break;
    case E_OUVINDO:     pose = P_OUVINDO; qi = p->ticks / 3; usar_fone = 0; break;
    case E_ARREMESSO: {
        const Pose *ps = fone ? b->fone : b->pose;
        if (pet_em_wakanda(p)) { /* a pose normal; com o Tór perto, a capa (o gerador exige o P_CAPA de quem tem o raio) */
            int dq = wakanda_quadro_domm(p);
            if (dq >= 0 && ps[P_CAPA].n == 2) {
                pose = P_CAPA;
                qi = dq;
                esp = wakanda_capa_espelhar(p);
            }
            break;
        }
        if (pet_em_luta(p)) { /* o gerador exige os quadros da luta de quem tem o raio */
            int lq = luta_quadro_domm(p);
            if (lq < N_LQ && ps[P_LUTA].n == N_LQ) { pose = P_LUTA; qi = lq; }
            else if (ps[P_RAIO].n == N_RQ) { pose = P_RAIO; qi = RQ_PAUSA; } /* braços cruzados */
            ox = luta_tremor(p) * g_esc;
            break;
        }
        if (p->acao == ACAO_RAIO) { /* o gerador exige os quadros do raio de quem tem essa ação */
            int papel = raio_quadro(p);
            if (papel < N_RQ && ps[P_RAIO].n == N_RQ) { pose = P_RAIO; qi = papel; }
            break;
        }
        int papel = arremesso_quadro(p);
        if (papel < N_ARQ && ps[P_ARREMESSO].n == N_ARQ) { pose = P_ARREMESSO; qi = papel; }
        else papel_generico(papel, &pose, &qi, &giro);
        break;
    }
    default:            pose = P_PARADO; break;
    }

    int hd = hd_id_por_nome(b->nome);
    if (hd < 0 || !hd_desenhar(hd, pose, qi, usar_fone, giro, esp, g_px, g_ww, g_wh, g_ml + ox, g_mt + oy, g_esc)) {
        const Pose *ps = usar_fone ? b->fone : b->pose;
        const char *const *q = ps[pose].q[(qi >= 0 ? qi : 0) % ps[pose].n];
        if (giro) desenhar_girado(q, giro, g_ml + ox, g_mt + oy, g_esc, esp);
        else desenhar_sprite(q, SPR_W, SPR_H, g_ml + ox, g_mt + oy, g_esc, esp, cor_pet);
    }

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

    if (p->est != E_PENSANDO) g_aviso_txt = NULL;
    if (p->est == E_PENSANDO) {
        int s = g_esc;
        int ex = g_ml + g_pet.w / 2 - EST_T * s / 2, ey = g_mt - EST_T * s - s;
        desenhar_sprite(SPR_ESTRELA[(t / 2) % NQ(SPR_ESTRELA)], EST_T, EST_T, ex, ey, s, 0, cor);
        desenhar_balao(g_aviso_txt ? g_aviso_txt : b->pensando ? b->pensando : L"Cerebrando\x2026",
                       g_ml + g_pet.w - g_esc * 3, ey + EST_T * s / 2, 0);
    }

    /* bordão do raio: do disparo até o fim da pausa, em cima da cabeça */
    int bordao = pet_bordao(p);
    if (bordao >= 0 && b->nbordoes > 0) desenhar_balao(b->bordoes[bordao % b->nbordoes], 0, g_mt, 1);

    POINT pos = { (LONG)p->x - g_ml, (LONG)p->y - g_mt }, zero = { 0, 0 };
    SIZE tam = { g_ww, g_wh };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_wnd, NULL, &pos, &tam, g_memdc, &zero, 0, &bf, ULW_ALPHA);
}

static void render_bola(void) {
    if (!g_wbola || !g_bola_px) return;
    int d = g_bola.d, s = d / BOLA_T;
    memset(g_bola_px, 0, (size_t)d * d * 4);
    /* futebol troca a cada meia volta rolando; a de vôlei gira também subindo e descendo */
    const char *const *q = g_usar_volei ? SPR_VOLEI[(((int)g_bola.x + (int)g_bola.y) / (d / 3)) & 3]
                                        : SPR_BOLA[((int)g_bola.x / (d / 2)) & 1];
    for (int y = 0; y < BOLA_T; y++)
        for (int x = 0; x < BOLA_T; x++) {
            if (q[y][x] == '.') continue;
            unsigned c = g_usar_volei ? cor_volei(q[y][x]) : cor(q[y][x]);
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
    g_pet.cabeca_dx = (float)(BICHOS[g_bicho].cabeca * g_esc);
    g_pet.h = SPR_H * g_esc;
    g_pet.y = (float)(pes - g_pet.h);
    soltar_dib_cesta();
    soltar_dib_raio();
    soltar_luta();
    soltar_trovao();
    soltar_wakanda();
    soltar_martelo();
    if (g_pet.est == E_ARREMESSO) pet_soltar(&g_pet, &g_telas, 0, 0); /* cesta, arco, raio, luta, Wakanda e martelo eram da escala antiga */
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

/* 30 fps só com o bicho (ou a bola) na mão ou no ar, ou sacando; o resto se vira com 10 fps. */
static int intervalo_desejado(void) {
    return a_30fps() || g_pet.est == E_PEGO || pet_sacando(&g_pet) || bola_ativa() || cacos_ativos(&g_cacos) ? TICK_QUEDA_MS : TICK_MS;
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

static void vizinhos_tick(void);
static void rede_bola_tocada(void); /* a bola foi chutada ou pega aqui: este pet vira o dono dela na dupla */

static void tick_rapido(void) {
    g_quadros++;
    vizinhos_tick();
    g_ultimo_rapido = GetTickCount();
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
    /* timer a 30 fps só por causa da bola: o pet segue no passo dele, de 10 fps (menos no saque,
       que precisa acompanhar a bola tick a tick) */
    int passo_pet = g_rapido != TICK_QUEDA_MS || a_30fps() || g_pet.est == E_PEGO || pet_sacando(&g_pet) || g_quadros % 3 == 0;
    if (g_pet.est == E_PEGO) {
        g_pet.ticks++;
        if (g_wbola) pet_com_bola(&g_pet, &g_bola, &g_telas, rnd); /* larga a bola se estava segurando */
    } else if (passo_pet) {
        Estado antes = g_pet.est;
        pet_ver_tabua(&g_pet, &g_uplat);
        pet_tick(&g_pet, chao_atual(), &g_telas, rnd);
        if ((antes == E_CAINDO || antes == E_SALTO || antes == E_VOANDO || antes == E_SAQUE) && !caindo()) atualizar_janelas();
        if (g_wbola) {
            Estado antes = g_pet.est;
            int bateu = g_pet.bateu;
            pet_com_bola(&g_pet, &g_bola, &g_telas, rnd);
            /* chutou, pegou, lançou ou golpeou no saque: este pet vira o dono da bola na dupla */
            Estado e = g_pet.est;
            if (e != antes && (e == E_CHUTANDO || e == E_SEGURANDO || e == E_LANCANDO)) rede_bola_tocada();
            else if (e == E_SAQUE && g_pet.bateu && !bateu) rede_bola_tocada();
        }
        if (g_claude_ativo && g_pet.ticks % 600 == 0) { g_claude_ativo = -1; aplicar_sinal_claude(); }
    }
    if (g_wbola && g_bola.est == BOLA_NA_MAO) render_bola(); /* quem move a bola agora é o pet */
    if (passo_pet) render();
    parar_rapido_se_pode();
    if (g_rapido) ligar_rapido();
}

/* com o timer rápido desligado, ninguém percebe a janela de baixo sumir */
static void checar_chao(void) {
    atualizar_janelas();
    pet_ver_tabua(&g_pet, &g_uplat);
    pet_tick(&g_pet, chao_atual(), &g_telas, rnd);
    if (g_wbola && g_bola.est == BOLA_PARADA) bola_tick(&g_bola, chao_bola(), &g_telas);
}

/* o novo abre e entra caindo do topo, como em qualquer abertura */
static void aplicar_atualizacao(void) {
    const WCHAR *exe = atualizacao_trocar();
    if (!exe) return;
    salvar_config();
    ReleaseMutex(g_mutex); /* o novo desiste se achar o mutex de pé */
    CloseHandle(g_mutex);
    STARTUPINFOW si = { .cb = sizeof si };
    PROCESS_INFORMATION pi;
    WCHAR cmd[MAX_PATH + 2];
    wsprintfW(cmd, L"\"%s\"", exe);
    if (CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        g_mutex = NULL;
        DestroyWindow(g_wnd);
        return;
    }
    atualizacao_desfazer();
    g_mutex = CreateMutexW(NULL, TRUE, L"Local\\pixel-pet");
}

/* Roda sempre (3–8 s, ou 1 s dormindo), mesmo com o timer rápido ligado: com música o rápido
   não para, e é aqui que ele decide a próxima ação. A física fica com o rápido quando ligado. */
/* ---------- pets em dupla (docs/rede.md) ---------- */

typedef struct {
    int ativo, presente, bicho, acao, dir, tick;
    float x, y, alvo_x, alvo_y; /* x do canto esquerdo, y dos pés */
    unsigned ultimo_ms;
    unsigned long long desenhado; /* o que já está na janela, pra não redesenhar à toa */
    RedePeer peer;
    HWND wnd;
} Remoto;

static Remoto g_remoto[REDE_MAX_PEERS];
static RedeConvite g_rede_convite; /* o segredo da sala fica só aqui, na memória */
static int g_rede_slot = -1, g_rede_ligada, g_rede_dono_bola = -1, g_rede_bola_ocioso;
static unsigned g_rede_seq;
static void jogo_parar(void);

#define REDE_SUMIU_MS 10000

static Ret rede_area(void) {
    POINT origem = { 0, 0 };
    return tela_do_ponto(origem); /* sempre a principal: é nela que o pet do colega aparece */
}

static int limitar(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

static void remoto_esconder(Remoto *r) {
    if (r->wnd) { DestroyWindow(r->wnd); r->wnd = NULL; }
    r->ativo = 0;
    r->desenhado = 0;
}

static void remoto_limpar(int slot) {
    remoto_esconder(&g_remoto[slot]);
    memset(&g_remoto[slot], 0, sizeof g_remoto[slot]);
    rede_peer_init(&g_remoto[slot].peer);
}

static void rede_desligar_cliente(void) {
    rede_cli_fechar();
    KillTimer(g_wnd, ID_REDE);
    for (int i = 0; i < REDE_MAX_PEERS; i++) remoto_limpar(i);
    g_rede_slot = -1;
    g_rede_ligada = 0;
    g_rede_dono_bola = -1;
}

static void rede_desligar(void) {
    jogo_parar();
    rede_desligar_cliente();
    rede_srv_parar();
}

static int rede_ligar(const RedeConvite *c) {
    rede_desligar_cliente();
    g_rede_convite = *c;
    if (!rede_cli_conectar(c, g_wnd, WM_REDE)) return 0;
    g_rede_ligada = 1;
    SetTimer(g_wnd, ID_REDE, 66, NULL);
    return 1;
}

static int rede_alguem_presente(void) {
    for (int i = 0; i < REDE_MAX_PEERS; i++)
        if (g_remoto[i].presente) return 1;
    return 0;
}

/* ---------- vizinhos: os pets desta tela (processo principal + extras) se enxergam por memória compartilhada ---------- */

typedef struct { volatile LONG ms, cx, pes, ativo, caca, alvo, toques, w, h, hits, hit_x, hit_dir, bola; } Viz;
/* a bola única entre os pets locais: o dono (quem chutou ou pegou por último) simula e publica; os outros copiam */
typedef struct { volatile LONG dono, seq, x, y, vx, vy, est, ms; } BolaViz;
static BolaViz *g_vbola;
static LONG g_vbola_visto;
static Viz *g_viz;      /* 3 casas: 0 = principal, 1 e 2 = extras */
static LONG g_viz_toques[3], g_viz_hits[3];

static void vizinhos_iniciar(void) {
    size_t tam = sizeof(Viz) * 3 + sizeof(BolaViz);
    HANDLE h = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, (DWORD)tam, L"Local\\pixel-pet-vizinhos2");
    if (!h) return;
    g_viz = MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, tam);
    if (g_viz) g_vbola = (BolaViz *)(g_viz + 3);
    if (g_viz) for (int i = 0; i < 3; i++) { g_viz_toques[i] = g_viz[i].toques; g_viz_hits[i] = g_viz[i].hits; }
}

/* vizinho vivo, no mesmo nível de chão, o mais perto; -1 se não há */
static int vizinho_mais_perto(DWORD agora, float meu_x, LONG meu_pes) {
    int melhor = -1;
    float dmin = 1e9f;
    for (int i = 0; i < 3; i++) {
        const Viz *v = &g_viz[i];
        if (i == g_extra || !v->ativo || agora - (DWORD)v->ms > 3000) continue;
        LONG dy = v->pes - meu_pes;
        if ((dy < 0 ? -dy : dy) > g_pet.h) continue;
        float d = v->cx - meu_x;
        if (d < 0) d = -d;
        if (d < dmin) { dmin = d; melhor = i; }
    }
    return melhor;
}

static void bola_publicar(void) {
    g_vbola->x = (LONG)g_bola.x;
    g_vbola->y = (LONG)g_bola.y;
    g_vbola->vx = (LONG)(g_bola.vx * 1000);
    g_vbola->vy = (LONG)(g_bola.vy * 1000);
    g_vbola->est = g_bola.est;
    g_vbola->ms = (LONG)GetTickCount();
    g_vbola->seq++;
}

/* chutei ou peguei a bola: ela passa a ser minha, e já publico pra ninguém sobrescrever */
static void bola_local_tocada(void) {
    if (!g_vbola || !g_wbola) return;
    g_vbola->dono = g_extra;
    bola_publicar();
}

static void bola_local_tick(void) {
    if (!g_vbola || !g_wbola || rede_alguem_presente()) return;
    DWORD agora = GetTickCount();
    LONG d = g_vbola->dono;
    int valido = d >= 0 && d < 3 && g_viz[d].ativo && g_viz[d].bola && agora - (DWORD)g_viz[d].ms <= 3000;
    if (!valido) g_vbola->dono = d = g_extra;
    if (d == g_extra) { bola_publicar(); return; }
    if (g_vbola->seq == g_vbola_visto || (g_mouse.ativo && g_mouse.na_bola)) return;
    g_vbola_visto = g_vbola->seq;
    g_bola.x = (float)g_vbola->x;
    g_bola.y = (float)g_vbola->y;
    g_bola.vx = g_vbola->vx / 1000.0f;
    g_bola.vy = g_vbola->vy / 1000.0f;
    g_bola.est = g_vbola->est == BOLA_PEGA || g_vbola->est == BOLA_NA_MAO ? BOLA_PEGA
               : g_bola.vx == 0 && g_bola.vy == 0 ? BOLA_PARADA : BOLA_MOVENDO;
    render_bola();
    if (g_bola.est == BOLA_MOVENDO) ligar_rapido();
}

/* x do corpo do primeiro vizinho que a linha y encontra à frente de xi; -1 se nenhum */
static int raio_encontra_pet(int lado, int xi, int y) {
    if (!g_viz) return -1;
    DWORD agora = GetTickCount();
    int achado = -1, melhor = 1 << 30;
    for (int i = 0; i < 3; i++) {
        const Viz *v = &g_viz[i];
        if (i == g_extra || !v->ativo || agora - (DWORD)v->ms > 3000) continue;
        int esq = v->cx - v->w / 2, dir = v->cx + v->w / 2;
        if (y < v->pes - v->h || y > v->pes) continue;
        int e;
        if (lado > 0) { if (dir <= xi) continue; e = esq > xi ? esq : xi; }
        else { if (esq >= xi) continue; e = dir < xi ? dir : xi; }
        int d = e > xi ? e - xi : xi - e;
        if (d < melhor) { melhor = d; achado = e; }
    }
    return achado;
}

static void vizinhos_tick(void) {
    if (!g_viz || g_extra < 0) return;
    DWORD agora = GetTickCount();
    float meu_x = g_pet.x + g_pet.w / 2.0f;
    LONG meu_pes = (LONG)(g_pet.y + g_pet.h);
    int perto = vizinho_mais_perto(agora, meu_x, meu_pes), rede = rede_alguem_presente();
    if (!rede) {
        g_pet.pega_pega = perto >= 0;
        g_pet.amigo = perto >= 0;
        if (perto >= 0) g_pet.amigo_x = (float)g_viz[perto].cx;
    }
    for (int i = 0; i < 3 && !rede; i++) {
        const Viz *v = &g_viz[i];
        if (i == g_extra || !v->ativo || agora - (DWORD)v->ms > 3000) continue;
        float d = v->cx - meu_x;
        if (d < 0) d = -d;
        if (v->caca && v->alvo == g_extra && d <= 10 * g_pet.w) {
            g_pet.amigo = 1;
            g_pet.amigo_x = (float)v->cx;
            if (pet_fugir(&g_pet)) ligar_rapido();
        }
        if (v->toques != g_viz_toques[i]) { /* o vizinho me alcançou: agora o pegador sou eu */
            g_viz_toques[i] = v->toques;
            if (d <= 2 * g_pet.w) {
                g_pet.amigo = 1;
                g_pet.amigo_x = (float)v->cx;
                if (pet_cacar(&g_pet)) ligar_rapido();
            }
        }
    }
    /* o raio de outro pet chegou onde estou: voo pra trás */
    for (int i = 0; i < 3; i++) {
        const Viz *v = &g_viz[i];
        if (v->hits == g_viz_hits[i]) continue;
        g_viz_hits[i] = v->hits;
        float d = v->hit_x - meu_x;
        if (i != g_extra && (d < 0 ? -d : d) <= g_pet.w && !g_pet.desligado && g_pet.est != E_PEGO) {
            pet_soltar(&g_pet, &g_telas, (float)v->hit_dir * 9, -7);
            ligar_rapido();
        }
    }
    Viz *m = &g_viz[g_extra];
    if (pet_raio_acertou(&g_pet)) { m->hit_x = g_pet.raio.acerto_x; m->hit_dir = g_pet.raio.lado; m->hits++; }
    m->w = g_pet.w;
    m->h = g_pet.h;
    m->bola = g_wbola != NULL;
    m->cx = (LONG)meu_x;
    m->pes = meu_pes;
    m->caca = pet_cacando(&g_pet);
    m->alvo = perto;
    if (g_pet.pegou) { g_pet.pegou = 0; m->toques++; }
    m->ativo = g_ligado && !g_pet.desligado;
    m->ms = (LONG)agora;
    bola_local_tick();
}

static void rede_enviar_estado(void) {
    POINT centro = { (LONG)g_pet.x + g_pet.w / 2, (LONG)g_pet.y + g_pet.h / 2 };
    Ret t = tela_do_ponto(centro);
    int w = t.r - t.l, h = t.b - t.t;
    if (w <= 0 || h <= 0 || g_rede_slot < 0) return; /* sem slot o relay ainda não me deu lugar na sala */
    RedeMsg m = { .tipo = REDE_ESTADO, .slot = g_rede_slot, .bicho = g_bicho, .acao = rede_acao_do_estado(g_pet.est),
                  .seq = ++g_rede_seq, .ts_ms = GetTickCount() };
    m.x_rel = limitar((int)((g_pet.x + g_pet.w / 2 - t.l) * (float)REDE_REL_MAX / w), 0, REDE_REL_MAX);
    m.y_rel = limitar((int)((g_pet.y + g_pet.h - t.t) * (float)REDE_REL_MAX / h), 0, REDE_REL_MAX);
    unsigned char b[REDE_TAM_MSG], pacote[REDE_TAM_PACOTE];
    if (!rede_codificar(&m, b)) return;
    rede_selar(&g_rede_convite, b, pacote);
    rede_cli_enviar(pacote);
}

static void rede_estado_recebido(int slot, const RedeMsg *m) {
    Remoto *r = &g_remoto[slot];
    Ret a = rede_area();
    float largura = (float)(SPR_W * g_esc);
    int no_ar = m->acao == RA_PEGO || m->acao == RA_NO_AR;
    float ax = a.l + m->x_rel * (float)(a.r - a.l) / REDE_REL_MAX - largura / 2;
    /* parado, andando e afins: o chão da minha tela; no ar, a altura que ele mandou */
    float ay = no_ar ? a.t + m->y_rel * (float)(a.b - a.t) / REDE_REL_MAX : (float)a.b;
    if (!r->ativo) { r->x = ax; r->y = ay; r->dir = 1; }
    else if (ax > r->alvo_x + 1) r->dir = 1;
    else if (ax < r->alvo_x - 1) r->dir = -1;
    r->ativo = r->presente = 1;
    r->bicho = m->bicho;
    r->acao = m->acao;
    r->alvo_x = ax;
    r->alvo_y = ay;
    r->ultimo_ms = GetTickCount();
}

/* dono da bola: quem chutou ou pegou por último; sem ninguém, o menor slot da sala. Só o dono transmite. */
static int rede_dono_bola(void) {
    if (g_rede_dono_bola == g_rede_slot) return g_rede_slot;
    if (g_rede_dono_bola >= 0 && g_remoto[g_rede_dono_bola].presente) return g_rede_dono_bola;
    int menor = g_rede_slot;
    for (int i = 0; i < REDE_MAX_PEERS; i++)
        if (g_remoto[i].presente && i < menor) menor = i;
    return menor;
}

static void rede_enviar_bola(void) {
    if (!g_wbola || g_rede_slot < 0 || !rede_alguem_presente()) return;
    POINT c = { (LONG)g_bola.x + g_bola.d / 2, (LONG)g_bola.y + g_bola.d / 2 };
    Ret t = tela_do_ponto(c);
    int w = t.r - t.l, h = t.b - t.t;
    if (w <= 0 || h <= 0) return;
    RedeMsg m = { .tipo = REDE_BOLA, .slot = g_rede_slot, .acao = g_bola.est == BOLA_PEGA || g_bola.est == BOLA_NA_MAO ? RA_PEGO : RA_PARADO,
                  .seq = ++g_rede_seq, .ts_ms = GetTickCount() };
    m.x_rel = limitar((int)((c.x - t.l) * (float)REDE_REL_MAX / w), 0, REDE_REL_MAX);
    m.y_rel = limitar((int)((c.y - t.t) * (float)REDE_REL_MAX / h), 0, REDE_REL_MAX);
    m.vx = rede_vel_codificar(g_bola.vx, g_bola.d);
    m.vy = rede_vel_codificar(g_bola.vy, g_bola.d);
    unsigned char b[REDE_TAM_MSG], pacote[REDE_TAM_PACOTE];
    if (!rede_codificar(&m, b)) return;
    rede_selar(&g_rede_convite, b, pacote);
    rede_cli_enviar(pacote);
}

static void rede_bola_tocada(void) {
    bola_local_tocada();
    if (!g_rede_ligada || g_rede_slot < 0) return;
    g_rede_dono_bola = g_rede_slot;
    rede_enviar_bola();
}

/* a bola de quem transmite vira a minha; a física local só preenche o espaço entre uma mensagem e outra */
static void rede_bola_recebida(int slot, const RedeMsg *m) {
    if (!g_wbola || (g_mouse.ativo && g_mouse.na_bola)) return;
    Ret a = rede_area();
    g_bola.x = a.l + m->x_rel * (float)(a.r - a.l) / REDE_REL_MAX - g_bola.d / 2.0f;
    g_bola.y = a.t + m->y_rel * (float)(a.b - a.t) / REDE_REL_MAX - g_bola.d / 2.0f;
    g_bola.vx = rede_vel_decodificar(m->vx, g_bola.d);
    g_bola.vy = rede_vel_decodificar(m->vy, g_bola.d);
    g_bola.est = m->acao == RA_PEGO ? BOLA_PEGA : (m->vx == 0 && m->vy == 0 ? BOLA_PARADA : BOLA_MOVENDO);
    g_rede_dono_bola = slot;
    render_bola();
    ligar_rapido();
}

/* ---------- bombinha (docs/rede.md) ---------- */

static Jogo g_jogo;
static HWND g_wjogo;
static HDC g_jogo_dc;
static HBITMAP g_jogo_dib, g_jogo_orig;
static unsigned *g_jogo_px;
static int g_jogo_w, g_jogo_h, g_vento, g_bomba_voando, g_bomba_minha, g_expl_t, g_mira_ativa, g_n_trilha;
static Bomba g_bomba;
static POINT g_expl, g_mira_fim, g_trilha[14];
static ULONGLONG g_tonto_ate;

/* modo solo: o "colega" é um robô local, sem rede */
#define EXPL_N 26
typedef struct { float x, y, vx, vy; } Faisca;
static Faisca g_faisca[18];
static unsigned g_expl_seed;
static int g_solo, g_placar_eu, g_placar_bot, g_bot_x_rel;
static Remoto g_bot;
static ULONGLONG g_bot_atira_em, g_bot_acorda_em;

static int jogo_ha_oponente(void) { return g_solo || rede_alguem_presente(); }
static void render_remoto(Remoto *r);

static void jogo_timer(void) { SetTimer(g_wnd, ID_JOGO, 33, NULL); }

/* posição do meu pet em fração da tela onde ele está, igual à que vai no estado */
static int pet_rel(int *x, int *y) {
    POINT centro = { (LONG)g_pet.x + g_pet.w / 2, (LONG)g_pet.y + g_pet.h / 2 };
    Ret t = tela_do_ponto(centro);
    int w = t.r - t.l, h = t.b - t.t;
    if (w <= 0 || h <= 0) return 0;
    *x = limitar((int)((g_pet.x + g_pet.w / 2 - t.l) * (float)REDE_REL_MAX / w), 0, REDE_REL_MAX);
    *y = limitar((int)((g_pet.y + g_pet.h - t.t) * (float)REDE_REL_MAX / h), 0, REDE_REL_MAX);
    return 1;
}

/* o arco é sempre desenhado na tela principal, que é onde o boneco do colega aparece */
static POINT rel_para_tela(float x, float y) {
    POINT p = { limitar((int)x, 0, BOMBA_REL) * (LONG)g_jogo_w / BOMBA_REL, limitar((int)y, 0, BOMBA_REL) * (LONG)g_jogo_h / BOMBA_REL };
    return p;
}

static void j_disco(int cx, int cy, int r, unsigned c) {
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) {
            int x = cx + dx, y = cy + dy;
            if (dx * dx + dy * dy <= r * r && x >= 0 && y >= 0 && x < g_jogo_w && y < g_jogo_h) g_jogo_px[y * g_jogo_w + x] = c;
        }
}

static unsigned premult(unsigned rgb, int a) {
    if (a > 255) a = 255;
    unsigned r = (rgb >> 16 & 255) * (unsigned)a / 255, g = (rgb >> 8 & 255) * (unsigned)a / 255, b = (rgb & 255) * (unsigned)a / 255;
    return (unsigned)a << 24 | r << 16 | g << 8 | b;
}

static void j_disco_a(int cx, int cy, int r, unsigned rgb, int a) {
    if (a > 0) j_disco(cx, cy, r, premult(rgb, a));
}

static void j_anel(int cx, int cy, int r, int esp, unsigned rgb, int a) {
    if (a <= 0) return;
    unsigned c = premult(rgb, a);
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) {
            int d2 = dx * dx + dy * dy, x = cx + dx, y = cy + dy, in = (r - esp) * (r - esp);
            if (d2 <= r * r && d2 >= in && x >= 0 && y >= 0 && x < g_jogo_w && y < g_jogo_h) g_jogo_px[y * g_jogo_w + x] = c;
        }
}

static void j_pontilhado(POINT a, POINT b, unsigned c) {
    float dx = (float)(b.x - a.x), dy = (float)(b.y - a.y), n = sqrtf(dx * dx + dy * dy);
    int passos = (int)(n / 14);
    for (int i = 0; i <= passos; i++) j_disco(a.x + (int)(dx * i / (passos ? passos : 1)), a.y + (int)(dy * i / (passos ? passos : 1)), 3, c);
}

static void j_painel(const WCHAR *txt) {
    SIZE t;
    HGDIOBJ antiga = SelectObject(g_jogo_dc, g_fonte);
    GetTextExtentPoint32W(g_jogo_dc, txt, lstrlenW(txt), &t);
    int pad = 10, bw = t.cx + pad * 2, bh = t.cy + pad, x = (g_jogo_w - bw) / 2, y = 6;
    for (int j = 0; j < bh; j++)
        for (int i = 0; i < bw; i++) {
            int borda = i == 0 || j == 0 || i == bw - 1 || j == bh - 1;
            if (x + i >= 0 && x + i < g_jogo_w && y + j < g_jogo_h) g_jogo_px[(y + j) * g_jogo_w + x + i] = borda ? 0xFFFFC800u : 0xFF2B1D17u;
        }
    SetBkMode(g_jogo_dc, TRANSPARENT);
    SetTextColor(g_jogo_dc, RGB(0xFF, 0xF0, 0xC8));
    TextOutW(g_jogo_dc, x + pad, y + pad / 2, txt, lstrlenW(txt));
    SelectObject(g_jogo_dc, antiga);
    /* o GDI zera o alpha do que escreve: o painel inteiro é opaco */
    for (int j = 0; j < bh; j++)
        for (int i = 0; i < bw; i++)
            if (x + i >= 0 && x + i < g_jogo_w && y + j < g_jogo_h) g_jogo_px[(y + j) * g_jogo_w + x + i] |= 0xFF000000u;
}

static void render_jogo(void) {
    if (!g_wjogo || !g_jogo_px) return;
    memset(g_jogo_px, 0, (size_t)g_jogo_w * g_jogo_h * 4);
    Ret a = rede_area();
    WCHAR txt[120];
    int kmh = (g_vento < 0 ? -g_vento : g_vento) * 3;
    if (g_solo) {
        if (jogo_posso_atirar(&g_jogo, GetTickCount()))
            wsprintfW(txt, L"Solo: sua vez! Arraste a partir do pet   |   Vento %d km/h %s   |   Voc\x00ea %d x %d Rob\x00f4", kmh, g_vento > 0 ? L">>" : g_vento < 0 ? L"<<" : L"", g_placar_eu, g_placar_bot);
        else wsprintfW(txt, L"Solo: vez do rob\x00f4   |   Voc\x00ea %d x %d Rob\x00f4", g_placar_eu, g_placar_bot);
    } else if (!rede_alguem_presente()) lstrcpyW(txt, L"Bombinha: esperando o colega entrar");
    else if (jogo_posso_atirar(&g_jogo, GetTickCount()))
        wsprintfW(txt, L"Bombinha: sua vez! Arraste a partir do pet   |   Vento %d km/h %s", kmh, g_vento > 0 ? L">>" : g_vento < 0 ? L"<<" : L"");
    else lstrcpyW(txt, L"Bombinha: vez do colega");
    j_painel(txt);

    int r = g_esc * 2 < 6 ? 6 : g_esc * 2;
    for (int i = 0; i < g_n_trilha; i++) j_disco(g_trilha[i].x, g_trilha[i].y, 2 + i / 3, 0xFF8A8A8Au);
    if (g_bomba_voando) {
        POINT p = rel_para_tela(g_bomba.x, g_bomba.y);
        int rb = r * 5 / 2; /* a bomba é bem maior que a base da explosão */
        j_disco(p.x, p.y, rb + 5, 0xFF101010u);  /* anel escuro por fora: o claro some em fundo claro */
        j_disco(p.x, p.y, rb + 3, 0xFFE8E8E8u);  /* anel claro: o corpo escuro some em fundo escuro */
        j_disco(p.x, p.y, rb, 0xFF1E1E1Eu);
        j_disco(p.x - rb / 3, p.y - rb / 3, rb / 3 + 1, 0xFF8A8A8Au);
        j_disco(p.x + rb * 2 / 3, p.y - rb - 3, 6, 0xFFFFA000u);
        j_disco(p.x + rb * 2 / 3, p.y - rb - 3, 3, 0xFFFFF0A0u);
    }
    if (g_expl_t > 0) {
        int k = EXPL_N - g_expl_t, R = r * 8, cx = g_expl.x, cy = g_expl.y;
        float cresce = k < 10 ? k / 10.0f : (EXPL_N - k) / (float)(EXPL_N - 10);
        for (int i = 0; i < 5 && k >= 6; i++) { /* fumaça sobe e some */
            int sobe = k - 6;
            j_disco_a(cx + (i - 2) * R / 4, cy - sobe * r / 2 - i * r / 2, R / 3 + sobe, 0x505050, 170 - sobe * 8);
        }
        unsigned sd = g_expl_seed;
        for (int i = 0; i < 9; i++) { /* bola de fogo irregular */
            sd = sd * 1103515245u + 12345u;
            float ang = i * 0.698f + (sd >> 16 & 255) / 255.0f * 0.5f, v = 0.7f + (sd >> 24 & 127) / 127.0f * 0.6f;
            int lr = (int)(R * 0.5f * cresce * v) + 2;
            int lx = cx + (int)(cosf(ang) * lr), ly = cy + (int)(sinf(ang) * lr);
            j_disco_a(lx, ly, lr, 0xFF4A00, 255);
            j_disco_a(lx, ly, lr * 2 / 3, 0xFF9A00, 255);
        }
        j_disco_a(cx, cy, (int)(R * 0.55f * cresce) + 2, 0xFFD040, 255);
        j_disco_a(cx, cy, (int)(R * 0.3f * cresce), 0xFFF6C8, 255);
        if (k < 4) j_disco_a(cx, cy, R * (k + 1) / 3, 0xFFFFFF, 255); /* clarão do começo */
        if (k < 14) j_anel(cx, cy, k * R / 7 + 4, 4, 0xFFE0A0, 210 - k * 15); /* onda de choque */
        for (int i = 0; i < 18 && k < 22; i++) /* faíscas com gravidade */
            j_disco_a((int)(g_faisca[i].x + g_faisca[i].vx * k), (int)(g_faisca[i].y + g_faisca[i].vy * k + 0.2f * k * k), 3, k < 11 ? 0xFFE000 : 0xFF7A00, 255 - k * 8);
    }
    if (g_mira_ativa) {
        POINT de = { (LONG)g_pet.x + g_pet.w / 2 - a.l, (LONG)g_pet.y + g_pet.h / 2 - a.t }, ate = { g_mira_fim.x - a.l, g_mira_fim.y - a.t };
        j_pontilhado(de, ate, 0xFFFF3B3Bu);
        j_disco(ate.x, ate.y, 8, 0xFFFF3B3Bu);
    }
    if (g_tonto_ate) {
        float ang = GetTickCount() / 120.0f;
        for (int k = 0; k < 3; k++)
            j_disco((int)(g_pet.x + g_pet.w / 2 - a.l + cosf(ang + k * 2.094f) * g_pet.w / 2), (int)(g_pet.y - a.t + sinf(ang + k * 2.094f) * 10), 4, 0xFFFFE000u);
    }
    POINT pos = { a.l, a.t }, zero = { 0, 0 };
    SIZE tam = { g_jogo_w, g_jogo_h };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_wjogo, NULL, &pos, &tam, g_jogo_dc, &zero, 0, &bf, ULW_ALPHA);
    if (!IsWindowVisible(g_wjogo)) ShowWindow(g_wjogo, SW_SHOWNOACTIVATE);
}

static int jogo_janela(void) {
    if (g_wjogo) return 1;
    Ret a = rede_area();
    g_jogo_w = a.r - a.l;
    g_jogo_h = a.b - a.t;
    if (g_jogo_w <= 0 || g_jogo_h <= 0) return 0;
    if (!g_jogo_dc) g_jogo_dc = CreateCompatibleDC(NULL);
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = g_jogo_w;
    bi.bmiHeader.biHeight = -g_jogo_h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    g_jogo_dib = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&g_jogo_px, NULL, 0);
    if (!g_jogo_dib) { g_jogo_px = NULL; return 0; }
    g_jogo_orig = SelectObject(g_jogo_dc, g_jogo_dib);
    g_wjogo = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                              L"pixel-pet-bola", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (!g_wjogo) {
        SelectObject(g_jogo_dc, g_jogo_orig);
        DeleteObject(g_jogo_dib);
        g_jogo_dib = NULL;
        g_jogo_px = NULL;
        return 0;
    }
    return 1;
}

static void jogo_parar(void) {
    if (g_tonto_ate) { g_tonto_ate = 0; g_dormiu_manual = 0; pet_acordar(&g_pet); }
    if (g_mira_ativa) { g_mira_ativa = 0; ReleaseCapture(); }
    memset(&g_jogo, 0, sizeof g_jogo);
    g_bomba_voando = g_expl_t = g_n_trilha = 0;
    KillTimer(g_wnd, ID_JOGO);
    KillTimer(g_wnd, ID_SOLO);
    remoto_esconder(&g_bot);
    memset(&g_bot, 0, sizeof g_bot);
    g_solo = g_placar_eu = g_placar_bot = 0;
    g_bot_atira_em = g_bot_acorda_em = 0;
    if (g_wjogo) {
        DestroyWindow(g_wjogo);
        g_wjogo = NULL;
        SelectObject(g_jogo_dc, g_jogo_orig);
        DeleteObject(g_jogo_dib);
        g_jogo_dib = NULL;
        g_jogo_px = NULL;
    }
}

static void jogo_alternar(void) {
    if (g_jogo.ativo && !g_solo) { jogo_parar(); render(); return; }
    jogo_parar(); /* sai do solo, se estiver nele */
    if (!jogo_janela()) return;
    jogo_iniciar(&g_jogo);
    g_vento = bomba_vento_sortear(rnd);
    render_jogo();
}

/* acerto no meu pet: o PC do alvo é quem decide, então só aqui ele fica tonto */
static void jogo_tonto(void) {
    g_tonto_ate = GetTickCount64() + 3000;
    g_dormiu_manual = 1;
    pet_dormir(&g_pet);
    render();
    ligar_rapido();
    jogo_timer();
}

static void jogo_explodir(POINT c) {
    int r = g_esc * 2 < 6 ? 6 : g_esc * 2;
    if (c.y > g_jogo_h - r * 7) c.y = g_jogo_h - r * 7; /* no chão, sobe um pouco pra bola de fogo caber */
    g_expl = c;
    g_expl_t = EXPL_N;
    g_expl_seed = GetTickCount() * 2654435761u;
    for (int i = 0; i < 18; i++) {
        float ang = (rnd() % 628) / 100.0f, v = (3 + rnd() % 9) * g_esc / 3.0f;
        g_faisca[i] = (Faisca){ (float)c.x, (float)c.y, cosf(ang) * v, sinf(ang) * v - g_esc };
    }
}

/* só pra desenhar: o meu tiro termina onde o boneco do colega está, mesmo que ele decida diferente */
static int bomba_acerta_remoto(const Remoto *r) {
    Ret a = rede_area();
    int w = a.r - a.l, h = a.b - a.t;
    if (!r->ativo || w <= 0 || h <= 0) return 0;
    int x = (int)((r->x + SPR_W * g_esc / 2.0f - a.l) * BOMBA_REL / w);
    int y = (int)((r->y - a.t) * (float)BOMBA_REL / h);
    return bomba_acertou(&g_bomba, x, y);
}

static int bomba_no_fantasma(void) {
    for (int i = 0; i < REDE_MAX_PEERS; i++)
        if (bomba_acerta_remoto(&g_remoto[i])) return 1;
    return g_solo && bomba_acerta_remoto(&g_bot);
}

static void solo_fim_do_voo(int acertou) {
    ULONGLONG agora = GetTickCount64();
    if (g_bomba_minha) {
        if (acertou) { g_placar_eu++; g_bot.acao = RA_DORMINDO; g_bot_acorda_em = agora + 3000; g_bot_atira_em = agora + 3800; }
        else g_bot_atira_em = agora + 1400;
    } else {
        if (acertou) g_placar_bot++;
        if (g_bot.acao != RA_DORMINDO) g_bot.acao = RA_PARADO;
        g_jogo.aguardando = 0;
        g_vento = bomba_vento_sortear(rnd); /* vento da minha próxima jogada */
    }
}

static void tick_jogo(void) {
    if (g_bomba_voando) {
        POINT p = rel_para_tela(g_bomba.x, g_bomba.y);
        if (g_n_trilha == 14) { memmove(g_trilha, g_trilha + 1, 13 * sizeof g_trilha[0]); g_n_trilha = 13; }
        g_trilha[g_n_trilha++] = p;
        int voando = bomba_tick(&g_bomba), mx, my;
        int acertou = g_bomba_minha ? bomba_no_fantasma() : (pet_rel(&mx, &my) && bomba_acertou(&g_bomba, mx, my));
        if (acertou || !voando) {
            g_bomba_voando = 0;
            g_n_trilha = 0;
            jogo_explodir(rel_para_tela(g_bomba.x, g_bomba.y));
            if (acertou && !g_bomba_minha) jogo_tonto();
            if (g_solo) solo_fim_do_voo(acertou);
        }
    }
    if (g_expl_t > 0) g_expl_t--;
    if (g_tonto_ate && GetTickCount64() >= g_tonto_ate) {
        g_tonto_ate = 0;
        g_dormiu_manual = 0;
        pet_acordar(&g_pet);
        render();
    }
    render_jogo();
    if (!g_bomba_voando && g_expl_t <= 0 && !g_mira_ativa && !g_tonto_ate) KillTimer(g_wnd, ID_JOGO);
}

static void jogo_disparar(int vx, int vy) {
    int x, y;
    if (!pet_rel(&x, &y)) return;
    if (!g_solo) { /* no solo não há ninguém pra avisar */
        if (g_rede_slot < 0) return;
        RedeMsg m = { .tipo = REDE_TIRO, .slot = g_rede_slot, .bicho = g_bicho, .acao = g_vento + BOMBA_VENTO_MAX, .x_rel = x, .y_rel = y,
                      .vx = vx, .vy = vy, .seq = ++g_rede_seq, .ts_ms = GetTickCount() };
        unsigned char b[REDE_TAM_MSG], pacote[REDE_TAM_PACOTE];
        if (!rede_codificar(&m, b)) return;
        rede_selar(&g_rede_convite, b, pacote);
        rede_cli_enviar(pacote);
    }
    jogo_atirei(&g_jogo, GetTickCount());
    bomba_iniciar(&g_bomba, x, y, vx, vy, g_vento);
    g_bomba_voando = 1;
    g_bomba_minha = 1;
    g_n_trilha = 0;
    jogo_timer();
}

static void bot_atirar(void) {
    int mx, my, vx, vy;
    if (!pet_rel(&mx, &my)) { g_jogo.aguardando = 0; return; }
    int vento = bomba_vento_sortear(rnd);
    bot_mirar(g_bot_x_rel, mx, vento, 3, rnd, &vx, &vy);
    bomba_iniciar(&g_bomba, g_bot_x_rel, BOMBA_REL, vx, vy, vento);
    g_bomba_voando = 1;
    g_bomba_minha = 0;
    g_n_trilha = 0;
    g_bot.acao = RA_CHUTANDO;
    jogo_timer();
}

static void solo_tick(void) {
    if (!g_solo) return;
    ULONGLONG agora = GetTickCount64();
    g_bot.tick++;
    if (g_bot_acorda_em && agora >= g_bot_acorda_em) { g_bot_acorda_em = 0; g_bot.acao = RA_PARADO; }
    if (g_bot_atira_em && agora >= g_bot_atira_em && !g_bomba_voando && !g_tonto_ate) { g_bot_atira_em = 0; bot_atirar(); }
    render_remoto(&g_bot);
}

static void solo_iniciar(void) {
    jogo_parar();
    if (!jogo_janela()) return;
    jogo_iniciar(&g_jogo);
    g_solo = 1;
    int mx = 5000, my;
    pet_rel(&mx, &my);
    g_bot_x_rel = 1500 + (int)(rnd() % 7000);
    if (g_bot_x_rel - mx < 2500 && mx - g_bot_x_rel < 2500) g_bot_x_rel = mx < 5000 ? 8000 : 2000; /* longe de mim */
    g_bot.ativo = g_bot.presente = 1;
    g_bot.bicho = (g_bicho + 1 + (int)(rnd() % (N_BICHOS - 1))) % N_BICHOS;
    g_bot.dir = g_bot_x_rel > mx ? -1 : 1;
    Ret a = rede_area();
    g_bot.x = a.l + g_bot_x_rel * (float)(a.r - a.l) / BOMBA_REL - SPR_W * g_esc / 2.0f;
    g_bot.y = (float)a.b;
    g_vento = bomba_vento_sortear(rnd);
    SetTimer(g_wnd, ID_SOLO, 100, NULL);
    render_remoto(&g_bot);
    render_jogo();
}


static void rede_tiro_recebido(int slot, const RedeMsg *m) {
    if (!g_jogo.ativo || g_solo || g_bomba_voando || !jogo_aceita_tiro(&g_jogo, slot, GetTickCount())) return;
    bomba_iniciar(&g_bomba, m->x_rel, m->y_rel, m->vx, m->vy, m->acao - BOMBA_VENTO_MAX);
    g_bomba_voando = 1;
    g_bomba_minha = 0;
    g_n_trilha = 0;
    g_vento = bomba_vento_sortear(rnd); /* vento da minha próxima jogada */
    jogo_timer();
}

static void rede_receber(const RedeEvento *ev) {
    switch (ev->tipo) {
    case REDE_EV_BEMVINDO: g_rede_slot = ev->slot; break;
    case REDE_EV_ENTROU:
        if (ev->slot != g_rede_slot) { remoto_limpar(ev->slot); g_remoto[ev->slot].presente = 1; jogo_colega_mudou(&g_jogo, ev->slot); }
        break;
    case REDE_EV_SAIU: remoto_limpar(ev->slot); jogo_colega_mudou(&g_jogo, ev->slot); break;
    case REDE_EV_CAIU: rede_desligar(); break;
    case REDE_EV_DADO: {
        RedeMsg m;
        unsigned char msg[REDE_TAM_MSG];
        Remoto *r = &g_remoto[ev->slot];
        /* selo primeiro: só quem tem o convite fala; e o slot de dentro tem que ser o que o relay diz */
        if (ev->slot == g_rede_slot || !rede_abrir(&g_rede_convite, ev->pacote, REDE_TAM_PACOTE, msg)
            || !rede_decodificar(msg, REDE_TAM_MSG, N_BICHOS, &m) || m.slot != ev->slot) break;
        if (!rede_peer_aceita(&r->peer, &m, GetTickCount())) break;
        if (m.tipo == REDE_ESTADO) rede_estado_recebido(ev->slot, &m);
        else if (m.tipo == REDE_BOLA) rede_bola_recebida(ev->slot, &m);
        else if (m.tipo == REDE_TIRO) rede_tiro_recebido(ev->slot, &m);
        break;
    }
    }
}

static void render_remoto(Remoto *r) {
    if (!g_px) return;
    const Bicho *b = &BICHOS[r->bicho];
    int t = r->tick / 3, pose = P_PARADO, idx = 0;
    switch (r->acao) {
    case RA_ANDANDO: case RA_CORRENDO: pose = P_ANDAR; idx = t; break;
    case RA_SENTADO: pose = P_SENTADO; break;
    case RA_DORMINDO: pose = P_DORMINDO; idx = t & 1; break;
    case RA_ACENANDO: pose = P_ACENO; idx = t % 2; break;
    case RA_CHUTANDO: pose = P_CHUTANDO; break;
    case RA_PEGO: pose = P_PEGO; idx = t; break;
    case RA_NO_AR: pose = P_CAINDO; break;
    case RA_DANCANDO: pose = P_OUVINDO; idx = t; break;
    }
    const char *const *q = b->pose[pose].q[idx % b->pose[pose].n];
    int px = (int)r->x - g_ml, py = (int)r->y - SPR_H * g_esc - g_mt, esp = r->dir < 0;
    int fase_z = r->acao == RA_DORMINDO ? t : 0;
    unsigned long long chave = ((unsigned long long)(size_t)q << 20) ^ ((unsigned long long)(unsigned)px << 40)
                               ^ ((unsigned long long)(unsigned)py << 8) ^ (unsigned)esp ^ ((unsigned)fase_z << 2) ^ 1ULL;
    if (r->wnd && chave == r->desenhado) return;

    if (!r->wnd) {
        r->wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                                 L"pixel-pet-bola", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
        if (!r->wnd) return;
        ShowWindow(r->wnd, SW_SHOWNOACTIVATE);
    }
    r->desenhado = chave;
    memset(g_px, 0, (size_t)g_ww * g_wh * 4);
    g_bicho_cor = r->bicho;
    int hd = hd_id_por_nome(b->nome);
    if (hd < 0 || !hd_desenhar(hd, pose, idx, 0, 0, esp, g_px, g_ww, g_wh, g_ml, g_mt, g_esc))
        desenhar_sprite(q, SPR_W, SPR_H, g_ml, g_mt, g_esc, esp, cor_pet);
    if (r->acao == RA_DORMINDO) {
        int s = (g_esc + 1) / 2;
        for (int k = 0; k < 2; k++) {
            int fase = (fase_z * 4 + k * 10) % 20;
            desenhar_sprite(SPR_LETRA_Z, Z_T, Z_T, g_ml + g_pet.w * 3 / 4 + fase * s / 2,
                            g_mt + 2 * g_esc - fase * g_esc * 3 / 4, s, 0, cor);
        }
    }
    g_bicho_cor = -1;
    POINT pos = { px, py }, zero = { 0, 0 };
    SIZE tam = { g_ww, g_wh };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(r->wnd, NULL, &pos, &tam, g_memdc, &zero, 0, &bf, ULW_ALPHA);
}

static void tick_rede(void) {
    unsigned agora = GetTickCount();
    if (rede_alguem_presente()) {
        rede_enviar_estado();
        /* bola parada só avisa de vez em quando, pra quem entrar depois a achar */
        if (g_wbola && rede_dono_bola() == g_rede_slot && (g_bola.est != BOLA_PARADA || ++g_rede_bola_ocioso >= 15)) {
            rede_enviar_bola();
            g_rede_bola_ocioso = 0;
        }
    }
    static int hud_tick;
    if (g_jogo.ativo && ++hud_tick >= 15) { hud_tick = 0; render_jogo(); } /* painel de turno e vento atualiza a cada 1 s */
    int tem_amigo = 0;
    float amigo_x = 0, melhor = 1e9f;
    for (int i = 0; i < REDE_MAX_PEERS; i++) {
        Remoto *r = &g_remoto[i];
        if (!r->ativo) continue;
        if (agora - r->ultimo_ms > REDE_SUMIU_MS) { remoto_esconder(r); continue; }
        r->x += (r->alvo_x - r->x) * 0.4f;
        r->y += (r->alvo_y - r->y) * 0.4f;
        r->tick++;
        render_remoto(r);
        float cx = r->x + g_pet.w / 2.0f, d = cx - (g_pet.x + g_pet.w / 2.0f);
        if (d < 0) d = -d;
        if (d < melhor) { melhor = d; amigo_x = cx; tem_amigo = 1; }
    }
    g_pet.amigo = tem_amigo;
    g_pet.amigo_x = amigo_x;
}

static void tick_lento(void) {
    LASTINPUTINFO li = { sizeof li, 0 };
    GetLastInputInfo(&li);
    int ocioso = GetTickCount() - li.dwTime > OCIOSO_MS;

    /* rede de segurança do vigia: cobre a pasta de sessões que só passou a existir depois do pet */
    if (g_pet.est != E_DORMINDO) aplicar_sinal_claude();

    /* a troca em si fica no menu; aqui só avisa, uma vez, quando ele está à toa */
    if (atualizacao_pronta() && !g_aviso_dado && !g_mouse.ativo && pet_pensar(&g_pet, AVISO_TICKS)) {
        g_aviso_dado = 1;
        g_aviso_txt = L"Chegou novidade!";
    }
    switch (atualizacao_resultado()) {
    case 1: g_aviso_pend = L"J\x00e1 est\x00e1 na vers\x00e3o mais nova!"; break;
    case 2: g_aviso_pend = L"N\x00e3o consegui buscar agora\x2026"; break;
    case 3: g_aviso_pend = L"Chegou novidade!"; break;
    }
    if (g_aviso_pend && !g_mouse.ativo && pet_pensar(&g_pet, AVISO_TICKS)) {
        g_aviso_txt = g_aviso_pend;
        g_aviso_pend = NULL;
    }

    if (g_pet.est == E_DORMINDO) {
        if (++g_fase_z % 5 == 0) {
            if (!ocioso && !g_dormiu_manual) pet_acordar(&g_pet);
            if (!g_rapido) checar_chao();
        }
    } else if (ocioso && g_dormir_sozinho && !g_claude_ativo && !g_musica_ativa && !pet_lutando_a_mao(&g_pet)) {
        pet_dormir(&g_pet); /* a luta pedida no menu (ou por WM_COMMAND, sem ninguém mexendo) vai até o fim */
    } else {
        if (!g_rapido) checar_chao();
        pet_ver_tabua(&g_pet, &g_uplat);
        vizinhos_tick();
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
    int hd = hd_id_por_nome(BICHOS[g_bicho].nome);
    if (hd < 0 || !hd_desenhar_icone(hd, px, s, g_ligado)) {
        /* corpo sem as pontas dos braços: colunas 2..17 = 16x16 */
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++) {
                char c = BICHOS[g_bicho].pose[P_PARADO].q[0][y][x + 2];
                if (c == '.') continue;
                for (int j = 0; j < k; j++)
                    for (int i = 0; i < k; i++) px[(off + y * k + j) * s + off + x * k + i] = g_ligado ? cor_pet(c) : apagar(cor_pet(c));
            }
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
    g_pet.cabeca_dx = (float)(BICHOS[g_bicho].cabeca * g_esc); /* onde a mão e a bola ficam no saque */
    salvar_config();
    pet_set_acao(&g_pet, BICHOS[i].acao); /* no meio da cesta (ou do raio) de outro bicho, recomeça */
    pet_set_subida(&g_pet, BICHOS[i].subida); /* quem voa larga as tábuas; quem não voa, no ar, cai */
    atualizar_icone();
    render();
    ligar_rapido();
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
    g_pet.x = (float)((m.l + m.r - g_pet.w) / 2 + (g_extra ? (g_extra * 2 - 3) * g_pet.w : 0));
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

static void copiar_texto(const char *txt) {
    int n = MultiByteToWideChar(CP_UTF8, 0, txt, -1, NULL, 0);
    HGLOBAL mem = n > 0 ? GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)n * sizeof(WCHAR)) : NULL;
    if (!mem) return;
    MultiByteToWideChar(CP_UTF8, 0, txt, -1, GlobalLock(mem), n);
    GlobalUnlock(mem);
    if (OpenClipboard(g_wnd)) {
        EmptyClipboard();
        if (!SetClipboardData(CF_UNICODETEXT, mem)) GlobalFree(mem);
        CloseClipboard();
    } else GlobalFree(mem);
}

static int ler_area_de_transferencia(char *out, int max) {
    int ok = 0;
    if (!OpenClipboard(g_wnd)) return 0;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    const WCHAR *w = h ? GlobalLock(h) : NULL;
    if (w) {
        ok = WideCharToMultiByte(CP_UTF8, 0, w, -1, out, max, NULL, NULL) > 0; /* grande demais falha, e convite nunca é */
        GlobalUnlock(h);
    }
    CloseClipboard();
    return ok;
}

static void aviso_rede(const WCHAR *txt) {
    MessageBoxW(g_wnd, txt, L"Pets em dupla", MB_OK | MB_ICONWARNING | MB_TOPMOST);
}

static void rede_criar_convite(void) {
    unsigned char rnd[32];
    char url[320];
    RedeConvite c;
    if (BCryptGenRandom(NULL, rnd, sizeof rnd, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0
        || !rede_convite_montar(g_relay, rnd, rnd + 16, url, sizeof url) || !rede_convite_ler(url, &c)) {
        aviso_rede(L"O endere\x00e7o do relay no config.ini ([rede] relay) \x00e9 inv\x00e1lido.");
        return;
    }
    rede_srv_parar();
    if (!rede_ligar(&c)) return;
    copiar_texto(url);
    MessageBoxW(g_wnd, L"Convite copiado. Ele \x00e9 a chave da sala: mande s\x00f3 pra quem vai entrar, e essa pessoa escolhe \x201c" L"Entrar com o convite copiado\x201d no menu.",
                L"Pets em dupla", MB_OK | MB_ICONINFORMATION | MB_TOPMOST);
}

/* o pet vira o servidor da sala: o convite já sai com o IP da rede local, sem config */
static void rede_criar_sala(void) {
    unsigned char rnd[32];
    char url[320], ip[16], relay[48];
    RedeConvite c;
    if (BCryptGenRandom(NULL, rnd, sizeof rnd, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0
        || !rede_convite_montar("ws://127.0.0.1:1", rnd, rnd + 16, url, sizeof url) || !rede_convite_ler(url, &c)) return;
    rede_desligar();
    int porta = rede_srv_iniciar(c.sala, ip);
    if (!porta) {
        aviso_rede(L"N\x00e3o achei uma rede local (Wi-Fi ou cabo) neste PC.");
        return;
    }
    wsprintfA(relay, "ws://%s:%d", ip, porta);
    if (!rede_convite_montar(relay, rnd, rnd + 16, url, sizeof url) || !rede_convite_ler(url, &c) || !rede_ligar(&c)) {
        rede_srv_parar();
        return;
    }
    copiar_texto(url);
    MessageBoxW(g_wnd, L"Sala criada neste PC e convite copiado. Mande s\x00f3 pra quem est\x00e1 na mesma rede; a pessoa escolhe \x201c" L"Entrar com o convite copiado\x201d.\n\nSe o Windows perguntar sobre o firewall, permita na rede privada.",
                L"Pets em dupla", MB_OK | MB_ICONINFORMATION | MB_TOPMOST);
}

static void rede_entrar_com_convite(void) {
    char txt[420];
    RedeConvite c;
    if (!ler_area_de_transferencia(txt, sizeof txt) || !rede_convite_ler(txt, &c)) {
        aviso_rede(L"O texto copiado n\x00e3o \x00e9 um convite v\x00e1lido.");
        return;
    }
    /* o convite escolhe pra onde o pet conecta: quem vai usar confirma o endere\x00e7o */
    WCHAR host[256], pergunta[400];
    MultiByteToWideChar(CP_UTF8, 0, c.host, -1, host, 256);
    wsprintfW(pergunta, L"Conectar em %s?\n\nO seu IP fica vis\x00edvel pra esse servidor e pra quem estiver na sala.", host);
    if (MessageBoxW(g_wnd, pergunta, L"Pets em dupla", MB_YESNO | MB_ICONQUESTION | MB_TOPMOST) != IDYES) return;
    rede_srv_parar();
    rede_ligar(&c);
}

static void aplicar_acoes(void) {
    g_pet.andar = g_usar_andar;
    g_pet.escalar = g_usar_escalar;
    g_pet.dancar = g_usar_dancar;
    g_pet.plataformas = g_usar_plat;
    g_pet.volei = g_usar_volei;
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

/* Desligar: some tudo (pet com o balão, bola, tábuas, cacos, cesta, raio, luta, Wakanda e martelo), param os timers e os sensores,
   o processo segue vivo só com o ícone cinza. As tábuas que você criou voltam no Ligar. */
static void desligar(void) {
    if (g_mouse.ativo) {
        g_mouse.ativo = 0;
        g_mouse.na_uplat = -1;
        ReleaseCapture();
    }
    mostrar_bola(0);
    rede_desligar(); /* sai da dupla: desligado, os timers da rede e do jogo não rodam */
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
    render(); /* desligado: só esconde tábuas, cesta, raio e a luta */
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

/* Lutar agora (menu da bandeja, ou WM_COMMAND IDM_LUTAR na janela principal): a luta na hora, sem digitar
   e mesmo com "Disparar raio enquanto digito" desmarcado (a luta só vem por aqui: digitando é só o raio);
   no ar, ao pousar; dormindo, acorda; sem lugar, o
   raio. Ignorado desligado, com outro bicho ou com o raio ou a luta já em cena. */
static void lutar_agora(void) {
    if (!g_ligado || BICHOS[g_bicho].acao != ACAO_RAIO) return;
    int dormia = g_pet.est == E_DORMINDO;
    if (!pet_lutar_agora(&g_pet, &g_telas, rnd)) return;
    if (dormia) g_dormiu_manual = 0;
    render();
    ligar_rapido();
}

/* Chegada em Wakanda (menu da bandeja, ou WM_COMMAND IDM_WAKANDA na janela principal): como o Lutar agora, a
   cena na hora, sem digitar; no ar, ao pousar; dormindo, acorda; sem lugar nem pro recuo, o raio. Ignorado
   desligado, com outro bicho ou com o raio, a luta ou a Wakanda já em cena. */
static void wakanda_agora(void) {
    if (!g_ligado || BICHOS[g_bicho].acao != ACAO_RAIO) return;
    int dormia = g_pet.est == E_DORMINDO;
    if (!pet_wakanda_agora(&g_pet, &g_telas, rnd)) return;
    if (dormia) g_dormiu_manual = 0;
    render();
    ligar_rapido();
}

/* Cena do martelo (menu da bandeja, ou WM_COMMAND IDM_MARTELO na janela principal): como as outras duas, a cena
   na hora, sem digitar; no ar, ao pousar; dormindo, acorda; sem lugar nem pra ponta oposta do monitor, o raio.
   Ignorado desligado, com outro bicho ou com o raio ou qualquer cena já em andamento. */
static void martelo_agora(void) {
    if (!g_ligado || BICHOS[g_bicho].acao != ACAO_RAIO) return;
    int dormia = g_pet.est == E_DORMINDO;
    if (!pet_martelo_agora(&g_pet, &g_telas, rnd)) return;
    if (dormia) g_dormiu_manual = 0;
    render();
    ligar_rapido();
}

static void ini_extra(int s, WCHAR *out) { wsprintfW(out, L"%s\\config-%d.ini", g_dir_cfg, s); }

static int extra_marcado(int s) {
    WCHAR k[16];
    wsprintfW(k, L"extra%d", s);
    return GetPrivateProfileIntW(L"pet", k, 0, g_ini) != 0;
}

static void extra_marcar(int s, int v) {
    WCHAR k[16];
    wsprintfW(k, L"extra%d", s);
    WritePrivateProfileStringW(L"pet", k, v ? L"1" : L"0", g_ini);
}

static int extra_vivo(int s) { return g_filho[s] && WaitForSingleObject(g_filho[s], 0) == WAIT_TIMEOUT; }

static void extra_parar(int s) {
    if (!g_filho[s]) return;
    if (extra_vivo(s)) {
        TerminateProcess(g_filho[s], 0);
        WaitForSingleObject(g_filho[s], 2000);
    }
    CloseHandle(g_filho[s]);
    g_filho[s] = NULL;
}

static void extra_abrir(int s) {
    WCHAR exe[MAX_PATH], cmd[MAX_PATH + 48];
    if (!GetModuleFileNameW(NULL, exe, MAX_PATH)) return;
    wsprintfW(cmd, L"\"%s\" --extra %d --pai %lu", exe, s, GetCurrentProcessId());
    STARTUPINFOW si = { .cb = sizeof si };
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return;
    CloseHandle(pi.hThread);
    g_filho[s] = pi.hProcess;
}

/* v: 0 = desligado; 1 + i = o bicho i. O bicho do extra fica no config-N.ini dele */
static void extra_definir(int s, int v) {
    extra_parar(s);
    extra_marcar(s, v > 0);
    if (v <= 0) return;
    WCHAR ini[MAX_PATH], b[8];
    ini_extra(s, ini);
    wsprintfW(b, L"%d", v - 1);
    WritePrivateProfileStringW(L"pet", L"bicho", b, ini);
    extra_abrir(s);
}

/* um extra fechado pelo menu dele (Remover este pet) fica desligado também aqui */
static void extra_sincronizar(void) {
    for (int s = 1; s <= 2; s++)
        if (extra_marcado(s) && !extra_vivo(s)) { extra_parar(s); extra_marcar(s, 0); }
}

static void abrir_menu(void) {
    if (!g_extra) extra_sincronizar();
    HMENU m = CreatePopupMenu(), tam = CreatePopupMenu(), acoes = CreatePopupMenu(), bichos = CreatePopupMenu();
    int dormindo = g_pet.est == E_DORMINDO;
    if (!g_extra) {
        AppendMenuW(m, MF_STRING, IDM_LIGAR, g_ligado ? L"Desligar" : L"Ligar");
        AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    }
    if (BICHOS[g_bicho].acao == ACAO_RAIO) { /* cinza desligado ou com o raio ou qualquer cena já em andamento */
        AppendMenuW(m, MF_STRING | (g_ligado && pet_pode_lutar_agora(&g_pet) ? 0 : MF_GRAYED), IDM_LUTAR, L"Lutar agora");
        AppendMenuW(m, MF_STRING | (g_ligado && pet_pode_wakanda(&g_pet) ? 0 : MF_GRAYED), IDM_WAKANDA, L"Chegada em Wakanda");
        AppendMenuW(m, MF_STRING | (g_ligado && pet_pode_martelo(&g_pet) ? 0 : MF_GRAYED), IDM_MARTELO, L"Cena do martelo");
    }
    if (!g_ligado) goto fim; /* desligado: só Ligar, Fechar e (cinza) as três cenas */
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
    AppendMenuW(acoes, MF_STRING | (g_usar_bola && !g_usar_volei ? MF_CHECKED : 0), IDM_BOLA, L"Bola de futebol");
    AppendMenuW(acoes, MF_STRING | (g_usar_bola && g_usar_volei ? MF_CHECKED : 0), IDM_VOLEI, L"Bola de v\x00f4lei");
    AppendMenuW(acoes, MF_STRING | (g_usar_dancar ? MF_CHECKED : 0), IDM_DANCAR, L"Dan\x00e7" L"ar com m\x00fasica");
    AppendMenuW(acoes, MF_STRING | (g_dormir_sozinho ? MF_CHECKED : 0), IDM_DORMIR_SOZINHO, L"Dormir sozinho (5 min sem uso)");
    AppendMenuW(acoes, MF_SEPARATOR, 0, NULL);
    AppendMenuW(acoes, MF_STRING | (g_reagir_claude ? MF_CHECKED : 0), IDM_CLAUDE, L"Reagir ao Claude Code");
    AppendMenuW(acoes, MF_STRING | (g_reagir_musica ? MF_CHECKED : 0), IDM_MUSICA, L"Reagir a m\x00fasica");
    AppendMenuW(acoes, MF_STRING | (g_usar_arremesso ? MF_CHECKED : 0), IDM_ARREMESSAR,
                BICHOS[g_bicho].acao == ACAO_RAIO ? L"Disparar raio enquanto digito" : L"Arremessar enquanto digito");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)acoes, L"A\x00e7\x00f5" L"es autom\x00e1ticas");
    HMENU dupla = CreatePopupMenu();
    AppendMenuW(dupla, MF_STRING | MF_GRAYED, 0,
                !g_rede_ligada ? L"Desconectado" : rede_cli_ativa() ? (rede_alguem_presente() ? L"Conectado, com amigo" : L"Conectado, esperando amigo") : L"Conectando\x2026");
    AppendMenuW(dupla, MF_STRING | (g_solo ? MF_CHECKED : 0), IDM_SOLO, L"Bombinha sozinho (contra o rob\x00f4)");
    AppendMenuW(dupla, MF_STRING, IDM_REDE_SALA, L"Criar sala neste PC (mesma rede)");
    AppendMenuW(dupla, MF_STRING, IDM_REDE_CRIAR, L"Criar convite em servidor externo");
    AppendMenuW(dupla, MF_STRING, IDM_REDE_ENTRAR, L"Entrar com o convite copiado");
    if (g_rede_ligada) AppendMenuW(dupla, MF_STRING | (g_jogo.ativo && !g_solo ? MF_CHECKED : 0), IDM_JOGO, L"Jogar bombinha");
    if (g_rede_ligada) AppendMenuW(dupla, MF_STRING, IDM_REDE_SAIR, L"Desconectar");
    if (!g_extra) AppendMenuW(m, MF_POPUP, (UINT_PTR)dupla, L"Pets em dupla");
    else DestroyMenu(dupla);
    if (!g_extra) {
        HMENU extras = CreatePopupMenu();
        for (int s = 1; s <= 2; s++) {
            HMENU sub = CreatePopupMenu();
            WCHAR ini[MAX_PATH], rot[64];
            ini_extra(s, ini);
            int vivo = extra_vivo(s), atual = GetPrivateProfileIntW(L"pet", L"bicho", 0, ini);
            AppendMenuW(sub, MF_STRING | (vivo ? 0 : MF_CHECKED), IDM_EXTRA0 + (s - 1) * 32, L"Desligado");
            for (int i = 0; i < N_BICHOS; i++)
                AppendMenuW(sub, MF_STRING | (vivo && atual == i ? MF_CHECKED : 0), IDM_EXTRA0 + (s - 1) * 32 + 1 + i, BICHOS[i].nome);
            wsprintfW(rot, L"Pet %d: %s", s + 1, vivo && atual >= 0 && atual < N_BICHOS ? BICHOS[atual].nome : L"desligado");
            AppendMenuW(extras, MF_POPUP, (UINT_PTR)sub, rot);
        }
        AppendMenuW(m, MF_POPUP, (UINT_PTR)extras, L"Pets simult\x00e2neos");
    }
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    if (g_extra) {
    } else if (atualizacao_pronta()) {
        WCHAR novo[48];
        wsprintfW(novo, L"Atualizar para %S", atualizacao_versao());
        AppendMenuW(m, MF_STRING, IDM_ATUALIZAR, novo);
    } else {
        AppendMenuW(m, MF_STRING | (atualizacao_buscando() ? MF_GRAYED : 0), IDM_BUSCAR_ATUALIZACAO,
                    atualizacao_buscando() ? L"Buscando atualiza\x00e7\x00f5" L"es\x2026" : L"Buscar atualiza\x00e7\x00f5" L"es");
    }
    WCHAR versao[48];
    wsprintfW(versao, L"Vers\x00e3o %S", VERSAO_ATUAL);
    AppendMenuW(m, MF_STRING | MF_GRAYED, 0, versao);
fim:
    AppendMenuW(m, MF_STRING, IDM_FECHAR, g_extra ? L"Remover este pet" : L"Fechar");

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
    case IDM_LUTAR: lutar_agora(); break;
    case IDM_WAKANDA: wakanda_agora(); break;
    case IDM_MARTELO: martelo_agora(); break;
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
    case IDM_VOLEI: {
        /* uma bola só: marcar a outra troca o tipo; marcar a que já está ligada desliga */
        int volei = id == IDM_VOLEI;
        g_usar_bola = !(g_usar_bola && g_usar_volei == volei);
        if (g_usar_bola) g_usar_volei = volei;
        g_pet.volei = g_usar_volei;
        salvar_config();
        mostrar_bola(g_usar_bola);
        render_bola();
        break;
    }
    case IDM_PLAT:
        g_usar_plat = !g_usar_plat;
        salvar_config();
        pet_set_plataformas(&g_pet, g_usar_plat); /* as tábuas somem; no voo da subida sozinho, ele desce */
        render();
        break;
    case IDM_ANDAR: g_usar_andar = !g_usar_andar; aplicar_acoes(); break;
    case IDM_ESCALAR: g_usar_escalar = !g_usar_escalar; aplicar_acoes(); break;
    case IDM_DANCAR: g_usar_dancar = !g_usar_dancar; aplicar_acoes(); break;
    case IDM_DORMIR_SOZINHO: g_dormir_sozinho = !g_dormir_sozinho; aplicar_acoes(); break;
    case IDM_ATUALIZAR: aplicar_atualizacao(); break;
    case IDM_BUSCAR_ATUALIZACAO:
        if (atualizacao_buscar() < 0) g_aviso_pend = L"Build local n\x00e3o se atualiza";
        break;
    case IDM_REDE_SALA: rede_criar_sala(); break;
    case IDM_REDE_CRIAR: rede_criar_convite(); break;
    case IDM_REDE_ENTRAR: rede_entrar_com_convite(); break;
    case IDM_JOGO: jogo_alternar(); break;
    case IDM_SOLO: if (g_solo) { jogo_parar(); render(); } else solo_iniciar(); break;
    case IDM_REDE_SAIR: rede_desligar(); break;
    case IDM_FECHAR: DestroyWindow(g_wnd); break;
    default:
        if (id >= IDM_BICHO0 && id < IDM_BICHO0 + N_BICHOS) trocar_bicho(id - IDM_BICHO0);
        else if (id >= IDM_EXTRA0 && id < IDM_EXTRA0 + 64) extra_definir((id - IDM_EXTRA0) / 32 + 1, (id - IDM_EXTRA0) % 32);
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
        else if (w == ID_REDE) tick_rede();
        else if (w == ID_JOGO) tick_jogo();
        else if (w == ID_SOLO) solo_tick();
        return 0;
    case WM_REDE: {
        RedeEvento ev;
        while (rede_cli_ler(&ev)) rede_receber(&ev);
        return 0;
    }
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
        if (h == g_wnd && g_jogo.ativo && !g_bomba_voando && jogo_ha_oponente() && jogo_posso_atirar(&g_jogo, GetTickCount())) {
            SetCapture(h);
            g_mira_ativa = 1;
            GetCursorPos(&g_mira_fim);
            jogo_timer();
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
        if (g_mira_ativa) { GetCursorPos(&g_mira_fim); return 0; } /* o timer do jogo redesenha */
        if (g_mouse.ativo) {
            POINT c;
            GetCursorPos(&c);
            int passou = abs(c.x - g_mouse.inicio.x) > 4 || abs(c.y - g_mouse.inicio.y) > 4;
            if (g_mouse.na_uplat >= 0) {
                if (passou) g_mouse.arrastando = 1;
                if (g_mouse.arrastando) {
                    float vx, vy;
                    registrar_amostra(c);
                    velocidade_soltura(&vx, &vy);
                    plat_mover(&g_uplat, g_mouse.na_uplat, c.x - g_mouse.off.x, c.y - g_mouse.off.y, &g_telas, &g_pet, vx, vy);
                    if (caindo()) ligar_rapido();
                    render();
                }
                return 0;
            }
            if (!g_mouse.arrastando && passou) {
                g_mouse.arrastando = 1;
                if (g_mouse.na_bola) { bola_pegar(&g_bola); rede_bola_tocada(); }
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
        if (g_mira_ativa) {
            g_mira_ativa = 0;
            if (m == WM_LBUTTONUP) {
                int vx, vy;
                GetCursorPos(&g_mira_fim);
                ReleaseCapture();
                if (bomba_mira(g_mira_fim.x - ((LONG)g_pet.x + g_pet.w / 2), g_mira_fim.y - ((LONG)g_pet.y + g_pet.h / 2), &vx, &vy)) jogo_disparar(vx, vy);
            }
            render_jogo();
            return 0;
        }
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
                if (arrastou) pet_soltar_arrasto(&g_pet, &g_telas, vx, vy, rnd); /* o Domm paira; os outros caem */
                else if (m == WM_LBUTTONUP) { g_dormiu_manual = 0; pet_clique(&g_pet, rnd); }
                render();
            }
            ligar_rapido();
        }
        return 0;
    case WM_RBUTTONUP:
        abrir_menu();
        return 0;
    case WM_COMMAND: /* só as três cenas: pra disparar de fora, sem simular teclado */
        if (h == g_wnd && LOWORD(w) == IDM_LUTAR) { lutar_agora(); return 0; }
        if (h == g_wnd && LOWORD(w) == IDM_WAKANDA) { wakanda_agora(); return 0; }
        if (h == g_wnd && LOWORD(w) == IDM_MARTELO) { martelo_agora(); return 0; }
        break;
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
            sincronizar_trovao(); /* a cena acabou com a queda: as janelas dela saem já, não no próximo tick */
            sincronizar_luta();
            sincronizar_wakanda();
            sincronizar_martelo();
            if (g_wbola) bola_soltar(&g_bola, &g_telas, 0, 0);
            ligar_rapido();
        }
        return 0;
    case WM_DESTROY:
        if (h != g_wnd) return 0;
        rede_cli_fechar();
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

/* ---------- rede de segurança da luta ---------- */

/* Não corrige causa conhecida: o travamento relatado (Tór parado na tela, Domm sumido) não reproduziu no
   simulador. Só garante a saída se a cena passar de LUTA_MAX_MS (a luta), WAKANDA_MAX_MS (a Chegada em
   Wakanda) ou MARTELO_MAX_MS (a Cena do martelo), se uma janela de cena (luta, raios do céu, atores da Wakanda,
   feixe, atores do martelo) ficar viva sem cena ou se sobrar janela dessas classes que o main não conhece, e
   anota o estado em luta-trava.log. */
typedef struct { HWND h[8]; int n, nwk, nmt; } Orfas; /* nwk: quantas são da Wakanda (atores ou feixe); nmt: do martelo */

static int janela_conhecida(HWND h) {
    if (h == g_wluta || h == g_wtrovao || h == g_wfeixe) return 1;
    for (int a = 0; a < N_WKA; a++)
        if (h == g_wwk[a]) return 1;
    for (int a = 0; a < N_MTA; a++)
        if (h == g_wmt[a]) return 1;
    return 0;
}

static BOOL CALLBACK juntar_orfa(HWND h, LPARAM l) {
    Orfas *o = (Orfas *)l;
    WCHAR c[32];
    if (janela_conhecida(h) || o->n >= 8 || !GetClassNameW(h, c, 32)) return TRUE;
    int wk = lstrcmpW(c, L"pixel-pet-wakanda") == 0 || lstrcmpW(c, L"pixel-pet-feixe") == 0, mt = lstrcmpW(c, L"pixel-pet-martelo") == 0;
    if (wk || mt || lstrcmpW(c, L"pixel-pet-luta") == 0 || lstrcmpW(c, L"pixel-pet-trovao") == 0) {
        o->h[o->n++] = h;
        o->nwk += wk;
        o->nmt += mt;
    }
    return TRUE;
}

/* uma linha por disparo, até 64 KB: é o que vai dizer o que travou da próxima vez */
static void registrar_trava(const char *motivo, DWORD agora, int orfas) {
    WCHAR cam[MAX_PATH];
    wsprintfW(cam, L"%s\\luta-trava.log", g_dir_cfg);
    HANDLE f = CreateFileW(cam, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER tam;
    if (GetFileSizeEx(f, &tam) && tam.QuadPart < 64 * 1024) {
        const Pet *p = &g_pet;
        SYSTEMTIME st;
        GetLocalTime(&st);
        /* qual cena era: a que está em andamento, senão a do pedido (ou a última janela que sobrou) */
        int mt = pet_em_martelo(p) || (!pet_em_luta(p) && !pet_em_wakanda(p) && (p->raio.cena == CENA_MARTELO || g_wmt[MTA_PORTAL]));
        int wk = !mt && (pet_em_wakanda(p) || (!pet_em_luta(p) && (p->raio.cena == CENA_WAKANDA || g_wfeixe || g_wwk[WKA_TOR])));
        const char *cena = pet_em_luta(p) ? "luta" : pet_em_wakanda(p) ? "wakanda" : pet_em_martelo(p) ? "martelo" : "nenhuma";
        int wk_vis = 0, mt_vis = 0;
        for (int a = 0; a < N_WKA; a++) wk_vis |= g_wwk[a] && IsWindowVisible(g_wwk[a]);
        for (int a = 0; a < N_MTA; a++) mt_vis |= g_wmt[a] && IsWindowVisible(g_wmt[a]);
        DWORD desde = mt ? g_mt_desde : wk ? g_wk_desde : g_luta_desde;
        char b[900];
        int n = wsprintfA(b, "%04d-%02d-%02d %02d:%02d:%02d %s | cena=%s est=%d acao=%d raio=%d luta=%d t=%d/%d wk=%d t=%d/%d"
                          " mt=%d t=%d/%d x=%d y=%d dx=%d dy=%d | cena_ms=%lu rapido=%d ms_desde_tick_rapido=%lu | principal_vis=%d"
                          " luta_vis=%d trovao_vis=%d wk_vis=%d feixe_vis=%d mt_vis=%d manual=%d pedida=%d travessia=%d orfas=%d\r\n",
                          st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, motivo, cena, p->est, p->acao, p->raio.fase,
                          p->luta.fase, p->luta.t, p->luta.n, p->wk.fase, p->wk.t, p->wk.n, p->mt.fase, p->mt.t, p->mt.n, (int)p->x,
                          (int)p->y, mt ? p->mt.dx : wk ? p->wk.dx : p->luta.dx, mt ? p->mt.dy : wk ? p->wk.dy : p->luta.dy,
                          desde ? agora - desde : 0, g_rapido, agora - g_ultimo_rapido, IsWindowVisible(g_wnd) ? 1 : 0,
                          g_wluta && IsWindowVisible(g_wluta) ? 1 : 0, g_wtrovao && IsWindowVisible(g_wtrovao) ? 1 : 0, wk_vis,
                          g_wfeixe && IsWindowVisible(g_wfeixe) ? 1 : 0, mt_vis, p->raio.manual, p->raio.cena,
                          mt ? p->mt.travessia : wk ? p->wk.travessia : p->luta.travessia, orfas);
        DWORD escritos;
        WriteFile(f, b, (DWORD)n, &escritos, NULL);
    }
    CloseHandle(f);
}

/* Roda a cada volta do laço de mensagens (que acorda pelo menos 1x por segundo); confere de 500 em 500 ms.
   Disparou: tira o Domm da cena (se for o limite), destrói as janelas da luta, dos raios, da Wakanda, do martelo e as órfãs,
   mostra a principal de novo no topo, redesenha o Domm nela e rearma os timers. Devolve 1 se disparou. */
static int vigiar_luta(void) {
    DWORD agora = GetTickCount();
    if (!pet_em_luta(&g_pet)) g_luta_desde = 0;
    else if (!g_luta_desde) g_luta_desde = agora ? agora : 1;
    if (!pet_em_wakanda(&g_pet)) g_wk_desde = 0;
    else if (!g_wk_desde) g_wk_desde = agora ? agora : 1;
    if (!pet_em_martelo(&g_pet)) g_mt_desde = 0;
    else if (!g_mt_desde) g_mt_desde = agora ? agora : 1;
    if (agora - g_vigia_luta < 500) return 0;
    g_vigia_luta = agora;
    Orfas o = { 0 };
    EnumThreadWindows(GetCurrentThreadId(), juntar_orfa, (LPARAM)&o);
    int sem_cena = (g_wluta && !(g_ligado && pet_luta_visivel(&g_pet))) || (g_wtrovao && !(g_ligado && pet_trovao_visivel(&g_pet)));
    g_luta_sem_cena = sem_cena ? g_luta_sem_cena + 1 : 0;
    int atores = 0;
    for (int a = 0; a < N_WKA; a++) atores |= g_wwk[a] != NULL;
    int wk_sem = (atores && !(g_ligado && pet_wakanda_visivel(&g_pet))) || (g_wfeixe && !(g_ligado && pet_feixe_visivel(&g_pet)));
    g_wk_sem_cena = wk_sem ? g_wk_sem_cena + 1 : 0;
    int mt_janelas = 0;
    for (int a = 0; a < N_MTA; a++) mt_janelas |= g_wmt[a] != NULL;
    g_mt_sem_cena = mt_janelas && !(g_ligado && pet_martelo_visivel(&g_pet)) ? g_mt_sem_cena + 1 : 0;
    int limite = g_luta_desde && agora - g_luta_desde > LUTA_MAX_MS;
    int limite_wk = g_wk_desde && agora - g_wk_desde > WAKANDA_MAX_MS;
    int limite_mt = g_mt_desde && agora - g_mt_desde > MARTELO_MAX_MS;
    const char *motivo = limite ? "cena passou de LUTA_MAX_MS" : limite_wk ? "cena passou de WAKANDA_MAX_MS"
                       : limite_mt ? "cena passou de MARTELO_MAX_MS"
                       : g_luta_sem_cena >= 2 ? "janela da luta sem cena" : g_wk_sem_cena >= 2 ? "janela da wakanda sem cena"
                       : g_mt_sem_cena >= 2 ? "janela do martelo sem cena"
                       : o.n > o.nwk + o.nmt ? "janela da luta orfa" : o.nwk ? "janela da wakanda orfa"
                       : o.nmt ? "janela do martelo orfa" : NULL;
    if (!motivo) return 0;
    registrar_trava(motivo, agora, o.n);
    if (limite) luta_abortar(&g_pet);
    if (limite_wk) wakanda_abortar(&g_pet);
    if (limite_mt) martelo_abortar(&g_pet);
    soltar_luta();
    soltar_trovao();
    soltar_wakanda();
    soltar_martelo();
    for (int i = 0; i < o.n; i++) DestroyWindow(o.h[i]);
    g_luta_desde = g_wk_desde = g_mt_desde = 0;
    g_luta_sem_cena = g_wk_sem_cena = g_mt_sem_cena = 0;
    if (!g_ligado) return 1;
    if (!IsWindowVisible(g_wnd)) ShowWindow(g_wnd, SW_SHOWNOACTIVATE);
    SetWindowPos(g_wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    render();
    KillTimer(g_wnd, ID_RAPIDO); /* se o rápido morreu com o g_rapido marcado, o ligar_rapido não rearmaria */
    g_rapido = 0;
    acordar_tudo();
    return 1;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    (void)prev; (void)show;
    /* qualquer "--hook ..." termina aqui: nunca abrir o pet a partir de um hook */
    if (strncmp(cmd, "--hook", 6) == 0 && (cmd[6] == 0 || cmd[6] == ' ')) return modo_hook(cmd + 6);

    if (strncmp(cmd, "--extra ", 8) == 0) {
        g_extra = cmd[8] - '0';
        if (g_extra < 1 || g_extra > 2) return 0;
        const char *pai = strstr(cmd, "--pai ");
        if (pai) g_pai = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)atol(pai + 6));
    }
    WCHAR nome_mutex[40];
    wsprintfW(nome_mutex, g_extra ? L"Local\\pixel-pet-extra-%d" : L"Local\\pixel-pet", g_extra);
    for (int t = 0;; t++) {
        g_mutex = CreateMutexW(NULL, TRUE, nome_mutex);
        if (GetLastError() != ERROR_ALREADY_EXISTS) break;
        CloseHandle(g_mutex);
        g_mutex = NULL;
        if (!g_extra || t >= 25) return 0; /* o extra espera o antigo fechar (atualização) */
        Sleep(200);
    }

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
    wc.lpszClassName = L"pixel-pet-raio";
    RegisterClassW(&wc);
    wc.lpszClassName = L"pixel-pet-luta";
    RegisterClassW(&wc);
    wc.lpszClassName = L"pixel-pet-trovao";
    RegisterClassW(&wc);
    wc.lpszClassName = L"pixel-pet-wakanda";
    RegisterClassW(&wc);
    wc.lpszClassName = L"pixel-pet-feixe";
    RegisterClassW(&wc);
    wc.lpszClassName = L"pixel-pet-martelo";
    RegisterClassW(&wc);
    wc.lpszClassName = L"pixel-pet";
    g_wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
                            wc.lpszClassName, L"Pixel Pet", WS_POPUP, 0, 0, 1, 1, NULL, NULL, inst, NULL);
    g_msg_taskbar = RegisterWindowMessageW(L"TaskbarCreated");

    pet_init(&g_pet, SPR_W, SPR_H, 0, 0);
    g_pet.na_frente = raio_encontra_pet;
    g_pet.chao_em = chao_em; /* a cesta só aparece onde o chão continua embaixo dela */
    pet_set_acao(&g_pet, BICHOS[g_bicho].acao);
    pet_set_subida(&g_pet, BICHOS[g_bicho].subida);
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
    if (!g_extra) adicionar_bandeja();
    if (g_ligado) acordar_tudo();
    if (!g_extra) atualizacao_iniciar();

    /* hooks do pet e registro de sessões do Claude Code: qualquer mudança reavalia o sinal */
    const WCHAR *pastas[] = { g_dir_ativo, g_dir_sessoes };
    HANDLE vigias[2];
    int n = 0;
    for (int i = 0; i < 2; i++) {
        if (!pastas[i][0]) continue;
        HANDLE v = FindFirstChangeNotificationW(pastas[i], FALSE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE);
        if (v != INVALID_HANDLE_VALUE) vigias[n++] = v;
    }
    vizinhos_iniciar();
    if (!g_extra) for (int e = 1; e <= 2; e++) if (extra_marcado(e)) extra_abrir(e);
    MSG msg;
    for (;;) {
        /* acorda pelo menos 1x por segundo, com mensagem ou sem: a rede de segurança da luta roda mesmo
           se os timers pararem */
        DWORD r = MsgWaitForMultipleObjects(n, vigias, FALSE, 1000, QS_ALLINPUT);
        if (r < WAIT_OBJECT_0 + (DWORD)n) {
            aplicar_sinal_claude();
            FindNextChangeNotification(vigias[r - WAIT_OBJECT_0]);
            /* segue pras mensagens: as que chegaram junto com o sinal já não acordariam o MsgWait */
        }
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                for (int i = 0; i < n; i++) FindCloseChangeNotification(vigias[i]);
                if (g_mutex) ReleaseMutex(g_mutex);
                if (!g_extra) { extra_parar(1); extra_parar(2); }
                hd_encerrar();
                return 0;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        vigiar_luta();
        vizinhos_tick();
        if (g_pai && WaitForSingleObject(g_pai, 0) == WAIT_OBJECT_0) return 0; /* o principal saiu */
    }
}

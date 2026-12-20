#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <dwmapi.h>
#include <mmdeviceapi.h>
#include <tlhelp32.h>
#include <bcrypt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "pet.h"
#include "bomba.h"
#include "rede_cli.h"
#include "rede_srv.h"
#include "sprites.h"
#include "bichos.h"
#include "original_anim.h"
#include "hd.h"
#include "skin.h"
_Static_assert(HD_N_POSES == N_POSES && HD_SPR_W == SPR_W && HD_SPR_H == SPR_H && HD_P_PARADO == P_PARADO, "hd.h dessincronizado");
#include "versao.h"
#include "atualizar.h"
#include "camera.h"
#include "camera_net.h"
#include "ponte_net.h"
#include "avisos.h"
#include "lembretes_md.h"
#include "versiculos.h"
#include "biblia.h"
#include "outlook_net.h"
#include "agente.h"
#include "cli_proc.h"
#include "clima_net.h"

#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((DPI_AWARENESS_CONTEXT)-4)
#endif

/* ID_SENSORES: 1x por segundo, música e digitação (era o timer só do áudio) */
enum { ID_RAPIDO = 1, ID_LENTO = 2, ID_SENSORES = 3, ID_REDE = 4, ID_JOGO = 5, ID_SOLO = 6, ID_CAMERA = 7, ID_CASA = 8, ID_PONTE = 9, ID_ROTINA = 10, ID_AVISOS = 11, ID_CLIMA = 12, ID_BARRA = 13, ID_CHAO = 14 };
#define SKIN_PCT_MIN 50
#define SKIN_PCT_MAX 300
#define MAX_SKINS 16 /* quantas pastas de skins\ o menu mostra */
enum { IDM_DORMIR = 100, IDM_CHAMAR, IDM_TAM_P, IDM_TAM_M, IDM_TAM_G, IDM_CLAUDE, IDM_MUSICA, IDM_BOLA, IDM_PLAT, IDM_ANDAR, IDM_ESCALAR,
       IDM_DANCAR, IDM_DORMIR_SOZINHO, IDM_CRIAR_PLAT, IDM_JOGO, IDM_SOLO, IDM_REDE_SALA, IDM_REDE_CRIAR, IDM_REDE_ENTRAR, IDM_REDE_SAIR, IDM_ATUALIZAR, IDM_FECHAR,
       IDM_ARREMESSAR, IDM_LIGAR,
       IDM_LUTAR = 124, /* Lutar agora: também por WM_COMMAND de fora, na janela principal (classe pixel-pet) */
       IDM_WAKANDA = 125, /* Chegada em Wakanda: idem */
       IDM_MARTELO = 126, /* Cena do martelo: idem */
       IDM_VOLEI, IDM_BUSCAR_ATUALIZACAO, IDM_JANELA, IDM_OLHAR_JANELA, IDM_ROTINA, IDM_SENTAR, IDM_ESCALAR_AGORA, IDM_TAM_MINI, IDM_STANDBY,
       IDM_ARROTO = 140, /* Arrotar fogo agora (Bender) */
       IDM_CAM0 = 300, /* + índice em CAMERAS */
       IDM_PONTE = 320, IDM_CLIMA = 325, IDM_AVISO0 = 330, IDM_LEMBRETES_EDITAR = 345, IDM_VERSICULOS_EDITAR, IDM_VERSICULO_AGORA,
       IDM_SKIN0 = 360, IDM_SKINS_PASTA = IDM_SKIN0 + MAX_SKINS, IDM_AG_PERGUNTAR, IDM_AG_LIGAR, IDM_AG_EMAIL, IDM_SKIN_MENOS, IDM_SKIN_MAIS,
       IDM_AG_MOTOR0 = 390, /* + AgMotor */
       IDM_INICIAR = 398, /* Iniciar com o Windows */
       IDM_EXTRA0 = 400, /* 400 + 32 * (extra - 1) + (0 = desligado, 1 + bicho) */
       IDM_ALVO0 = 500, /* + pet: de quem é a grade de bichinhos da janela */
       IDM_FORCAR0 = 600, /* + FORCA_*: força uma ação do pet, pra teste */
       IDM_ABA0 = 650,    /* + aba da janela */
       IDM_ADD_PET = 660, IDM_AVISO_TESTE, IDM_LEMBRETE_TESTE,
       IDM_REM_PET0 = 670, /* + extra: tira o pet */
       IDM_BICHO0 = 200 };
#define WM_BANDEJA      (WM_APP + 1)
#define WM_REDE         (WM_APP + 2)
#define WM_CAMERA       (WM_APP + 3) /* wParam = ok, lParam = CamFoto * (quem recebe libera) */
#define WM_PONTE_FOTO   (WM_APP + 4) /* wParam = índice | ok << 8, lParam = CamFoto * */
#define WM_PONTE_ROTA   (WM_APP + 5) /* lParam = PonteRotas * */
#define WM_CLIMA        (WM_APP + 6) /* wParam = trabalhos; lParam = ClimaRes * */
#define WM_OUTLOOK      (WM_APP + 7) /* lParam = OutlookRes * */
#define WM_CLI          (WM_APP + 8) /* wParam = canal; lParam = CliRes * */
#define TICK_MS         100
#define TICK_QUEDA_MS   33
#define OCIOSO_MS       (5 * 60 * 1000)
#define AVISO_TICKS     70 /* ~7 s de balão a 10 fps */
#define VALIDADE_SINAL  (15ULL * 60 * 10000000) /* 15 min em unidades de FILETIME */
#define MAX_JANELAS     256

/* Cada pet é uma thread com as janelas, os timers e o estado dela: o que é DO_PET existe uma vez por pet. O que é só
   static vale pro processo, e só o principal mexe (ou tem trava) */
#define DO_PET static _Thread_local

DO_PET HWND g_wnd, g_wbola;
static HANDLE g_mutex;
#define MAX_EXTRA 3
DO_PET int g_extra;      /* 0 = pet principal; 1..MAX_EXTRA = um extra, com o config-N.ini dele */
static struct {
    HANDLE fio;          /* só o principal mexe */
    HWND volatile wnd;   /* a janela dele, NULL enquanto não abriu ou depois que fechou */
    volatile LONG parar;
} g_fios[MAX_EXTRA + 1];
DO_PET Pet g_pet;
DO_PET Bola g_bola;
DO_PET int g_usar_bola, g_usar_volei, g_usar_plat = 1, g_quadros; /* volei: a bola ligada é a de vôlei */
DO_PET int g_usar_andar = 1, g_usar_escalar = 1, g_usar_dancar = 1, g_dormir_sozinho = 1;
DO_PET int g_bicho; /* índice em BICHOS[] */
DO_PET SkinAberta *g_skin; /* desenha no lugar do g_bicho; NULL = nenhuma */
DO_PET WCHAR g_skin_pasta[64]; /* o skin= do config, mesmo que a pasta tenha sumido */
DO_PET char g_relay[256]; /* [rede] relay no config.ini */
DO_PET const WCHAR *g_aviso_txt;  /* o balão do pensando diz isso em vez do texto do bicho */
DO_PET const WCHAR *g_aviso_pend; /* aviso esperando o pet ficar à toa */
DO_PET int g_aviso_dado;     /* já avisou nesta execução */
DO_PET HWND g_wplat[MAX_PLAT];
DO_PET PlatUsuario g_uplat;
DO_PET HWND g_wuplat[MAX_PLAT_USUARIO];
DO_PET Cacos g_cacos;
DO_PET HWND g_wcaco[MAX_CACOS];
DO_PET Telas g_telas;
DO_PET Ret g_janelas[MAX_JANELAS];
DO_PET int g_njanelas;
DO_PET int g_tamanho = 4, g_esc, g_ml, g_mt, g_mb, g_ww, g_wh; /* esc = px por pixel do sprite */
DO_PET int g_skin_pct = 100; /* o - e o + da janela: [skin_tamanho] no config.ini, um por skin */
DO_PET int g_alto;           /* px que a skin ou o Bender passa da altura dos bichos HD: o que fica na cabeça sobe isso */
DO_PET int g_reagir_musica = 1, g_musica_ativa, g_audio_leituras;
DO_PET DetectorMusica g_det;
DO_PET int g_usar_arremesso = 1, g_digitando;
DO_PET int g_usar_rotina; /* [pet] rotina=: cama de noite, almoço ao meio-dia */
DO_PET DWORD g_ult_mexida; /* último clique no pet ou menu aberto, pra rotina esperar */
DO_PET int g_usar_janela; /* [pet] janela=: a janela de casa aparece sozinha */
DO_PET DetectorDigitacao g_digit;
DO_PET struct { DWORD entrada; POINT cursor; int valida; } g_leitura; /* a leitura anterior */
DO_PET int g_ligado = 1, g_apareceu; /* Ligar/Desligar na bandeja; apareceu: já entrou na tela uma vez */
DO_PET HWND g_wcesta;
DO_PET HDC g_cesta_dc;
DO_PET HBITMAP g_cesta_dib;
DO_PET HGDIOBJ g_cesta_orig;
DO_PET unsigned *g_cesta_px;
DO_PET int g_cesta_desenho = -1; /* quadro e lado já desenhados na DIB */
DO_PET POINT g_cesta_pos;
DO_PET HWND g_wraio; /* janela do raio (bicho com ACAO_RAIO), no mesmo padrão da cesta */
DO_PET HDC g_raio_dc;
DO_PET HBITMAP g_raio_dib;
DO_PET HGDIOBJ g_raio_orig;
DO_PET unsigned *g_raio_px;
DO_PET HWND g_wluta; /* janela da luta com o Tór (ACAO_RAIO); a DIB e o DC só existem durante a cena */
DO_PET HDC g_luta_dc;
DO_PET HBITMAP g_luta_dib;
DO_PET HGDIOBJ g_luta_orig;
DO_PET unsigned *g_luta_px;
DO_PET int g_luta_dw, g_luta_dh, g_luta_w, g_luta_h; /* tamanho da DIB; parte usada neste quadro */
DO_PET Ret g_luta_ret;                               /* onde a janela está na tela */
/* raios do céu na investida: janela do tamanho da área de trabalho inteira, com a DIB, o DC, a grade do
   pet.c e, por coluna da grade, as linhas pintadas no desenho que está na tela (pra apagar só elas) */
DO_PET HWND g_wtrovao;
DO_PET HDC g_trovao_dc;
DO_PET HBITMAP g_trovao_dib;
DO_PET HGDIOBJ g_trovao_orig;
DO_PET unsigned *g_trovao_px;
DO_PET char *g_trovao_grade;
DO_PET int (*g_trovao_sujo)[2];
DO_PET int g_trovao_gw, g_trovao_gh, g_trovao_w, g_trovao_h, g_trovao_troca, g_trovao_falhou;
DO_PET double g_trovao_quando; /* quando o desenho atual foi pra tela (ms) */
DO_PET Ret g_trovao_ret;
/* rede de segurança da luta (vigiar_luta): quando a cena começou (0 = fora dela), última conferência,
   conferências seguidas com a janela da luta viva sem cena, e o último tick do timer rápido (pro log) */
DO_PET DWORD g_luta_desde, g_vigia_luta, g_ultimo_rapido;
DO_PET int g_luta_sem_cena;
/* Chegada em Wakanda: uma janela por ator (Grut, Tór, Roque) e a do feixe, criadas na cena e destruídas no fim
   (ou num aborto). Os atores pintam numa DIB só (a grade dos efeitos, LUTA_GW x LUTA_GH pixels do sprite), uma
   vez cada, antes do UpdateLayeredWindow de cada janela; o feixe tem a DIB e a grade dele. A rede de segurança
   conta o tempo da cena (g_wk_desde) e as conferências com janela da cena viva fora dela. */
DO_PET HWND g_wwk[N_WKA], g_wfeixe;
DO_PET HDC g_wk_dc, g_feixe_dc;
DO_PET HBITMAP g_wk_dib, g_feixe_dib;
DO_PET HGDIOBJ g_wk_orig, g_feixe_orig;
DO_PET unsigned *g_wk_px, *g_feixe_px;
DO_PET int g_wk_dw, g_wk_dh, g_feixe_gw, g_feixe_gh, g_feixe_falhou;
DO_PET char *g_feixe_grade;
DO_PET Ret g_wk_ret[N_WKA], g_feixe_ret;
DO_PET DWORD g_wk_desde;
DO_PET int g_wk_sem_cena;
/* Cena do martelo: uma janela por ator (portal, Tór, Tanus, Capitão e martelo, de baixo pra cima), criadas no
   começo da cena e destruídas no fim (ou num aborto); o feixe da saída é a janela do feixe da Wakanda. Os
   atores pintam numa DIB só, que cresce até o maior (o Tór com o balão), uma vez cada, antes do
   UpdateLayeredWindow de cada janela. A rede de segurança conta o tempo da cena (g_mt_desde) e as conferências
   com janela dela viva fora dela. */
DO_PET HWND g_wmt[N_MTA];
DO_PET HDC g_mt_dc;
DO_PET HBITMAP g_mt_dib;
DO_PET HGDIOBJ g_mt_orig;
DO_PET unsigned *g_mt_px;
DO_PET int g_mt_dw, g_mt_dh, g_mt_balao; /* tamanho da DIB; o balão do Tór foi pintado no último quadro */
DO_PET Ret g_mt_ret[N_MTA];
DO_PET DWORD g_mt_desde;
DO_PET int g_mt_sem_cena;
/* IAudioMeterInformation: o header do mingw só declara pra C++; basta o começo da vtable */
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG (STDMETHODCALLTYPE *Release)(void *);
    HRESULT (STDMETHODCALLTYPE *GetPeakValue)(void *, float *);
} MedidorVtbl;
typedef struct { const MedidorVtbl *lpVtbl; } Medidor;
DO_PET Medidor *g_medidor;
DO_PET int g_reagir_claude = 1, g_claude_ativo, g_dormiu_manual, g_rapido, g_fase_z, g_clique_bordao;
DO_PET HDC g_memdc;
DO_PET HBITMAP g_dib;
DO_PET HGDIOBJ g_bmp_original;
DO_PET unsigned *g_px;
DO_PET HFONT g_fonte;
DO_PET HDC g_bola_dc;
DO_PET HBITMAP g_bola_dib;
DO_PET HGDIOBJ g_bola_orig;
DO_PET unsigned *g_bola_px;
DO_PET HDC g_plat_dc;
DO_PET HBITMAP g_plat_dib;
DO_PET HGDIOBJ g_plat_orig;
DO_PET unsigned *g_plat_px;
DO_PET UINT g_msg_taskbar;
DO_PET NOTIFYICONDATAW g_nid;
DO_PET WCHAR g_dir_cfg[MAX_PATH], g_ini[MAX_PATH], g_dir_ativo[MAX_PATH], g_dir_sessoes[MAX_PATH], g_dir_agente[MAX_PATH];
DO_PET char g_dir_agente8[MAX_PATH * 3];
#define N_AMOSTRAS 8
DO_PET struct {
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

DO_PET unsigned g_semente;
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
DO_PET int g_bicho_cor = -1; /* paleta do pet de um colega enquanto ele é desenhado; -1 = o meu */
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
    wsprintfW(g_dir_agente, L"%s\\agente", g_dir_cfg);
    WideCharToMultiByte(CP_UTF8, 0, g_dir_agente, -1, g_dir_agente8, sizeof g_dir_agente8, NULL, NULL);
    CreateDirectoryW(g_dir_cfg, NULL);
    CreateDirectoryW(g_dir_ativo, NULL);

    /* só leitura: a pasta é do Claude Code, o pet nunca cria nada lá */
    DWORD n = GetEnvironmentVariableW(L"CLAUDE_CONFIG_DIR", base, MAX_PATH);
    if (n > 0 && n < MAX_PATH) wsprintfW(g_dir_sessoes, L"%s\\sessions", base);
    else if ((n = GetEnvironmentVariableW(L"USERPROFILE", base, MAX_PATH)) > 0 && n < MAX_PATH)
        wsprintfW(g_dir_sessoes, L"%s\\.claude\\sessions", base);
}

/* só o nome de uma pasta dentro de skins\, nunca um caminho */
static SkinAberta *skin_da_pasta(const WCHAR *pasta) {
    WCHAR dir[MAX_PATH];
    if (!pasta[0] || pasta[0] == L'.' || wcspbrk(pasta, L"\\/:") || lstrlenW(g_dir_cfg) + lstrlenW(pasta) + 8 >= MAX_PATH) return NULL;
    wsprintfW(dir, L"%s\\skins\\%s", g_dir_cfg, pasta);
    return skin_abrir(dir);
}

static void skin_ler_pct(void) {
    g_skin_pct = g_skin ? GetPrivateProfileIntW(L"skin_tamanho", g_skin_pasta, 100, g_ini) : 100;
    if (g_skin_pct < SKIN_PCT_MIN || g_skin_pct > SKIN_PCT_MAX) g_skin_pct = 100;
}

static void ler_config(void) {
    g_tamanho = GetPrivateProfileIntW(L"pet", L"tamanho", 4, g_ini);
    if (g_tamanho < 2 || g_tamanho > 5) g_tamanho = 4;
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
    g_usar_janela = GetPrivateProfileIntW(L"pet", L"janela", 0, g_ini) != 0;
    g_usar_rotina = GetPrivateProfileIntW(L"pet", L"rotina", 0, g_ini) != 0;
    g_ligado = GetPrivateProfileIntW(L"pet", L"ligado", 1, g_ini) != 0;
    WCHAR relay[256];
    GetPrivateProfileStringW(L"rede", L"relay", L"ws://127.0.0.1:8080", relay, 256, g_ini);
    if (!WideCharToMultiByte(CP_UTF8, 0, relay, -1, g_relay, sizeof g_relay, NULL, NULL)) lstrcpyA(g_relay, "ws://127.0.0.1:8080");
    g_bicho = GetPrivateProfileIntW(L"pet", L"bicho", 0, g_ini);
    if (g_bicho < 0 || g_bicho >= N_BICHOS) g_bicho = 0;
    GetPrivateProfileStringW(L"pet", L"skin", L"", g_skin_pasta, NQ(g_skin_pasta), g_ini);
    g_skin = skin_da_pasta(g_skin_pasta);
    skin_ler_pct();
}

/* Iniciar com o Windows: a verdade é um atalho na pasta Inicializar do usuário (sem admin e sem mexer no registro); o config.ini não guarda nada disso */
static const GUID CLSID_ATALHO = { 0x00021401, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_ATALHO = { 0x000214F9, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_ARQUIVO = { 0x0000010B, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };

static int atalho_inicio(WCHAR *lnk) {
    WCHAR pasta[MAX_PATH];
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_STARTUP, NULL, SHGFP_TYPE_CURRENT, pasta))) return 0;
    wsprintfW(lnk, L"%s\\pixel-pet.lnk", pasta);
    return 1;
}

static int inicio_windows_ligado(void) {
    WCHAR lnk[MAX_PATH + 16];
    return atalho_inicio(lnk) && GetFileAttributesW(lnk) != INVALID_FILE_ATTRIBUTES;
}

static void inicio_windows_definir(int ligar) {
    WCHAR lnk[MAX_PATH + 16], exe[MAX_PATH], dir[MAX_PATH];
    if (!atalho_inicio(lnk)) return;
    if (!ligar) {
        DeleteFileW(lnk);
        return;
    }
    DWORD n = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (!n || n >= MAX_PATH) return;
    lstrcpyW(dir, exe);
    WCHAR *barra = wcsrchr(dir, L'\\');
    if (barra) *barra = 0;
    IShellLinkW *atalho;
    if (FAILED(CoCreateInstance(&CLSID_ATALHO, NULL, CLSCTX_INPROC_SERVER, &IID_ATALHO, (void **)&atalho))) return;
    IShellLinkW_SetPath(atalho, exe);
    IShellLinkW_SetWorkingDirectory(atalho, dir);
    IPersistFile *arq;
    if (SUCCEEDED(IShellLinkW_QueryInterface(atalho, &IID_ARQUIVO, (void **)&arq))) {
        IPersistFile_Save(arq, lnk, TRUE);
        IPersistFile_Release(arq);
    }
    IShellLinkW_Release(atalho);
}

static void salvar_config(void) {
    WritePrivateProfileStringW(L"pet", L"skin", g_skin_pasta[0] ? g_skin_pasta : NULL, g_ini);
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
    WritePrivateProfileStringW(L"pet", L"janela", g_usar_janela ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"pet", L"rotina", g_usar_rotina ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"pet", L"ligado", g_ligado ? L"1" : L"0", g_ini);
    wsprintfW(v, L"%d", g_bicho);
    WritePrivateProfileStringW(L"pet", L"bicho", v, g_ini);
}

#include "claude_sinal.c" /* sinal do Claude Code e modo hook */

/* ---------- área, janelas e superfície ---------- */

/* dpi de um monitor (GetDpiForMonitor do shcore, carregado na primeira vez); 0 = não deu pra saber */
typedef HRESULT (WINAPI *FnDpiMonitor)(HMONITOR, int, UINT *, UINT *);
static int dpi_do_monitor(HMONITOR mon) {
    DO_PET FnDpiMonitor fn;
    DO_PET int carregou;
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
    DWORD dono = 0;
    if (h == g_wnd || h == g_wbola || indice_plataforma(h) >= 0 || indice_plat_usuario(h) >= 0 || !IsWindowVisible(h) || IsIconic(h)) return TRUE;
    GetWindowThreadProcessId(h, &dono);
    if (dono == GetCurrentProcessId()) return TRUE; /* de outro pet: não é chão, e pedir o texto dela esperaria a thread dele */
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
    Ret sup[MAX_PLAT + MAX_PLAT_USUARIO + MAX_JANELAS];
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

/* pés no topo de uma janela da lista: ela pode ser movida ou fechada a qualquer momento */
static int pet_em_janela(void) {
    int x = (int)g_pet.x + g_pet.w / 2, pes = (int)g_pet.y + g_pet.h;
    for (int i = 0; i < g_njanelas; i++)
        if (g_janelas[i].t == pes && x >= g_janelas[i].l && x < g_janelas[i].r) return 1;
    return 0;
}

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

static int skin_alt_px(void) { return skin_altura(skin_info(g_skin), g_esc, g_skin_pct); }

#include "balao_tela.c" /* balão arredondado das skins */

/* centrado: em cima da cabeça (bordão do raio); senão começa em x e, sem espaço à direita na tela, vai
   pro lado esquerdo da cabeça (pensando) */
static void desenhar_balao(const WCHAR *txt, int x, int y_base, int centrado) {
    if (desenhar_balao_suave(txt, x, y_base, centrado)) return;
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
        SetWindowPos(*wnd, g_wnd, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); /* atrás do pet: a perna passa na frente */
    } else if (quer) {
        RECT atual;
        GetWindowRect(*wnd, &atual);
        if (atual.left != r->l || atual.top != r->t)
            SetWindowPos(*wnd, g_wnd ? g_wnd : HWND_TOPMOST, r->l, r->t, 0, 0,
                         SWP_NOSIZE | SWP_NOACTIVATE | (g_wnd ? 0 : SWP_NOZORDER));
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
    char grade[RAIO_GH][RAIO_GW];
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

static void casa_passo(void), casa_pediu(void), casa_fim(int falha); /* casa_tela.c, mais abaixo */
static int casa_ativa(void);
static void balao_seguir(void);
static int precisa_timer(void);
static void ligar_rapido(void);
static void parar_rapido_se_pode(void);
static void render(void);
#include "rotina_tela.c" /* cama e almoço */

/* o aceno trocado por uma animação que só o bicho HD tem (soco, carta, espreguiçar); 0 = o aceno mesmo */
DO_PET int g_troca;
DO_PET unsigned long long g_skin_fim_ate; /* até quando toca o "terminando" da skin; 0 = não toca */

static void trocar_aceno(int pose, int ticks) {
    if (g_pet.est != E_ACENO || !hd_tem(pose)) return;
    g_troca = pose;
    g_pet.duracao = ticks;
}

static SkPapel papel_da_pose(const Pet *p, int pose) {
    static const SkPapel PAPEL[HD_N_TODAS] = { /* sem linha = parado */
        [P_ANDAR] = SK_ANDAR, [P_SENTADO] = SK_SENTADO, [P_DORMINDO] = SK_DORMINDO, [P_PEGO] = SK_PEGO, [P_CAINDO] = SK_CAINDO,
        [P_POUSO] = SK_POUSO, [P_PULO] = SK_PULO, [P_ACENO] = SK_ACENO, [P_TRABALHANDO] = SK_TRABALHANDO,
        [P_ESCALANDO] = SK_ESCALANDO, [P_CHUTANDO] = SK_CHUTANDO, [P_OUVINDO] = SK_OUVINDO, [P_SAQUE] = SK_PULO,
        [P_ARREMESSO] = SK_PULO, [HD_CAMA] = SK_CAMA, [HD_ALMOCO] = SK_ALMOCO, [HD_CARTA] = SK_CARTA, [HD_SOCO] = SK_SOCO,
        [HD_ESPREGUICAR] = SK_ESPREGUICAR, [HD_COSTAS] = SK_COSTAS,
    };
    if (p->est == E_PENSANDO) return SK_PENSANDO;
    return p->est == E_CORRENDO ? SK_CORRENDO : PAPEL[pose];
}

static int desenhar_skin(const Pet *p, int pose, int fone, int esp, int oy) {
    DO_PET int est_ant = -1, t_ant;
    if (!g_skin) return 0;
    unsigned long long agora = GetTickCount64();
    int novo = p->est != (Estado)est_ant || p->tempo_estado < t_ant;
    /* parou de trabalhar: toca o "terminando" da skin, se tiver, enquanto ele continua parado */
    if (est_ant == E_TRABALHANDO && p->est != E_TRABALHANDO && skin_tem(g_skin, SK_TERMINANDO))
        g_skin_fim_ate = agora + (unsigned long long)skin_info(g_skin)->p[SK_TERMINANDO].quadros * 1000 / (unsigned)skin_info(g_skin)->fps;
    est_ant = p->est;
    t_ant = p->tempo_estado;
    if (p->est != E_PARADO) g_skin_fim_ate = 0;
    return skin_desenhar(g_skin, g_skin_fim_ate > agora ? SK_TERMINANDO : papel_da_pose(p, pose), fone, esp, novo, agora, skin_alt_px(), g_px, g_ww, g_wh,
                         g_ml + g_pet.w / 2, g_mt + g_pet.h + oy);
}

typedef struct { HWND antes, alvo; int achou; } BarraAcima;

/* de cima pra baixo na ordem z, até chegar no pet: para na primeira barra de tarefas que o cobre */
static BOOL CALLBACK enum_barra(HWND h, LPARAM l) {
    BarraAcima *b = (BarraAcima *)l;
    WCHAR classe[32];
    RECT r, pet, x;
    if (h == g_wnd) return FALSE;
    if (GetClassNameW(h, classe, 32) && (!lstrcmpW(classe, L"Shell_TrayWnd") || !lstrcmpW(classe, L"Shell_SecondaryTrayWnd"))
        && IsWindowVisible(h) && GetWindowRect(h, &r) && GetWindowRect(g_wnd, &pet) && IntersectRect(&x, &r, &pet)) {
        b->alvo = b->antes;
        b->achou = 1;
        return FALSE;
    }
    b->antes = h;
    return TRUE;
}

/* perna pendurada: o desenho passa da linha dos pés (skin com assento=, Bender sentado) */
static int perna_pendurada(void) {
    int y = g_mt + g_pet.h + g_esc;
    if (!g_px || y >= g_wh) return 0;
    for (int x = 0; x < g_ww; x++) if (g_px[y * g_ww + x] >> 24) return 1;
    return 0;
}

/* sentada no chão da tela, a perna passa na frente da barra; clicada, a barra volta pra cima, então confere de novo */
static void perna_na_frente(void) {
    DO_PET int vigiando;
    POINT meio = { (LONG)g_pet.x + g_pet.w / 2, (LONG)g_pet.y + g_pet.h / 2 };
    if (!perna_pendurada() || (int)g_pet.y + g_pet.h + g_esc <= tela_do_ponto(meio).b) {
        if (vigiando) KillTimer(g_wnd, ID_BARRA);
        vigiando = 0;
        return;
    }
    BarraAcima b = { 0 };
    EnumWindows(enum_barra, (LPARAM)&b);
    if (b.achou) SetWindowPos(g_wnd, b.alvo ? b.alvo : HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetTimer(g_wnd, ID_BARRA, 250, NULL);
    vigiando = 1;
}

/* o Original tem roteiro próprio pra digitar, dormir e dançar, contado do começo do estado */
static int desenhar_original(const Pet *p, int pose, int fone, int esp, int oy) {
    DO_PET int est_ant = -1;
    DO_PET ULONGLONG desde;
    ULONGLONG agora = GetTickCount64();
    if (p->est != (Estado)est_ant) { est_ant = p->est; desde = agora; }
    if (g_skin || g_bicho != BICHO_ORIGINAL) return 0;
    const PassoOrig *r;
    int n, volta;
    if (pose == P_TRABALHANDO) { r = fone ? ORIG_TRABALHO_FONE : ORIG_TRABALHO; n = NQ(ORIG_TRABALHO); volta = ORIG_TRABALHO_VOLTA; }
    else if (pose == P_DORMINDO) { r = fone ? ORIG_SONO_FONE : ORIG_SONO; n = NQ(ORIG_SONO); volta = ORIG_SONO_VOLTA; }
    else if (pose == P_OUVINDO) { r = ORIG_DANCA; n = NQ(ORIG_DANCA); volta = ORIG_DANCA_VOLTA; }
    else return 0;
    int q = roteiro_quadro(r, n, volta, (agora - desde) / 100);
    desenhar_sprite(SPR_ORIG[q], ORIG_W, ORIG_H, g_ml - ORIG_MARGEM * g_esc, g_mt + oy - ORIG_TOPO * g_esc, g_esc, esp, cor_pet);
    return 1;
}

/* gira o matiz do quadro pronto; a matriz é linear, então vale direto no pixel premultiplicado, e cinza continua cinza */
static void girar_matiz(unsigned *px, int n, int graus) {
    double a = graus * 3.14159265358979 / 180.0, c = cos(a), s = sin(a);
    float m[3][3] = {
        { (float)(0.213 + c * 0.787 - s * 0.213), (float)(0.715 - c * 0.715 - s * 0.715), (float)(0.072 - c * 0.072 + s * 0.928) },
        { (float)(0.213 - c * 0.213 + s * 0.143), (float)(0.715 + c * 0.285 + s * 0.140), (float)(0.072 - c * 0.072 - s * 0.283) },
        { (float)(0.213 - c * 0.213 - s * 0.787), (float)(0.715 - c * 0.715 + s * 0.715), (float)(0.072 + c * 0.928 + s * 0.072) },
    };
    for (int i = 0; i < n; i++) {
        unsigned v = px[i], al = v >> 24;
        if (!al) continue;
        float r = (float)((v >> 16) & 255), g = (float)((v >> 8) & 255), b = (float)(v & 255), o[3];
        for (int k = 0; k < 3; k++) {
            o[k] = m[k][0] * r + m[k][1] * g + m[k][2] * b;
            if (o[k] < 0) o[k] = 0;
            if (o[k] > (float)al) o[k] = (float)al;
        }
        px[i] = al << 24 | (unsigned)(o[0] + 0.5f) << 16 | (unsigned)(o[1] + 0.5f) << 8 | (unsigned)(o[2] + 0.5f);
    }
}

static void render(void) {
    casa_passo(); /* a janela de casa acompanha o pet: chegou, saiu */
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
    int topo = g_mt - g_alto; /* a altura da cabeça */
    int t = p->tempo_estado, ox = 0, oy = 0, esp = p->dir < 0, giro = 0;
    int fone = pet_com_fone(p), usar_fone = fone, pose = P_PARADO, qi = 0;
    const Bicho *b = &BICHOS[g_bicho];

    switch (p->est) {
    case E_ANDANDO:     pose = P_ANDAR; qi = t / 2; break;
    case E_SENTADO:     pose = P_SENTADO; break;
    case E_DORMINDO:    pose = P_DORMINDO; qi = g_fase_z & 1; break;
    case E_ALMOCO:      pose = P_SENTADO; break;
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
    case E_ESCALANDO:   pose = P_ESCALANDO; qi = t / 3; esp = g_skin ? p->dir < 0 : 0; break; /* skin sobe de lado: vira pro lado da parede */
    case E_JANELA:      pose = P_ESCALANDO; esp = 0; break; /* de costas, olhando a janela de casa */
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
        if (p->acao == ACAO_ARROTO) {
            if (pet_arroto_chama(p)) {
                pose = P_ARREMESSO;
                qi = p->arroto.t / 3;
                esp = p->arroto.lado < 0;
            } else {
                pose = P_PARADO;
            }
            break;
        }
        int papel = arremesso_quadro(p);
        if (papel < N_ARQ && ps[P_ARREMESSO].n == N_ARQ) { pose = P_ARREMESSO; qi = papel; }
        else papel_generico(papel, &pose, &qi, &giro);
        break;
    }
    default:            pose = P_PARADO; break;
    }

    if (p->est != E_ACENO) g_troca = 0;
    if (g_troca == HD_SOCO) { pose = HD_SOCO; qi = t / 2 < 6 ? t / 2 : 5; }
    else if (g_troca == HD_CARTA) { pose = HD_CARTA; qi = t / 8 < 3 ? t / 8 : 2; }
    else if (g_troca == HD_ESPREGUICAR) { pose = HD_ESPREGUICAR; qi = t / 8 < 4 ? t / 8 : 3; }
    if (p->cama && hd_tem(HD_CAMA)) { pose = HD_CAMA; esp = 0; }
    else if (p->cama) oy = -CAMA_SOBE * g_esc;
    if (p->est == E_ALMOCO && hd_tem(HD_ALMOCO)) { pose = HD_ALMOCO; qi = g_fase_z / 3; }
    if (p->est == E_JANELA && hd_tem(HD_COSTAS)) pose = HD_COSTAS;
    rotina_atras(p);
    int hd = hd_id_por_nome(b->nome);
    if (desenhar_skin(p, pose, fone, esp, oy) || desenhar_original(p, pose, fone, esp, oy)) ;
    else if (hd < 0 || !hd_desenhar(hd, pose, qi, usar_fone, giro, esp, g_px, g_ww, g_wh, g_ml + ox, g_mt + oy, g_esc)) {
        const Pose *ps = usar_fone ? b->fone : b->pose;
        if (pose >= N_POSES) { pose = p->cama ? P_DORMINDO : P_PARADO; qi = 0; } /* o HD falhou */
        const char *const *q = ps[pose].q[(qi >= 0 ? qi : 0) % ps[pose].n];
        if (giro) desenhar_girado(q, giro, g_ml + ox, g_mt + oy, g_esc, esp);
        else desenhar_sprite(q, SPR_W, SPR_H, g_ml + ox, g_mt + oy, g_esc, esp, cor_pet);
    }

    rotina_na_frente(p);
    if (p->standby_matiz) girar_matiz(g_px, g_ww * g_wh, p->standby_matiz); /* só o corpo: balão e efeitos vêm depois */
    if (g_skin) topo += skin_desce(g_skin);

    if (fone) {
        /* duas notinhas subindo, defasadas, uma de cada lado da cabeça */
        int s = (g_esc + 1) / 2;
        for (int k = 0; k < 2; k++) {
            int fase = (p->ticks + k * 10) % 20;
            int nx = k ? g_ml - NOTA_W * s : g_ml + g_pet.w;
            desenhar_sprite(SPR_NOTA, NOTA_W, NOTA_H, nx, topo + 4 * g_esc - fase * g_esc, s, 0, cor);
        }
    }

    if (p->est == E_DORMINDO) {
        /* dois Z (ou 0/1 pro sonho binário) subindo e indo pro lado, defasados, como as notinhas */
        int s = (g_esc + 1) / 2;
        int bin = !g_skin && (b->efeitos & EF_SONO_BINARIO) != 0;
        for (int k = 0; k < 2; k++) {
            int fase = (g_fase_z + k * 10) % 20;
            int zx = g_ml + g_pet.w * 3 / 4 + fase * s / 2;
            int zy = (p->cama || !g_skin ? g_mt : topo) + oy + 2 * g_esc - fase * g_esc * 3 / 4;
            const char *const *glifo = bin ? (((g_fase_z / 10 + k) & 1) ? SPR_UM : SPR_ZERO) : SPR_LETRA_Z;
            desenhar_sprite(glifo, Z_T, Z_T, zx, zy, s, 0, cor);
        }
    }

    if (!g_skin && (b->efeitos & EF_FUMACA) && p->est != E_DORMINDO && p->est != E_ESCALANDO && p->est != E_PEGO
        && p->est != E_CAINDO && p->est != E_JANELA && p->est != E_ALMOCO && !pet_arroto_chama(p)) {
        /* duas nuvenzinhas suaves de fumaça subindo do charuto enquanto acordado */
        int base_x = esp ? (g_ml + 2 * g_esc) : (g_ml + g_pet.w - 2 * g_esc);
        int base_y = g_mt + oy + (p->est == E_SENTADO ? 3 * g_esc : 1 * g_esc);
        for (int k = 0; k < 2; k++) {
            int fase = (p->ticks + k * 12) % 24;
            int fx = base_x + (esp ? -1 : 1) * (fase * g_esc / 7) + ((fase / 4) & 1 ? g_esc / 2 : -g_esc / 2);
            int fy = base_y - fase * g_esc * 2 / 3;
            if (hd >= 0) {
                /* nuvenzinha translúcida suave em pré-multiplicado BGRA (combina com os sprites HD) */
                int rad = (g_esc * (9 + fase / 3)) / 10;
                if (rad < 2) rad = 2;
                int a_max = (24 - fase) * 155 / 24;
                for (int dy = -rad; dy <= rad; dy++) {
                    int py = fy + dy;
                    if (py < 0 || py >= g_wh) continue;
                    for (int dx = -rad; dx <= rad; dx++) {
                        int px_x = fx + dx;
                        if (px_x < 0 || px_x >= g_ww) continue;
                        int d2 = dx * dx + dy * dy, r2 = rad * rad;
                        if (d2 > r2) continue;
                        unsigned a = (unsigned)(a_max * (r2 - d2) / r2);
                        if (!a) continue;
                        unsigned dst_p = g_px[py * g_ww + px_x], inv = 255 - a;
                        unsigned nr = (218 * a / 255) + ((dst_p >> 16 & 255) * inv + 127) / 255;
                        unsigned ng = (224 * a / 255) + ((dst_p >> 8  & 255) * inv + 127) / 255;
                        unsigned nb = (234 * a / 255) + ((dst_p       & 255) * inv + 127) / 255;
                        unsigned na = a + ((dst_p >> 24) * inv + 127) / 255;
                        if (na > 255) na = 255;
                        if (nr > na) nr = na;
                        if (ng > na) ng = na;
                        if (nb > na) nb = na;
                        g_px[py * g_ww + px_x] = na << 24 | nr << 16 | ng << 8 | nb;
                    }
                }
            } else {
                int s = (g_esc + 1) / 2;
                desenhar_sprite(SPR_FUMACA[fase >= 10 ? 1 : 0], Z_T, Z_T, fx, fy, s, 0, cor);
            }
        }
    }

    if (p->est != E_PENSANDO) g_aviso_txt = NULL;
    if (p->est == E_PENSANDO) {
        int s = g_esc;
        int ex = g_ml + g_pet.w / 2 - EST_T * s / 2, ey = topo - EST_T * s - s;
        if (g_bicho == BICHO_JINBE) desenhar_sprite(SPR_BOLHAS[(t / 2) % NQ(SPR_BOLHAS)], EST_T, EST_T, ex, ey, s, 0, cor_pet);
        else desenhar_sprite(SPR_ESTRELA[(t / 2) % NQ(SPR_ESTRELA)], EST_T, EST_T, ex, ey, s, 0, cor);
        const WCHAR *txt = g_aviso_txt;
        if (!txt && !g_skin && (b->efeitos & EF_CLIQUE_BORDAO) && b->nbordoes > 0)
            txt = b->bordoes[g_clique_bordao % b->nbordoes];
        if (!txt) txt = b->pensando ? b->pensando : L"Cerebrando\x2026";
        desenhar_balao(txt, g_ml + g_pet.w - g_esc * 3, ey + EST_T * s / 2, 0);
    }

    /* bordão do raio: do disparo até o fim da pausa, em cima da cabeça */
    int bordao = pet_bordao(p);
    if (bordao >= 0 && b->nbordoes > 0) desenhar_balao(b->bordoes[bordao % b->nbordoes], 0, topo - (p->acao == ACAO_ARROTO ? 4 * g_esc : 0), 1); /* o fogo sai da boca */

    POINT pos = { (LONG)p->x - g_ml, (LONG)p->y - g_mt }, zero = { 0, 0 };
    SIZE tam = { g_ww, g_wh };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_wnd, NULL, &pos, &tam, g_memdc, &zero, 0, &bf, ULW_ALPHA);
    perna_na_frente();
    balao_seguir();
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

/* a janela do pet; com skin, com lugar pro maior quadro dela, e pro pulo */
static void criar_superficie_pet(void) {
    g_ml = 32 * g_esc;
    g_mt = 14 * g_esc;
    g_mb = 8 * g_esc; /* folga abaixo dos pés para pernas penduradas na beirada (ex.: Bender sentado) */
    g_alto = g_skin ? 0 : hd_sobra(hd_id_por_nome(BICHOS[g_bicho].nome), g_esc);
    g_mt += g_alto + (g_alto ? 4 * g_esc : 0);
    if (g_skin) {
        int lado, cima, alt = skin_alt_px();
        skin_alcance(skin_info(g_skin), alt, &lado, &cima);
        if (alt > SKIN_ALT * g_esc) g_alto = alt - SKIN_ALT * g_esc;
        g_mt += g_alto;
        if (g_mt < cima + 7 * g_esc - g_pet.h) g_mt = cima + 7 * g_esc - g_pet.h;
        if (g_ml < lado - g_pet.w / 2) g_ml = lado - g_pet.w / 2;
    }
    g_ww = g_pet.w + 2 * g_ml;
    if (g_skin && g_mb < skin_abaixo(skin_info(g_skin), skin_alt_px())) g_mb = skin_abaixo(skin_info(g_skin), skin_alt_px());
    g_wh = g_pet.h + g_mt + g_mb;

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
    criar_superficie_pet();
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
    SetTimer(g_wnd, ID_LENTO, g_pet.est == E_DORMINDO || g_pet.est == E_ALMOCO ? 200 : 3000 + rnd() % 5000, NULL);
    SetTimer(g_wnd, ID_CHAO, TICK_MS, NULL);
}

/* 30 fps só com o bicho (ou a bola) na mão ou no ar, ou sacando; o resto se vira com 10 fps. */
static int intervalo_desejado(void) {
    return a_30fps() || g_pet.est == E_PEGO || pet_sacando(&g_pet) || bola_ativa() || cacos_ativos(&g_cacos) ? TICK_QUEDA_MS : TICK_MS;
}

static int precisa_timer(void) {
    return pet_precisa_timer(&g_pet) || bola_ativa() || cacos_ativos(&g_cacos) || (g_skin && skin_descendo(g_skin)) || (g_skin && g_skin_fim_ate > GetTickCount64())
        || (!g_skin && (BICHOS[g_bicho].efeitos & EF_FUMACA) && g_ligado && g_pet.est != E_DORMINDO);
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

/* algum programa usando o microfone agora? Varre o ConsentStore\microphone do usuário (apps da loja) e a
   subchave NonPackaged (programas comuns: Teams, Zoom, navegador...) */
static int varrer_microfone(HKEY h, int recursivo) {
    WCHAR nome[512];
    for (DWORD i = 0;; i++) {
        DWORD n = ARRAYSIZE(nome);
        if (RegEnumKeyExW(h, i, nome, &n, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) return 0;
        HKEY sub;
        if (RegOpenKeyExW(h, nome, 0, KEY_READ, &sub) != ERROR_SUCCESS) continue;
        unsigned long long ini = 0, fim = 0;
        DWORD t1 = sizeof ini, t2 = sizeof fim;
        int achou = 0;
        if (recursivo && !lstrcmpiW(nome, L"NonPackaged")) achou = varrer_microfone(sub, 0);
        else if (RegQueryValueExW(sub, L"LastUsedTimeStart", NULL, NULL, (BYTE *)&ini, &t1) == ERROR_SUCCESS &&
                 RegQueryValueExW(sub, L"LastUsedTimeStop", NULL, NULL, (BYTE *)&fim, &t2) == ERROR_SUCCESS)
            achou = ini != 0 && fim == 0; /* começou e ainda não parou */
        RegCloseKey(sub);
        if (achou) return 1;
    }
}

static int em_chamada(void) {
    HKEY h;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\microphone",
                      0, KEY_READ, &h) != ERROR_SUCCESS)
        return 0;
    int r = varrer_microfone(h, 1);
    RegCloseKey(h);
    return r;
}

static void tick_sensores(void) {
    if (g_reagir_musica && em_chamada()) { /* a voz da reunião não é música */
        g_det = (DetectorMusica){ 0 };
        aplicar_musica(0);
    } else if (g_reagir_musica) aplicar_musica(detector_musica(&g_det, ler_pico()));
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
    if (precisa_timer()) ligar_rapido(); /* o render pode ter armado o "terminando" da skin */
    parar_rapido_se_pode();
}

static void vizinhos_tick(void);
static void rede_bola_tocada(void); /* a bola foi chutada ou pega aqui: este pet vira o dono dela na dupla */

static void tick_rapido(void) {
    g_quadros++;
    vizinhos_tick();
    g_ultimo_rapido = GetTickCount();
    if (caindo() || bola_ativa() ? g_quadros % 3 == 0 : pet_em_janela() || g_quadros % 20 == 0) atualizar_janelas();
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

/* em cima de uma janela com o timer rápido desligado: reage na hora se ela sumir ou se mexer */
static void tick_chao(void) {
    if (g_rapido || !pet_em_janela()) return;
    checar_chao();
    if (precisa_timer()) ligar_rapido();
    render();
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
#include "rede_tela.c" /* pets em dupla, vizinhos e bombinha */

static void tick_lento(void) {
    LASTINPUTINFO li = { sizeof li, 0 };
    GetLastInputInfo(&li);
    int ocioso = GetTickCount() - li.dwTime > OCIOSO_MS;

    /* rede de segurança do vigia: cobre a pasta de sessões que só passou a existir depois do pet */
    if (g_pet.est != E_DORMINDO && g_pet.est != E_ALMOCO) aplicar_sinal_claude();

    /* a troca em si fica no menu; aqui só avisa, uma vez, quando ele está à toa. A resposta da busca é uma só,
       e quem pediu foi o principal */
    if (!g_extra && atualizacao_pronta() && !g_aviso_dado && !g_mouse.ativo && pet_pensar(&g_pet, AVISO_TICKS)) {
        g_aviso_dado = 1;
        g_aviso_txt = L"Chegou novidade!";
    }
    if (!g_extra) switch (atualizacao_resultado()) {
    case 1: g_aviso_pend = L"J\x00e1 est\x00e1 na vers\x00e3o mais nova!"; break;
    case 2: g_aviso_pend = L"N\x00e3o consegui buscar agora\x2026"; break;
    case 3: g_aviso_pend = L"Chegou novidade!"; break;
    }
    if (g_aviso_pend && !g_mouse.ativo && pet_pensar(&g_pet, AVISO_TICKS)) {
        g_aviso_txt = g_aviso_pend;
        g_aviso_pend = NULL;
    }

    if (g_pet.est == E_DORMINDO || g_pet.est == E_ALMOCO) {
        if (++g_fase_z % 5 == 0) {
            if (!ocioso && !g_dormiu_manual && !g_pet.cama) pet_acordar(&g_pet);
            if (!g_rapido) checar_chao();
        }
    } else if (ocioso && g_dormir_sozinho && !g_claude_ativo && !g_musica_ativa && !pet_lutando_a_mao(&g_pet)) {
        pet_dormir(&g_pet); /* a luta pedida no menu (ou por WM_COMMAND, sem ninguém mexendo) vai até o fim */
    } else {
        if (!g_rapido) checar_chao();
        pet_ver_tabua(&g_pet, &g_uplat);
        vizinhos_tick();
        if (!casa_ativa()) pet_decidir(&g_pet, &g_telas, rnd);
        if (g_pet.pediu_janela) { g_pet.pediu_janela = 0; casa_pediu(); }
    }
    render();
    agendar_lento();
    if (precisa_timer()) ligar_rapido();
}

#include "camera_tela.c" /* widgets das câmeras */
#include "casa_tela.c" /* janela de casa */
#include "ponte_tela.c" /* widget da Terceira Ponte */
#include "avisos_tela.c" /* balão de avisos */
#include "lembretes_tela.c" /* lembretes do usuário */
#include "versiculos_tela.c" /* versículos do dia */
#include "outlook_tela.c" /* reuniões e e-mails do Outlook */
#include "agente_tela.c" /* perguntas à IA e resumo de e-mail */
#include "clima_tela.c" /* tempo e ar */

#include "menu.c" /* bandeja e menu */
#include "config_tela.c" /* janela de configurações */

/* ---------- janela ---------- */

/* só com o agente ligado: sem ele, dois cliques são dois cliques */
static int duplo_clique(void) {
    DO_PET DWORD ant;
    DO_PET int teve;
    DWORD agora = GetTickCount();
    int duplo = g_ag.ligado && teve && agora - ant <= GetDoubleClickTime();
    ant = agora;
    teve = !duplo;
    return duplo;
}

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
        else if (w == ID_CAMERA) tick_cameras();
        else if (w == ID_CASA) tick_casa();
        else if (w == ID_PONTE) ponte_agendar();
        else if (w == ID_ROTINA) tick_rotina();
        else if (w == ID_AVISOS) tick_avisos();
        else if (w == ID_CLIMA) clima_agendar();
        else if (w == ID_BARRA) perna_na_frente();
        else if (w == ID_CHAO) tick_chao();
        return 0;
    case WM_REDE: {
        RedeEvento ev;
        while (rede_cli_ler(&ev)) rede_receber(&ev);
        return 0;
    }
    case WM_CAMERA:
        cam_chegou((int)w, (CamFoto *)l);
        return 0;
    case WM_PONTE_FOTO:
        ponte_foto_chegou(w, (CamFoto *)l);
        return 0;
    case WM_CLI:
        agente_chegou((int)w, (CliRes *)l);
        return 0;
    case WM_HOTKEY:
        if (w == AG_ATALHO) agente_abrir();
        return 0;
    case WM_OUTLOOK:
        outlook_chegou((OutlookRes *)l);
        return 0;
    case WM_CLIMA:
        clima_chegou((int)w, (ClimaRes *)l);
        return 0;
    case WM_PONTE_ROTA:
        ponte_rotas_chegou((PonteRotas *)l);
        return 0;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_LBUTTONDOWN:
        g_ult_mexida = GetTickCount();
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
                else if (m == WM_LBUTTONUP && duplo_clique()) agente_abrir();
                else if (m == WM_LBUTTONUP) {
                    g_dormiu_manual = 0;
                    g_clique_bordao = (int)(rnd() & 0x7FFFFFFF);
                    pet_clique(&g_pet, rnd);
                    g_troca = 0;
                    if (hd_tem(HD_SOCO) && (rnd() & 1)) trocar_aceno(HD_SOCO, 14);
                }
                render();
            }
            ligar_rapido();
        }
        return 0;
    case WM_RBUTTONUP:
        config_abrir(0);
        return 0;
    case WM_COMMAND: /* só as três cenas: pra disparar de fora, sem simular teclado */
        if (h == g_wnd && LOWORD(w) == IDM_LUTAR) { lutar_agora(); return 0; }
        if (h == g_wnd && LOWORD(w) == IDM_WAKANDA) { wakanda_agora(); return 0; }
        if (h == g_wnd && LOWORD(w) == IDM_MARTELO) { martelo_agora(); return 0; }
        if (h == g_wnd && LOWORD(w) == IDM_ARROTO) { arroto_agora(); return 0; }
        break;
    case WM_BANDEJA:
        if (LOWORD(l) == WM_RBUTTONUP || LOWORD(l) == WM_LBUTTONUP) config_abrir(1);
        else if (LOWORD(l) == NIN_BALLOONUSERCLICK && !g_ligado) ligar(); /* clicou na notificação de um aviso guardado */
        return 0;
    case WM_DPICHANGED:
        if (h != g_wnd) return 0; /* bola e plataformas seguem a escala do pet */
        casa_fim(0);
        criar_superficie();
        render();
        ligar_rapido(); /* a tábua embaixo dele pode ter sumido */
        return 0;
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
        if (h == g_wnd && (m == WM_DISPLAYCHANGE || w == SPI_SETWORKAREA)) {
            atualizar_telas();
            casa_fim(0);
            cam_telas_mudaram();
            ponte_telas_mudaram();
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
        if (g_extra) { PostQuitMessage(0); return 0; } /* rede e bandeja são do principal */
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

static void registrar_classes(HINSTANCE inst) {
    static const struct { const WCHAR *nome; WNDPROC proc; } CLASSES[] = {
        { L"pixel-pet", wndproc }, { L"pixel-pet-bola", wndproc }, { L"pixel-pet-plat", wndproc }, { L"pixel-pet-cesta", wndproc },
        { L"pixel-pet-raio", wndproc }, { L"pixel-pet-luta", wndproc }, { L"pixel-pet-trovao", wndproc },
        { L"pixel-pet-wakanda", wndproc }, { L"pixel-pet-feixe", wndproc }, { L"pixel-pet-martelo", wndproc },
        { L"pixel-pet-casa", wndproc }, { L"pixel-pet-camera", cam_proc }, { L"pixel-pet-ponte", ponte_proc },
        { L"pixel-pet-aviso", balao_proc }, { L"pixel-pet-pergunta", ag_proc }, { L"pixel-pet-config", cfg_proc },
    };
    WNDCLASSW wc = { .hInstance = inst, .hCursor = LoadCursorW(NULL, IDC_HAND) };
    for (int i = 0; i < NQ(CLASSES); i++) {
        wc.lpszClassName = CLASSES[i].nome;
        wc.lpfnWndProc = CLASSES[i].proc;
        RegisterClassW(&wc);
    }
}

static void pet_nascer(HINSTANCE inst) {
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    g_semente = (GetTickCount() ^ (unsigned)g_extra * 0x9E3779B9u) | 1; /* extras abrem no mesmo instante */
    montar_caminhos();
    ler_config();
    avisos_ler_config();
    agente_ler_config();
    if (!g_extra) {
        ponte_net_config(g_ini);
        clima_net_config(g_ini);
    }
    clima_ler_config();
    atualizar_telas();

    g_wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
                            L"pixel-pet", L"Pixel Pet", WS_POPUP, 0, 0, 1, 1, NULL, NULL, inst, NULL);
    g_msg_taskbar = g_extra ? 0 : RegisterWindowMessageW(L"TaskbarCreated");

    pet_init(&g_pet, SPR_W, SPR_H, 0, 0);
    g_pet.na_frente = raio_encontra_pet;
    g_pet.chao_em = chao_em; /* a cesta só aparece onde o chão continua embaixo dela */
    pet_set_acao(&g_pet, BICHOS[g_bicho].acao);
    pet_set_subida(&g_pet, BICHOS[g_bicho].subida);
    g_pet.ritmo = ritmo_do_bicho();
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
    if (!g_extra) adicionar_bandeja();
    if (g_ligado) acordar_tudo();
    agente_configurar(); /* e o timer dos avisos: desligado, eles ainda se guardam */
    vizinhos_iniciar();
}

/* até a janela do pet fechar */
static void pet_viver(void) {
    /* hooks do pet e registro de sessões do Claude Code: qualquer mudança reavalia o sinal */
    const WCHAR *pastas[] = { g_dir_ativo, g_dir_sessoes };
    HANDLE vigias[2];
    int n = 0, vivo = 1;
    for (int i = 0; i < 2; i++) {
        if (!pastas[i][0]) continue;
        HANDLE v = FindFirstChangeNotificationW(pastas[i], FALSE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE);
        if (v != INVALID_HANDLE_VALUE) vigias[n++] = v;
    }
    MSG msg;
    while (vivo) {
        /* acorda pelo menos 1x por segundo, com mensagem ou sem: a rede de segurança da luta roda mesmo
           se os timers pararem */
        DWORD r = MsgWaitForMultipleObjects(n, vigias, FALSE, 1000, QS_ALLINPUT);
        if (r < WAIT_OBJECT_0 + (DWORD)n) {
            aplicar_sinal_claude();
            FindNextChangeNotification(vigias[r - WAIT_OBJECT_0]);
            /* segue pras mensagens: as que chegaram junto com o sinal já não acordariam o MsgWait */
        }
        if (g_extra && g_fios[g_extra].parar && IsWindow(g_wnd)) DestroyWindow(g_wnd);
        while (vivo && PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { vivo = 0; break; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!vivo) break;
        vigiar_luta();
        vizinhos_tick();
    }
    for (int i = 0; i < n; i++) FindCloseChangeNotification(vigias[i]);
}

static void tela_soltar(HDC *dc, HBITMAP *dib, HGDIOBJ orig, unsigned **px) {
    dib_soltar(dc, dib, orig);
    *px = NULL;
}

/* o extra fechou e o processo segue: devolve o que era dele. As janelas que sobrarem o Windows fecha com a thread */
static void pet_enterrar(void) {
    g_ligado = 0; /* nada que feche agora volta a desenhar */
    vizinhos_sair();
    if (g_cfg.wnd) DestroyWindow(g_cfg.wnd);
    jogo_soltar();
    balao_fechar();
    soltar_dib_cesta();
    soltar_dib_raio();
    soltar_luta();
    soltar_trovao();
    soltar_wakanda();
    soltar_martelo();
    if (g_cesta_dc) DeleteDC(g_cesta_dc);
    if (g_raio_dc) DeleteDC(g_raio_dc);
    tela_soltar(&g_bola_dc, &g_bola_dib, g_bola_orig, &g_bola_px);
    tela_soltar(&g_plat_dc, &g_plat_dib, g_plat_orig, &g_plat_px);
    tela_soltar(&g_memdc, &g_dib, g_bmp_original, &g_px);
    if (g_fonte) DeleteObject(g_fonte);
    soltar_medidor();
    fechar_skin();
    hd_soltar();
    CoUninitialize();
}

static DWORD WINAPI extra_vida(LPVOID s) {
    g_extra = (int)(INT_PTR)s;
    pet_nascer(GetModuleHandleW(NULL));
    g_fios[g_extra].wnd = g_wnd;
    if (g_wnd) pet_viver();
    g_fios[g_extra].wnd = NULL;
    pet_enterrar();
    return 0;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    (void)prev; (void)show;
    /* qualquer "--hook ..." termina aqui: nunca abrir o pet a partir de um hook */
    if (strncmp(cmd, "--hook", 6) == 0 && (cmd[6] == 0 || cmd[6] == ' ')) return modo_hook(cmd + 6);
    if (strncmp(cmd, "--extra", 7) == 0) return 0; /* versão antiga, de um processo por pet, no meio da atualização */

    g_mutex = CreateMutexW(NULL, TRUE, L"Local\\pixel-pet");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    registrar_classes(inst);
    pet_nascer(inst);
    atualizacao_iniciar();
    for (int e = 1; e <= MAX_EXTRA; e++) if (extra_marcado(e)) extra_abrir(e);
    pet_viver();
    if (g_mutex) ReleaseMutex(g_mutex);
    for (int e = 1; e <= MAX_EXTRA; e++) extra_mandar_parar(e); /* todos juntos, pra não esperar um por um */
    int todos = 1;
    for (int e = 1; e <= MAX_EXTRA; e++) todos &= extra_parar(e);
    fechar_skin();
    if (todos) hd_encerrar(); /* com um ainda vivo, o GDI+ fica: o fim do processo limpa */
    return 0;
}

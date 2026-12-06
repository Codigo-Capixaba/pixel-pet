#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#include "rede_cli.h"

#include <winhttp.h>
#include <string.h>

#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif

#define FILA_MAX 256
#define T_DADO 0
#define T_ENTROU 1
#define T_SAIU 2
#define T_BEMVINDO 3

static CRITICAL_SECTION g_cs;
static int g_cs_pronto;
static RedeEvento g_fila[FILA_MAX];
static int g_ini, g_n;
static HWND g_janela;
static UINT g_aviso;
static RedeConvite g_convite;
static HANDLE g_thread;
static HINTERNET g_ws; /* só vale entre o upgrade e o fechamento; protegido por g_cs */
static volatile LONG g_geracao; /* sobe a cada conexão e a cada fechamento: a thread velha não mexe no que não é dela */

static void empilhar(LONG geracao, int tipo, int slot, const unsigned char *pacote) {
    int era_vazia;
    EnterCriticalSection(&g_cs);
    if (geracao != g_geracao) { LeaveCriticalSection(&g_cs); return; }
    era_vazia = g_n == 0;
    if (g_n < FILA_MAX) {
        RedeEvento *e = &g_fila[(g_ini + g_n++) % FILA_MAX];
        e->tipo = tipo;
        e->slot = slot;
        if (pacote) memcpy(e->pacote, pacote, REDE_TAM_PACOTE);
    }
    LeaveCriticalSection(&g_cs);
    if (era_vazia) PostMessageW(g_janela, g_aviso, 0, 0);
}

/* o que o relay manda: [0,slot,pacote], [1,slot], [2,slot], [3,slot]; o resto é descartado */
static void tratar(LONG geracao, const unsigned char *b, DWORD n) {
    if (n < 2 || b[1] >= REDE_MAX_PEERS) return;
    if (b[0] == T_DADO && n == 2 + REDE_TAM_PACOTE) empilhar(geracao, REDE_EV_DADO, b[1], b + 2);
    else if (n == 2 && b[0] == T_ENTROU) empilhar(geracao, REDE_EV_ENTROU, b[1], NULL);
    else if (n == 2 && b[0] == T_SAIU) empilhar(geracao, REDE_EV_SAIU, b[1], NULL);
    else if (n == 2 && b[0] == T_BEMVINDO) empilhar(geracao, REDE_EV_BEMVINDO, b[1], NULL);
}

static DWORD WINAPI rodar(LPVOID arg) {
    LONG geracao = (LONG)(LONG_PTR)arg;
    WCHAR host[256], caminho[64];
    MultiByteToWideChar(CP_UTF8, 0, g_convite.host, -1, host, 256);
    MultiByteToWideChar(CP_UTF8, 0, "/?sala=", -1, caminho, 64);
    int n = lstrlenW(caminho);
    MultiByteToWideChar(CP_UTF8, 0, g_convite.sala, -1, caminho + n, 64 - n);

    HINTERNET s = WinHttpOpen(L"pixel-pet", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0);
    if (!s) s = WinHttpOpen(L"pixel-pet", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    HINTERNET c = NULL, r = NULL, ws = NULL;
    if (s) {
        WinHttpSetTimeouts(s, 5000, 5000, 5000, 0); /* receber sem limite: o pet pode ficar quieto */
        c = WinHttpConnect(s, host, (INTERNET_PORT)g_convite.porta, 0);
    }
    if (c) r = WinHttpOpenRequest(c, L"GET", caminho, NULL, NULL, NULL, g_convite.seguro ? WINHTTP_FLAG_SECURE : 0);
    if (r && WinHttpSetOption(r, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, NULL, 0)
        && WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, NULL, 0, 0, 0) && WinHttpReceiveResponse(r, NULL))
        ws = WinHttpWebSocketCompleteUpgrade(r, 0);
    if (r) WinHttpCloseHandle(r);

    if (ws) {
        EnterCriticalSection(&g_cs);
        int vale = geracao == g_geracao;
        if (vale) g_ws = ws;
        LeaveCriticalSection(&g_cs);
        if (!vale) { WinHttpCloseHandle(ws); ws = NULL; }
    }
    if (ws) {
        BYTE buf[128];
        DWORD total = 0, lido = 0;
        WINHTTP_WEB_SOCKET_BUFFER_TYPE tipo;
        while (WinHttpWebSocketReceive(ws, buf + total, sizeof buf - total, &lido, &tipo) == NO_ERROR) {
            total += lido;
            if (tipo == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE) { tratar(geracao, buf, total); total = 0; }
            else if (tipo == WINHTTP_WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE) { if (total >= sizeof buf) break; }
            else break; /* texto ou close: o relay só fala binário */
        }
        EnterCriticalSection(&g_cs);
        if (g_ws == ws) g_ws = NULL;
        LeaveCriticalSection(&g_cs);
        WinHttpCloseHandle(ws);
    }
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    empilhar(geracao, REDE_EV_CAIU, 0, NULL);
    return 0;
}

int rede_cli_conectar(const RedeConvite *c, HWND janela, UINT aviso) {
    if (!g_cs_pronto) { InitializeCriticalSection(&g_cs); g_cs_pronto = 1; }
    rede_cli_fechar();
    EnterCriticalSection(&g_cs);
    g_convite = *c;
    g_janela = janela;
    g_aviso = aviso;
    g_ini = g_n = 0;
    LONG geracao = ++g_geracao;
    LeaveCriticalSection(&g_cs);
    g_thread = CreateThread(NULL, 0, rodar, (LPVOID)(LONG_PTR)geracao, 0, NULL);
    return g_thread != NULL;
}

void rede_cli_fechar(void) {
    if (!g_cs_pronto) return;
    HINTERNET ws;
    EnterCriticalSection(&g_cs);
    g_geracao++; /* o que a thread ainda empilhar daqui pra frente é descartado */
    ws = g_ws;
    g_ws = NULL;
    g_ini = g_n = 0;
    LeaveCriticalSection(&g_cs);
    if (ws) WinHttpCloseHandle(ws); /* destrava o Receive da thread */
    if (g_thread) {
        WaitForSingleObject(g_thread, 3000);
        CloseHandle(g_thread);
        g_thread = NULL;
    }
}

int rede_cli_ativa(void) {
    int v = 0;
    if (!g_cs_pronto) return 0;
    EnterCriticalSection(&g_cs);
    v = g_ws != NULL;
    LeaveCriticalSection(&g_cs);
    return v;
}

void rede_cli_enviar(const unsigned char pacote[REDE_TAM_PACOTE]) {
    HINTERNET ws;
    if (!g_cs_pronto) return;
    EnterCriticalSection(&g_cs);
    ws = g_ws;
    LeaveCriticalSection(&g_cs);
    if (ws) WinHttpWebSocketSend(ws, WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE, (PVOID)pacote, REDE_TAM_PACOTE);
}

int rede_cli_ler(RedeEvento *ev) {
    int ok = 0;
    if (!g_cs_pronto) return 0;
    EnterCriticalSection(&g_cs);
    if (g_n > 0) {
        *ev = g_fila[g_ini];
        g_ini = (g_ini + 1) % FILA_MAX;
        g_n--;
        ok = 1;
    }
    LeaveCriticalSection(&g_cs);
    return ok;
}

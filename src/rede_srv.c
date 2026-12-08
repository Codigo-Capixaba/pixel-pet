#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <string.h>
#include <stdio.h>
#include "rede_srv.h"
#include "rede.h"

#define MAX_CONEXOES 8   /* inclui quem ainda está no aperto de mão */
#define T_DADO 0
#define T_ENTROU 1
#define T_SAIU 2
#define T_BEMVINDO 3

static SOCKET g_ouvir = INVALID_SOCKET;
static SOCKET g_slot[REDE_MAX_PEERS];
static CRITICAL_SECTION g_cs;
static int g_cs_pronta;
static char g_sala[33];
static HANDLE g_aceita;
static volatile LONG g_parar, g_vivas;
static int g_ativo;

static int enviar_tudo(SOCKET s, const unsigned char *b, int n) {
    while (n > 0) {
        int r = send(s, (const char *)b, n, 0);
        if (r <= 0) return 0;
        b += r;
        n -= r;
    }
    return 1;
}

/* com g_cs: quem não aguenta o envio é derrubado, a thread dele percebe e sai */
static void enviar_a(int slot, const unsigned char *b, int n) {
    if (g_slot[slot] != INVALID_SOCKET && !enviar_tudo(g_slot[slot], b, n)) shutdown(g_slot[slot], SD_BOTH);
}

static void enviar_controle(int slot, int tipo, int quem) {
    unsigned char b[4] = { 0x82, 2, (unsigned char)tipo, (unsigned char)quem };
    enviar_a(slot, b, 4);
}

/* 1 = leu n bytes, 0 = conexão caiu ou estourou no meio, -1 = tempo esgotado sem ter lido nada */
static int ler_n(SOCKET s, unsigned char *b, int n) {
    int tem = 0;
    while (tem < n) {
        int r = recv(s, (char *)b + tem, n - tem, 0);
        if (r > 0) { tem += r; continue; }
        if (r < 0 && WSAGetLastError() == WSAETIMEDOUT) return tem == 0 ? -1 : 0;
        return 0;
    }
    return 1;
}

static void recusar(SOCKET s, const char *status) {
    char r[128];
    int n = wsprintfA(r, "HTTP/1.1 %s\r\nConnection: close\r\nContent-Length: 0\r\n\r\n", status);
    enviar_tudo(s, (const unsigned char *)r, n);
}

/* lê só o pedido de upgrade; qualquer byte além do fim dele é recusado */
static int ler_pedido(SOCKET s, char *buf, int max, int *tam) {
    int total = 0;
    while (total < max) {
        int r = recv(s, buf + total, max - total, 0);
        if (r <= 0) return 0;
        total += r;
        for (int i = 3; i < total; i++)
            if (buf[i - 3] == '\r' && buf[i - 2] == '\n' && buf[i - 1] == '\r' && buf[i] == '\n') {
                if (i + 1 != total) return 0;
                *tam = total;
                return 1;
            }
    }
    return 0;
}

static DWORD WINAPI conexao(LPVOID arg) {
    SOCKET s = (SOCKET)(UINT_PTR)arg;
    DWORD tmo = 5000, env = 1000;
    int sem_atraso = 1, slot = -1;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tmo, sizeof tmo);
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&env, sizeof env);
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&sem_atraso, sizeof sem_atraso);

    char pedido[2048], chave[25], aceite[29], resp[200];
    int tam = 0;
    if (!ler_pedido(s, pedido, sizeof pedido, &tam) || !rede_ws_pedido(pedido, (size_t)tam, g_sala, chave)) {
        recusar(s, "400 Bad Request");
        goto fim;
    }
    rede_ws_aceite(chave, aceite);
    int nresp = wsprintfA(resp, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n", aceite);

    EnterCriticalSection(&g_cs);
    for (int i = 0; i < REDE_MAX_PEERS; i++) if (g_slot[i] == INVALID_SOCKET) { slot = i; break; }
    if (slot < 0 || g_parar) {
        LeaveCriticalSection(&g_cs);
        recusar(s, "409 Conflict");
        slot = -1;
        goto fim;
    }
    g_slot[slot] = s;
    if (enviar_tudo(s, (const unsigned char *)resp, nresp)) {
        enviar_controle(slot, T_BEMVINDO, slot);
        for (int i = 0; i < REDE_MAX_PEERS; i++)
            if (i != slot && g_slot[i] != INVALID_SOCKET) { enviar_controle(slot, T_ENTROU, i); enviar_controle(i, T_ENTROU, slot); }
    } else shutdown(s, SD_BOTH);
    LeaveCriticalSection(&g_cs);

    tmo = 15000; /* sem nada por 15 s manda ping; sem resposta no seguinte, sai */
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tmo, sizeof tmo);
    double fichas = REDE_MSG_POR_S;
    ULONGLONG ultima = GetTickCount64();
    int quietos = 0;
    while (!g_parar) {
        unsigned char cab[6], dados[125];
        RedeWsQuadro q;
        int r = ler_n(s, cab, 6);
        if (r == -1) {
            if (++quietos >= 2) break;
            unsigned char ping[2] = { 0x89, 0 };
            EnterCriticalSection(&g_cs);
            enviar_a(slot, ping, 2);
            LeaveCriticalSection(&g_cs);
            continue;
        }
        quietos = 0;
        if (r == 0 || rede_ws_cabecalho(cab, 6, &q) != 6) break;
        if (q.len && ler_n(s, dados, (int)q.len) != 1) break;
        rede_ws_desmascarar(dados, q.len, q.mascara);
        if (q.op == REDE_WS_FECHAR) break;
        if (q.op == REDE_WS_PONG) continue;
        if (q.op == REDE_WS_PING) {
            unsigned char pong[127];
            size_t n = rede_ws_quadro_servidor(REDE_WS_PONG, dados, q.len, pong);
            EnterCriticalSection(&g_cs);
            enviar_a(slot, pong, (int)n);
            LeaveCriticalSection(&g_cs);
            continue;
        }
        if (q.len != REDE_TAM_PACOTE) break;
        ULONGLONG agora = GetTickCount64();
        fichas += (double)(agora - ultima) / 1000.0 * REDE_MSG_POR_S;
        if (fichas > REDE_MSG_POR_S) fichas = REDE_MSG_POR_S;
        ultima = agora;
        if (fichas < 1) break;
        fichas -= 1;
        unsigned char quadro[4 + REDE_TAM_PACOTE] = { 0x82, 2 + REDE_TAM_PACOTE, T_DADO, (unsigned char)slot };
        memcpy(quadro + 4, dados, REDE_TAM_PACOTE);
        EnterCriticalSection(&g_cs);
        for (int i = 0; i < REDE_MAX_PEERS; i++) if (i != slot) enviar_a(i, quadro, (int)sizeof quadro);
        LeaveCriticalSection(&g_cs);
    }

fim:
    if (slot >= 0) {
        EnterCriticalSection(&g_cs);
        g_slot[slot] = INVALID_SOCKET;
        for (int i = 0; i < REDE_MAX_PEERS; i++) enviar_controle(i, T_SAIU, slot);
        LeaveCriticalSection(&g_cs);
    }
    closesocket(s);
    InterlockedDecrement(&g_vivas);
    return 0;
}

static DWORD WINAPI aceitar(LPVOID arg) {
    (void)arg;
    while (!g_parar) {
        struct sockaddr_in de;
        int n = sizeof de;
        SOCKET s = accept(g_ouvir, (struct sockaddr *)&de, &n);
        if (s == INVALID_SOCKET) break;
        if (g_parar || !rede_ip_privado(ntohl(de.sin_addr.s_addr)) || g_vivas >= MAX_CONEXOES) { closesocket(s); continue; }
        InterlockedIncrement(&g_vivas);
        HANDLE h = CreateThread(NULL, 0, conexao, (LPVOID)(UINT_PTR)s, 0, NULL);
        if (h) CloseHandle(h);
        else { InterlockedDecrement(&g_vivas); closesocket(s); }
    }
    return 0;
}

/* o IP da placa que sairia pra internet: o connect em UDP não manda pacote nenhum */
static int ip_local(unsigned *ip) {
    SOCKET u = socket(AF_INET, SOCK_DGRAM, 0);
    if (u == INVALID_SOCKET) return 0;
    struct sockaddr_in dest = { 0 }, eu;
    int n = sizeof eu, ok = 0;
    dest.sin_family = AF_INET;
    dest.sin_port = htons(9);
    dest.sin_addr.s_addr = htonl(0xC0000201u); /* 192.0.2.1, faixa de documentação */
    if (connect(u, (struct sockaddr *)&dest, sizeof dest) == 0 && getsockname(u, (struct sockaddr *)&eu, &n) == 0) {
        *ip = ntohl(eu.sin_addr.s_addr);
        ok = rede_ip_privado(*ip) && (*ip >> 24) != 127;
    }
    closesocket(u);
    return ok;
}

int rede_srv_iniciar(const char sala[33], char ip[16]) {
    rede_srv_parar();
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w) != 0) return 0;
    if (!g_cs_pronta) { InitializeCriticalSection(&g_cs); g_cs_pronta = 1; }
    unsigned meu;
    if (!ip_local(&meu)) return 0;
    wsprintfA(ip, "%u.%u.%u.%u", meu >> 24, meu >> 16 & 255, meu >> 8 & 255, meu & 255);

    SOCKET o = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = { 0 };
    int n = sizeof a;
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (o == INVALID_SOCKET || bind(o, (struct sockaddr *)&a, sizeof a) != 0 || listen(o, 8) != 0 || getsockname(o, (struct sockaddr *)&a, &n) != 0) {
        if (o != INVALID_SOCKET) closesocket(o);
        return 0;
    }
    memcpy(g_sala, sala, 32);
    g_sala[32] = 0;
    for (int i = 0; i < REDE_MAX_PEERS; i++) g_slot[i] = INVALID_SOCKET;
    g_parar = 0;
    g_ouvir = o;
    g_aceita = CreateThread(NULL, 0, aceitar, NULL, 0, NULL);
    if (!g_aceita) { closesocket(o); g_ouvir = INVALID_SOCKET; return 0; }
    g_ativo = 1;
    return ntohs(a.sin_port);
}

void rede_srv_parar(void) {
    if (!g_ativo) return;
    g_ativo = 0;
    g_parar = 1;
    closesocket(g_ouvir);
    g_ouvir = INVALID_SOCKET;
    EnterCriticalSection(&g_cs);
    for (int i = 0; i < REDE_MAX_PEERS; i++) if (g_slot[i] != INVALID_SOCKET) shutdown(g_slot[i], SD_BOTH);
    LeaveCriticalSection(&g_cs);
    WaitForSingleObject(g_aceita, 3000);
    CloseHandle(g_aceita);
    g_aceita = NULL;
    for (int i = 0; i < 60 && g_vivas > 0; i++) Sleep(50); /* quem ainda está no aperto de mão sai pelo tempo */
}

int rede_srv_ativo(void) { return g_ativo; }

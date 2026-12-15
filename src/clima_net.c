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
#include "camera_net.h"
#include "ponte_net.h" /* google_ler_chave */
#include "clima_net.h"

#define RESP_MAX (64 * 1024)

static WCHAR g_ini[MAX_PATH];


void clima_net_config(const WCHAR *ini) {
    lstrcpynW(g_ini, ini ? ini : L"", MAX_PATH);
}

static int hoje(void) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    return st.wYear * 10000 + st.wMonth * 100 + st.wDay;
}

/* a cota de Weather ([clima] cota_dia/cota_n) ou do ar ([clima] ar_cota_dia/ar_cota_n) */
static PonteCota cota_ler(int ar) {
    PonteCota c = { (int)GetPrivateProfileIntW(L"clima", ar ? L"ar_cota_dia" : L"cota_dia", 0, g_ini),
                    (int)GetPrivateProfileIntW(L"clima", ar ? L"ar_cota_n" : L"cota_n", 0, g_ini) };
    return c;
}

static int cota_gravar(int ar, const PonteCota *c) {
    WCHAR v[16];
    wsprintfW(v, L"%d", c->dia);
    int ok = WritePrivateProfileStringW(L"clima", ar ? L"ar_cota_dia" : L"cota_dia", v, g_ini);
    wsprintfW(v, L"%d", c->n);
    return ok && WritePrivateProfileStringW(L"clima", ar ? L"ar_cota_n" : L"cota_n", v, g_ini);
}

/* lê a resposta i em o; devolve o CLIMA_P_* e grava o status ("OK" ou o do Google) */
static int interpretar(int i, const char *buf, ClimaRes *o) {
    int r;
    const char *st;
    int cod;
    if (i == CLIMA_ATUAL) { r = clima_parse_atual(buf, &o->atual); st = o->atual.status; cod = o->atual.codigo; }
    else if (i == CLIMA_HORAS) { r = clima_parse_horas(buf, &o->horas); st = o->horas.status; cod = o->horas.codigo; }
    else { r = clima_parse_ar(buf, &o->ar); st = o->ar.status; cod = o->ar.codigo; }
    if (r == CLIMA_P_OK) lstrcpynA(o->status[i], "OK", sizeof o->status[i]);
    else if (r == CLIMA_P_ERRO) {
        if (st[0]) lstrcpynA(o->status[i], st, sizeof o->status[i]);
        else snprintf(o->status[i], sizeof o->status[i], "erro %d", cod);
    } else lstrcpynA(o->status[i], "invalido", sizeof o->status[i]);
    return r;
}

/* um pedido ao Google: cota (reservada e gravada antes), chave no cabeçalho, resposta lida */
static void buscar_um(int i, ClimaRes *o) {
    int ar = i == CLIMA_AR, d = hoje(), max = ar ? AR_COTA_MAX : CLIMA_COTA_MAX;
    char chave[GOOGLE_CHAVE_MAX + 1];
    if (!google_ler_chave(g_ini, L"clima", chave)) { o->motivo[i] = CLIMA_R_SEM_CHAVE; return; }
    PonteCota c = cota_ler(ar);
    int *gasto = ar ? &o->ar_cota_n : &o->cota_n;
    *gasto = d > c.dia ? 0 : c.n;
    if (!clima_cota_pode(&c, d, 1, max)) { SecureZeroMemory(chave, sizeof chave); o->motivo[i] = CLIMA_R_COTA; return; }
    clima_cota_usar(&c, d, 1);
    *gasto = c.n;
    if (!cota_gravar(ar, &c)) { SecureZeroMemory(chave, sizeof chave); o->motivo[i] = CLIMA_R_COTA; return; }
    WCHAR cab[GOOGLE_CHAVE_MAX + 128];
    _snwprintf(cab, sizeof cab / sizeof cab[0] - 1, L"%lsX-Goog-Api-Key: %hs\r\n",
               ar ? L"Content-Type: application/json\r\n" : L"Accept: application/json\r\n", chave);
    cab[sizeof cab / sizeof cab[0] - 1] = 0;
    SecureZeroMemory(chave, sizeof chave);
    static const char corpo[] = CLIMA_CORPO_AR;
    CamPedido p = { .metodo = ar ? L"POST" : NULL, .cabecalhos = cab, .corpo = ar ? corpo : NULL,
                    .ncorpo = ar ? (DWORD)(sizeof corpo - 1) : 0, .max = RESP_MAX, .corpo_erro = 1 };
    const char *url = i == CLIMA_ATUAL ? CLIMA_URL_ATUAL : i == CLIMA_HORAS ? CLIMA_URL_HORAS : CLIMA_URL_AR;
    ULONGLONG t0 = GetTickCount64();
    CamResposta r;
    int ok = cam_http(url, &p, &r);
    SecureZeroMemory(cab, sizeof cab);
    o->http[i] = r.status;
    o->ms[i] = (int)(GetTickCount64() - t0);
    if (ok && r.buf) {
        o->res[i] = interpretar(i, r.buf, o);
    } else lstrcpynA(o->status[i], "sem resposta", sizeof o->status[i]);
    free(r.buf);
    o->motivo[i] = o->res[i] == CLIMA_P_OK ? CLIMA_R_OK : CLIMA_R_FALHOU;
    if (r.status == 429 || !strcmp(o->status[i], "RESOURCE_EXHAUSTED")) { /* para até o dia seguinte */
        c = cota_ler(ar);
        clima_cota_esgotar(&c, d, max);
        cota_gravar(ar, &c);
        o->esgotou[i] = 1;
    }
}

void clima_net_buscar(int trab, ClimaRes *o) {
    memset(o, 0, sizeof *o);
    for (int i = 0; i < N_CLIMA; i++) {
        if (!(trab & 1 << i)) continue;
        /* a Weather esgotou neste ciclo: a outra da Weather nem tenta */
        if (i == CLIMA_HORAS && o->esgotou[CLIMA_ATUAL]) { o->motivo[i] = CLIMA_R_COTA; continue; }
        buscar_um(i, o);
    }
}

/* ---------- a thread ---------- */

static HANDLE g_evento, g_thread;
static volatile LONG g_trab;
static HWND g_dest;
static UINT g_msg;

static DWORD WINAPI rodar(LPVOID nada) {
    (void)nada;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    for (;;) {
        WaitForSingleObject(g_evento, INFINITE);
        LONG t = InterlockedExchange(&g_trab, 0);
        if (!t) continue;
        ClimaRes *r = malloc(sizeof *r);
        if (r) clima_net_buscar(t, r);
        if (!PostMessageW(g_dest, g_msg, (WPARAM)t, (LPARAM)r)) free(r);
    }
}

int clima_net_pedir(HWND h, UINT msg, int trabalhos) {
    if (!trabalhos) return 0;
    g_dest = h;
    g_msg = msg;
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

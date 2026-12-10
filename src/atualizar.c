#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#include "atualizar.h"

#include <winhttp.h>
#include <bcrypt.h>
#include <stdlib.h>
#include <string.h>
#include "versao.h"

#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif

#define API_ULTIMA  L"https://api.github.com/repos/Codigo-Capixaba/pixel-pet/releases/latest"
#define URL_RELEASE L"https://github.com/Codigo-Capixaba/pixel-pet/releases/download/"
#define MAX_EXE     (8 * 1024 * 1024)
#define ESPERA_INICIO_MS (60 * 1000)
#define INTERVALO_MS     (2 * 60 * 60 * 1000)

static WCHAR g_exe[MAX_PATH], g_novo[MAX_PATH], g_velho[MAX_PATH];
static char g_tag[32];
static volatile LONG g_pronta, g_ocupado, g_resultado;

/* GET inteiro na memória (segue redirect pro storage do GitHub); NULL se não for 200 */
static char *baixar(const WCHAR *url, DWORD max, DWORD *tam) {
    WCHAR host[256], caminho[2048];
    URL_COMPONENTS u = { .dwStructSize = sizeof u, .lpszHostName = host, .dwHostNameLength = 256,
                         .lpszUrlPath = caminho, .dwUrlPathLength = 2048 };
    if (!WinHttpCrackUrl(url, 0, 0, &u) || u.nScheme != INTERNET_SCHEME_HTTPS) return NULL;
    char *buf = NULL;
    DWORD n = 0;
    HINTERNET s = WinHttpOpen(L"pixel-pet", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0);
    if (!s) s = WinHttpOpen(L"pixel-pet", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    HINTERNET c = s ? WinHttpConnect(s, host, u.nPort, 0) : NULL;
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", caminho, NULL, NULL, NULL, WINHTTP_FLAG_SECURE) : NULL;
    DWORD status = 0, ts = sizeof status;
    if (r && WinHttpSendRequest(r, L"Accept: */*\r\n", (DWORD)-1, NULL, 0, 0, 0) && WinHttpReceiveResponse(r, NULL)
        && WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &status, &ts, NULL)
        && status == 200 && (buf = malloc(max + 1))) {
        DWORD lido;
        while (WinHttpReadData(r, buf + n, max - n, &lido) && lido) {
            n += lido;
            if (n >= max) { free(buf); buf = NULL; break; } /* grande demais: não é o nosso exe */
        }
        if (buf) buf[n] = 0;
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    *tam = n;
    return buf;
}

static int sha256(const void *dados, DWORD n, unsigned char out[32]) {
    BCRYPT_ALG_HANDLE alg;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) != 0) return 0;
    BCRYPT_HASH_HANDLE h;
    int ok = BCryptCreateHash(alg, &h, NULL, 0, NULL, 0, 0) == 0;
    if (ok) {
        ok = BCryptHashData(h, (PUCHAR)dados, n, 0) == 0 && BCryptFinishHash(h, out, 32, 0) == 0;
        BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

static int gravar(const WCHAR *arq, const char *dados, DWORD n) {
    HANDLE f = CreateFileW(arq, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    DWORD escrito = 0;
    int ok = WriteFile(f, dados, n, &escrito, NULL) && escrito == n;
    CloseHandle(f);
    if (!ok) DeleteFileW(arq);
    return ok;
}

/* 1 = exe novo baixado, conferido e gravado em g_novo; 0 = já está na mais nova; -1 = não deu pra conferir */
static int verificar(void) {
    DWORD n;
    char *json = baixar(API_ULTIMA, 512 * 1024, &n), tag[32];
    int leu = json && json_tag(json, tag, sizeof tag);
    int nova = leu && versao_mais_nova(VERSAO_ATUAL, tag);
    free(json);
    if (!leu) return -1;
    if (!nova) return 0;

    WCHAR url[512], wtag[32];
    MultiByteToWideChar(CP_UTF8, 0, tag, -1, wtag, 32);
    wsprintfW(url, L"%s%s/pixel-pet.exe.sha256", URL_RELEASE, wtag);
    char *txt = baixar(url, 4096, &n);
    unsigned char esperado[32], obtido[32];
    int tem_sha = txt && sha_hex(txt, esperado);
    free(txt);
    if (!tem_sha) return -1; /* release sem .sha256 não é instalada */

    wsprintfW(url, L"%s%s/pixel-pet.exe", URL_RELEASE, wtag);
    char *exe = baixar(url, MAX_EXE, &n);
    int ok = exe && n > 64 * 1024 && exe[0] == 'M' && exe[1] == 'Z' && sha256(exe, n, obtido)
             && memcmp(esperado, obtido, 32) == 0 && gravar(g_novo, exe, n);
    free(exe);
    if (ok) lstrcpynA(g_tag, tag, sizeof g_tag); /* publicada antes de g_pronta */
    return ok ? 1 : -1;
}

static DWORD WINAPI rodar(LPVOID nada) {
    (void)nada;
    Sleep(ESPERA_INICIO_MS);
    DeleteFileW(g_velho); /* sobra da troca anterior; a essa altura o processo antigo já fechou */
    for (;;) {
        if (g_pronta) return 0;
        if (InterlockedCompareExchange(&g_ocupado, 1, 0) == 0) {
            int r = verificar();
            if (r == 1) InterlockedExchange(&g_pronta, 1);
            InterlockedExchange(&g_ocupado, 0);
            if (r == 1) return 0;
        }
        Sleep(INTERVALO_MS);
    }
}

static DWORD WINAPI buscar(LPVOID nada) {
    (void)nada;
    int r = verificar();
    if (r == 1) InterlockedExchange(&g_pronta, 1);
    InterlockedExchange(&g_resultado, r == 1 ? 3 : r == 0 ? 1 : 2);
    InterlockedExchange(&g_ocupado, 0);
    return 0;
}

int atualizacao_buscar(void) {
    if (!g_novo[0]) return -1; /* build dev: nunca se atualiza */
    if (g_pronta) return 0;
    if (InterlockedCompareExchange(&g_ocupado, 1, 0) != 0) return 0;
    HANDLE t = CreateThread(NULL, 0, buscar, NULL, 0, NULL);
    if (!t) { InterlockedExchange(&g_ocupado, 0); return 0; }
    CloseHandle(t);
    return 1;
}

int atualizacao_buscando(void) { return g_ocupado != 0; }

int atualizacao_resultado(void) { return (int)InterlockedExchange(&g_resultado, 0); }

void atualizacao_iniciar(void) {
    int v[3];
    if (!versao_ler(VERSAO_ATUAL, v)) return;
    DWORD n = GetModuleFileNameW(NULL, g_exe, MAX_PATH);
    if (!n || n >= MAX_PATH - 8) return;
    wsprintfW(g_novo, L"%s.new", g_exe);
    wsprintfW(g_velho, L"%s.old", g_exe);
    HANDLE t = CreateThread(NULL, 0, rodar, NULL, 0, NULL);
    if (t) CloseHandle(t);
}

int atualizacao_pronta(void) { return g_pronta != 0; }

const char *atualizacao_versao(void) { return g_pronta ? g_tag : NULL; }

const WCHAR *atualizacao_trocar(void) {
    if (!g_pronta) return NULL;
    /* exe em uso não pode ser sobrescrito, mas pode ser renomeado */
    if (!MoveFileExW(g_exe, g_velho, MOVEFILE_REPLACE_EXISTING)) return NULL;
    if (!MoveFileExW(g_novo, g_exe, 0)) {
        MoveFileExW(g_velho, g_exe, 0);
        return NULL;
    }
    return g_exe;
}

void atualizacao_desfazer(void) {
    MoveFileExW(g_exe, g_novo, MOVEFILE_REPLACE_EXISTING);
    MoveFileExW(g_velho, g_exe, 0);
    InterlockedExchange(&g_pronta, 0);
}

#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include "cli_proc.h"
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

typedef struct {
    int canal, limite_s;
    HWND h;
    UINT msg;
    WCHAR exe[MAX_PATH], pasta[MAX_PATH], *cmd;
    char *entrada;
} Pedido;

static volatile LONG g_ocupado[N_CLI];

int cli_ocupado(int canal) { return InterlockedCompareExchange(&g_ocupado[canal], 0, 0) != 0; }

void cli_liberar(int canal) { InterlockedExchange(&g_ocupado[canal], 0); }

/* o ambiente sem as marcas de quem abriu o pet de dentro de uma sessão do Claude Code */
static WCHAR *ambiente(void) {
    static const WCHAR *const FORA[] = { L"CLAUDECODE=", L"CLAUDE_CODE_ENTRYPOINT=", L"CLAUDE_CODE_SESSION_ID=", L"CLAUDE_CODE_SSE_PORT=",
                                         L"CLAUDE_CODE_CHILD_SESSION=" };
    WCHAR *e = GetEnvironmentStringsW();
    if (!e) return NULL;
    size_t n = 1;
    for (WCHAR *p = e; *p; p += wcslen(p) + 1) n += wcslen(p) + 1;
    WCHAR *r = malloc((n + 1) * sizeof *r), *d = r;
    for (WCHAR *p = e; r && *p; p += wcslen(p) + 1) {
        int fora = 0;
        for (int i = 0; i < (int)(sizeof FORA / sizeof FORA[0]); i++) fora |= !_wcsnicmp(p, FORA[i], wcslen(FORA[i]));
        if (!fora) { wcscpy(d, p); d += wcslen(p) + 1; }
    }
    if (r) d[0] = d[1] = 0;
    FreeEnvironmentStringsW(e);
    return r;
}

static void fechar(HANDLE *h) { if (*h) CloseHandle(*h); *h = NULL; }

/* o filho herda só estes três: sem a lista, levaria junto os pipes do outro canal */
static int abrir(const Pedido *p, HANDLE in, HANDLE out, HANDLE nul, HANDLE job, PROCESS_INFORMATION *pi) {
    STARTUPINFOEXW si = { 0 };
    HANDLE herda[3] = { in, out, nul };
    SIZE_T t = 0;
    int ok = 0;
    si.StartupInfo.cb = sizeof si;
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = in;
    si.StartupInfo.hStdOutput = out;
    si.StartupInfo.hStdError = nul;
    InitializeProcThreadAttributeList(NULL, 1, 0, &t);
    si.lpAttributeList = malloc(t);
    WCHAR *amb = ambiente();
    if (si.lpAttributeList && amb && InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &t)) {
        ok = UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, herda, sizeof herda, NULL, NULL) &&
             CreateProcessW(p->exe, p->cmd, NULL, NULL, TRUE,
                            CREATE_NO_WINDOW | CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT, amb, p->pasta,
                            &si.StartupInfo, pi);
        DeleteProcThreadAttributeList(si.lpAttributeList);
    }
    free(si.lpAttributeList);
    free(amb);
    if (ok && !AssignProcessToJobObject(job, pi->hProcess)) { /* fora do Job ele ficaria solto: nem começa */
        TerminateProcess(pi->hProcess, 1);
        CloseHandle(pi->hThread);
        CloseHandle(pi->hProcess);
        return 0;
    }
    if (ok) ResumeThread(pi->hThread);
    return ok;
}

static int conversar(const Pedido *p, char *saida) {
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE in_r = NULL, in_w = NULL, out_r = NULL, out_w = NULL, nul = NULL, job = CreateJobObjectW(NULL, NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = { 0 };
    PROCESS_INFORMATION pi = { 0 };
    DWORD te = (DWORD)strlen(p->entrada), n, total = 0, cod = 1;
    int ok = 0;
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (job && SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li) &&
        CreatePipe(&in_r, &in_w, &sa, te + 4096) && CreatePipe(&out_r, &out_w, &sa, 65536) &&
        SetHandleInformation(in_w, HANDLE_FLAG_INHERIT, 0) && SetHandleInformation(out_r, HANDLE_FLAG_INHERIT, 0)) {
        nul = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
        if (nul == INVALID_HANDLE_VALUE) nul = NULL;
        ok = nul && abrir(p, in_r, out_w, nul, job, &pi);
    }
    fechar(&in_r);
    fechar(&out_w);
    fechar(&nul);
    if (ok) {
        ULONGLONG fim = GetTickCount64() + (ULONGLONG)p->limite_s * 1000;
        ok = WriteFile(in_w, p->entrada, te, &n, NULL) && n == te; /* cabe no pipe: não trava */
        fechar(&in_w);
        for (int acabou = 0; ok;) { /* lê até o fim: o pipe cheio travaria o filho */
            DWORD ha = 0;
            if (!PeekNamedPipe(out_r, NULL, 0, NULL, &ha, NULL)) break; /* fechou a saída */
            if (ha) {
                if (total + ha >= CLI_SAIDA_MAX || !ReadFile(out_r, saida + total, ha, &n, NULL)) ok = 0;
                else total += n;
            } else if (acabou) break;
            else if (GetTickCount64() > fim) ok = 0;
            else acabou = WaitForSingleObject(pi.hProcess, 50) == WAIT_OBJECT_0;
        }
        saida[total] = 0;
        ok = ok && WaitForSingleObject(pi.hProcess, 5000) == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &cod) && cod == 0;
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    fechar(&in_w);
    fechar(&out_r);
    fechar(&job); /* mata o que sobrou */
    return ok;
}

static DWORD WINAPI rodar(LPVOID arg) {
    Pedido *p = arg;
    CliRes *r = malloc(sizeof *r + CLI_SAIDA_MAX);
    if (r) {
        r->canal = p->canal;
        r->saida[0] = 0;
        r->ok = conversar(p, r->saida);
    }
    int canal = p->canal;
    HWND h = p->h;
    UINT msg = p->msg;
    free(p->cmd);
    SecureZeroMemory(p->entrada, strlen(p->entrada)); /* pode ser o texto de um e-mail */
    free(p->entrada);
    free(p);
    if (!PostMessageW(h, msg, (WPARAM)canal, (LPARAM)r)) {
        free(r);
        cli_liberar(canal);
    }
    return 0;
}

int cli_rodar(int canal, HWND h, UINT msg, const WCHAR *exe, const char *cmd, const char *entrada, const WCHAR *pasta, int limite_s) {
    if (InterlockedCompareExchange(&g_ocupado[canal], 1, 0)) return 0;
    Pedido *p = calloc(1, sizeof *p);
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, cmd, -1, NULL, 0);
    if (p) {
        *p = (Pedido){ .canal = canal, .limite_s = limite_s, .h = h, .msg = msg };
        lstrcpynW(p->exe, exe, MAX_PATH);
        lstrcpynW(p->pasta, pasta, MAX_PATH);
        p->cmd = n > 0 && n < 32767 ? malloc((size_t)n * sizeof(WCHAR)) : NULL;
        p->entrada = _strdup(entrada);
        if (p->cmd) MultiByteToWideChar(CP_UTF8, 0, cmd, -1, p->cmd, n);
        HANDLE t = p->cmd && p->entrada ? CreateThread(NULL, 0, rodar, p, 0, NULL) : NULL;
        if (t) { CloseHandle(t); return 1; }
        free(p->cmd);
        free(p->entrada);
        free(p);
    }
    InterlockedExchange(&g_ocupado[canal], 0);
    return 0;
}

static int e_arquivo(const WCHAR *a) {
    DWORD t = GetFileAttributesW(a);
    return t != INVALID_FILE_ATTRIBUTES && !(t & FILE_ATTRIBUTE_DIRECTORY);
}

int cli_achar_claude(const WCHAR *config, WCHAR *out) {
    static WCHAR path[32768];
    WCHAR casa[MAX_PATH];
    if (config[0]) { /* só .exe e caminho completo: .cmd passaria a pergunta pelo cmd.exe */
        int n = lstrlenW(config);
        if (n < 7 || n >= MAX_PATH || config[1] != L':' || lstrcmpiW(config + n - 4, L".exe") || !e_arquivo(config)) return 0;
        lstrcpyW(out, config);
        return 1;
    }
    DWORD n = GetEnvironmentVariableW(L"USERPROFILE", casa, MAX_PATH);
    if (n && n < MAX_PATH - 32) {
        wsprintfW(out, L"%s\\.local\\bin\\claude.exe", casa);
        if (e_arquivo(out)) return 1;
    }
    n = GetEnvironmentVariableW(L"PATH", path, 32768);
    if (!n || n >= 32768) return 0;
    for (WCHAR *p = path, *f; p; p = f) {
        f = wcschr(p, L';');
        if (f) *f++ = 0;
        n = (DWORD)lstrlenW(p);
        if (n < 3 || n > MAX_PATH - 12 || p[1] != L':') continue; /* pasta relativa no PATH não vale */
        wsprintfW(out, p[n - 1] == L'\\' ? L"%sclaude.exe" : L"%s\\claude.exe", p);
        if (e_arquivo(out)) return 1;
    }
    return 0;
}

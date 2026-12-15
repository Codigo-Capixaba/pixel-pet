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
    WCHAR *env;
    const char *erro; /* texto fixo de quem chamou */
} Pedido;

#define CLI_DEPOIS_DO_ERRO_MS 12000 /* uma ou duas tentativas a mais, se o erro for passageiro */

static volatile LONG g_ocupado[N_CLI];

int cli_ocupado(int canal) { return InterlockedCompareExchange(&g_ocupado[canal], 0, 0) != 0; }

void cli_liberar(int canal) { InterlockedExchange(&g_ocupado[canal], 0); }

static int mesmo_nome(const WCHAR *a, const WCHAR *b) {
    const WCHAR *f = wcschr(a + 1, L'='); /* há nomes que começam com '=' ("=C:") */
    return f && !_wcsnicmp(a, b, (size_t)(f - a) + 1);
}

/* o ambiente sem as marcas de quem abriu o pet de dentro de uma sessão do Claude Code, com o que veio em mais */
static WCHAR *ambiente(const WCHAR *mais) {
    static const WCHAR *const FORA[] = { L"CLAUDECODE=", L"CLAUDE_CODE_ENTRYPOINT=", L"CLAUDE_CODE_SESSION_ID=", L"CLAUDE_CODE_SSE_PORT=",
                                         L"CLAUDE_CODE_CHILD_SESSION=" };
    WCHAR *e = GetEnvironmentStringsW();
    if (!e) return NULL;
    size_t n = 1;
    for (WCHAR *p = e; *p; p += wcslen(p) + 1) n += wcslen(p) + 1;
    for (const WCHAR *p = mais; p && *p; p += wcslen(p) + 1) n += wcslen(p) + 1;
    WCHAR *r = malloc((n + 1) * sizeof *r), *d = r;
    for (WCHAR *p = e; r && *p; p += wcslen(p) + 1) {
        int fora = 0;
        for (int i = 0; i < (int)(sizeof FORA / sizeof FORA[0]); i++) fora |= !_wcsnicmp(p, FORA[i], wcslen(FORA[i]));
        for (const WCHAR *m = mais; m && *m; m += wcslen(m) + 1) fora |= mesmo_nome(m, p);
        if (!fora) { wcscpy(d, p); d += wcslen(p) + 1; }
    }
    for (const WCHAR *p = mais; r && p && *p; p += wcslen(p) + 1) {
        if (p[wcslen(p) - 1] == L'=') continue; /* valor vazio = só tirar */
        wcscpy(d, p);
        d += wcslen(p) + 1;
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
    si.StartupInfo.hStdError = p->erro ? out : nul;
    InitializeProcThreadAttributeList(NULL, 1, 0, &t);
    si.lpAttributeList = malloc(t);
    WCHAR *amb = ambiente(p->env);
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
        for (int acabou = 0, avisou = 0; ok;) { /* lê até o fim: o pipe cheio travaria o filho */
            DWORD ha = 0;
            if (!PeekNamedPipe(out_r, NULL, 0, NULL, &ha, NULL)) break; /* fechou a saída */
            if (ha) {
                if (total + ha >= CLI_SAIDA_MAX || !ReadFile(out_r, saida + total, ha, &n, NULL)) ok = 0;
                else total += n;
                saida[ok ? total : 0] = 0;
                if (p->erro && !avisou && strstr(saida, p->erro)) {
                    ULONGLONG logo = GetTickCount64() + CLI_DEPOIS_DO_ERRO_MS;
                    if (logo < fim) fim = logo;
                    avisou = 1;
                }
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
    free(p->env);
    SecureZeroMemory(p->entrada, strlen(p->entrada)); /* pode ser o texto de um e-mail */
    free(p->entrada);
    free(p);
    if (!PostMessageW(h, msg, (WPARAM)canal, (LPARAM)r)) {
        free(r);
        cli_liberar(canal);
    }
    return 0;
}

int cli_rodar(int canal, HWND h, UINT msg, const WCHAR *exe, const char *cmd, const char *entrada, const WCHAR *pasta,
             const char *env, const char *erro, int limite_s) {
    if (InterlockedCompareExchange(&g_ocupado[canal], 1, 0)) return 0;
    Pedido *p = calloc(1, sizeof *p);
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, cmd, -1, NULL, 0);
    if (p) {
        *p = (Pedido){ .canal = canal, .limite_s = limite_s, .h = h, .msg = msg, .erro = erro };
        lstrcpynW(p->exe, exe, MAX_PATH);
        lstrcpynW(p->pasta, pasta, MAX_PATH);
        p->cmd = n > 0 && n < 32767 ? malloc((size_t)n * sizeof(WCHAR)) : NULL;
        p->entrada = _strdup(entrada);
        int ne = 0, we = 0;
        for (const char *v = env; v && *v; v += strlen(v) + 1) ne = (int)(v - env) + (int)strlen(v) + 1;
        if (ne && (we = MultiByteToWideChar(CP_UTF8, 0, env, ne, NULL, 0)) > 0 && (p->env = calloc((size_t)we + 1, sizeof(WCHAR))) != NULL)
            MultiByteToWideChar(CP_UTF8, 0, env, ne, p->env, we);
        if (p->cmd) MultiByteToWideChar(CP_UTF8, 0, cmd, -1, p->cmd, n);
        HANDLE t = p->cmd && p->entrada && (!ne || p->env) ? CreateThread(NULL, 0, rodar, p, 0, NULL) : NULL;
        if (t) { CloseHandle(t); return 1; }
        free(p->cmd);
        free(p->env);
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

/* o npm deixa no PATH só um .cmd; o .exe de verdade fica mais fundo, na mesma pasta */
static const struct { const WCHAR *exe, *casa, *npm; } ONDE[] = {
    { L"claude.exe", L".local\\bin", NULL },
    { L"opencode.exe", L".opencode\\bin", L"node_modules\\opencode-ai\\node_modules\\opencode-windows-x64\\bin" },
    { L"codex.exe", NULL, L"node_modules\\@openai\\codex\\node_modules\\@openai\\codex-win32-x64\\vendor\\x86_64-pc-windows-msvc\\bin" },
};

static int tem_em(const WCHAR *pasta, const WCHAR *sub, const WCHAR *exe, WCHAR *out) {
    int n = lstrlenW(pasta);
    if (n < 3 || pasta[1] != L':' || n + (sub ? lstrlenW(sub) : 0) + lstrlenW(exe) + 3 > MAX_PATH) return 0; /* pasta relativa no PATH não vale */
    const WCHAR *b = pasta[n - 1] == L'\\' ? L"" : L"\\";
    if (sub) wsprintfW(out, L"%s%s%s\\%s", pasta, b, sub, exe);
    else wsprintfW(out, L"%s%s%s", pasta, b, exe);
    return e_arquivo(out);
}

int cli_achar(int motor, const WCHAR *config, WCHAR *out) {
    static WCHAR path[32768];
    WCHAR casa[MAX_PATH];
    if (motor < 0 || motor >= (int)(sizeof ONDE / sizeof ONDE[0])) return 0;
    if (config[0]) { /* só .exe e caminho completo: .cmd passaria a pergunta pelo cmd.exe */
        int n = lstrlenW(config);
        if (n < 7 || n >= MAX_PATH || config[1] != L':' || lstrcmpiW(config + n - 4, L".exe") || !e_arquivo(config)) return 0;
        lstrcpyW(out, config);
        return 1;
    }
    DWORD n = GetEnvironmentVariableW(L"USERPROFILE", casa, MAX_PATH);
    if (ONDE[motor].casa && n && n < MAX_PATH && tem_em(casa, ONDE[motor].casa, ONDE[motor].exe, out)) return 1;
    n = GetEnvironmentVariableW(L"PATH", path, 32768);
    if (!n || n >= 32768) return 0;
    for (WCHAR *p = path, *f; p; p = f) {
        f = wcschr(p, L';');
        if (f) *f++ = 0;
        if (tem_em(p, NULL, ONDE[motor].exe, out) || (ONDE[motor].npm && tem_em(p, ONDE[motor].npm, ONDE[motor].exe, out))) return 1;
    }
    return 0;
}

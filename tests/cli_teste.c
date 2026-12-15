/* cli_proc.c com processos de verdade, e a linha de comando do agente.c desfeita pelo próprio Windows. */
#define UNICODE
#define _UNICODE
#include "../src/cli_proc.h"
#include "../src/agente.h"
#include <shellapi.h>
#include <stdlib.h>
#include <string.h>
#include "cli_teste.h"

#define OK(x) do { if (!(x)) return __LINE__; } while (0)
#define MSG_CLI (WM_APP + 99)

static CliRes *esperar(HWND h, int ms) {
    MSG m;
    for (ULONGLONG fim = GetTickCount64() + (ULONGLONG)ms; GetTickCount64() < fim; Sleep(10))
        if (PeekMessageW(&m, h, MSG_CLI, MSG_CLI, PM_REMOVE)) {
            cli_liberar((int)m.wParam);
            return (CliRes *)m.lParam;
        }
    return NULL;
}

/* o argumento sai do outro lado como entrou */
static int volta(const char *arg) {
    char cmd[2048] = "x";
    WCHAR w[2048], *esperado = w + 1024;
    int n = 1, nc;
    if (!ag_arg(cmd, &n, sizeof cmd, arg)) return 0;
    MultiByteToWideChar(CP_UTF8, 0, cmd, -1, w, 1024);
    MultiByteToWideChar(CP_UTF8, 0, arg, -1, esperado, 1024);
    WCHAR **v = CommandLineToArgvW(w, &nc);
    int ok = v && nc == 2 && !lstrcmpW(v[1], esperado);
    LocalFree(v);
    return ok;
}

int cli_teste_rodar(void) {
    static const char *const ARGS[] = { "", " ", "a b", "\"", "\\", "\\\\", "a\\\"b", "fim\\", "c:\\minha pasta\\", "{\"a\":\"b\\\"c\"}", "\" --tools \"Bash",
                                        "\xc3\xa7\xc3\xa3o", "a\tb\nc", "%PATH% & del ^ | >x" };
    for (int i = 0; i < (int)(sizeof ARGS / sizeof ARGS[0]); i++) if (!volta(ARGS[i])) return -i - 1;
    char curto[8];
    int n = 0;
    OK(!ag_arg(curto, &n, sizeof curto, "comprido demais"));

    WCHAR sis[MAX_PATH], exe[MAX_PATH + 16], achou[MAX_PATH];
    HWND h = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    OK(h && GetSystemDirectoryW(sis, MAX_PATH));

    wsprintfW(exe, L"%s\\sort.exe", sis); /* ecoa o stdin */
    OK(cli_rodar(CLI_PERGUNTA, h, MSG_CLI, exe, "sort", "b\r\na\r\n", sis, NULL, NULL, 20));
    OK(!cli_rodar(CLI_PERGUNTA, h, MSG_CLI, exe, "sort", "x", sis, NULL, NULL, 20)); /* um por canal */
    CliRes *r = esperar(h, 20000);
    OK(r && r->ok && r->canal == CLI_PERGUNTA && !strcmp(r->saida, "a\r\nb\r\n"));
    free(r);

    char *grande = malloc(300001); /* maior que o pipe da saída */
    OK(grande);
    for (int i = 0; i < 300000; i++) grande[i] = i % 100 == 98 ? '\r' : i % 100 == 99 ? '\n' : 'x';
    grande[300000] = 0;
    OK(cli_rodar(CLI_EMAIL, h, MSG_CLI, exe, "sort", grande, sis, NULL, NULL, 30));
    r = esperar(h, 30000);
    OK(r && r->ok && r->canal == CLI_EMAIL && strlen(r->saida) == 300000);
    free(r);
    free(grande);

    wsprintfW(exe, L"%s\\ping.exe", sis); /* passa do tempo: morre */
    ULONGLONG t = GetTickCount64();
    OK(cli_rodar(CLI_PERGUNTA, h, MSG_CLI, exe, "ping -n 60 127.0.0.1", "", sis, NULL, NULL, 1));
    r = esperar(h, 15000);
    OK(r && !r->ok && GetTickCount64() - t < 10000);
    free(r);
    OK(cli_rodar(CLI_PERGUNTA, h, MSG_CLI, exe, "ping -opcao_que_nao_existe", "", sis, NULL, NULL, 20)); /* saiu com erro */
    r = esperar(h, 20000);
    OK(r && !r->ok);
    free(r);
    OK(cli_rodar(CLI_PERGUNTA, h, MSG_CLI, L"C:\\nao\\existe.exe", "x", "", sis, NULL, NULL, 5));
    r = esperar(h, 10000);
    OK(r && !r->ok && !cli_ocupado(CLI_PERGUNTA));
    free(r);

    /* o erro sai no stderr e o programa continua: para antes do tempo e traz o que leu */
    wsprintfW(exe, L"%s\\cmd.exe", sis);
    t = GetTickCount64();
    OK(cli_rodar(CLI_PERGUNTA, h, MSG_CLI, exe, "cmd /d /c echo deu ruim 1>&2 & ping -n 60 127.0.0.1 >nul", "", sis, NULL, "deu ruim", 50));
    r = esperar(h, 30000);
    OK(r && !r->ok && strstr(r->saida, "deu ruim") && GetTickCount64() - t < 25000);
    free(r);

    /* o ambiente do filho: troca, tira e põe */
    wsprintfW(exe, L"%s\\cmd.exe", sis);
    SetEnvironmentVariableW(L"PP_TROCA", L"velho");
    SetEnvironmentVariableW(L"PP_TIRA", L"velho");
    OK(cli_rodar(CLI_PERGUNTA, h, MSG_CLI, exe, "cmd /d /c echo %PP_TROCA% %PP_TIRA% %PP_NOVO% %SystemRoot%", "", sis,
                 "pp_troca=a=b\0PP_TIRA=\0PP_NOVO=\xc3\xa7 d\0", NULL, 20));
    r = esperar(h, 20000);
    SetEnvironmentVariableW(L"PP_TROCA", NULL);
    SetEnvironmentVariableW(L"PP_TIRA", NULL);
    OK(r && r->ok && !strncmp(r->saida, "a=b %PP_TIRA% ", 14) && strstr(r->saida, " d ") && !strstr(r->saida, "velho") && !strstr(r->saida, "%SystemRoot%"));
    free(r);

    OK(cli_achar(AG_CLAUDE, exe, achou) && !lstrcmpW(exe, achou)); /* o do config vale como veio */
    OK(!cli_achar(AG_CLAUDE, L"claude.exe", achou) && !cli_achar(AG_CLAUDE, L"C:\\nao\\existe.exe", achou) && !cli_achar(AG_CLAUDE, sis, achou) &&
       !cli_achar(AG_CLAUDE, L"\\\\servidor\\x\\claude.exe", achou));
    /* o .exe do npm, que fica abaixo da pasta do PATH */
    static WCHAR path[32768];
    static const WCHAR *const SUB[] = { L"", L"\\node_modules", L"\\node_modules\\opencode-ai", L"\\node_modules\\opencode-ai\\node_modules",
                                        L"\\node_modules\\opencode-ai\\node_modules\\opencode-windows-x64", L"\\node_modules\\opencode-ai\\node_modules\\opencode-windows-x64\\bin" };
    WCHAR raiz[MAX_PATH], d[MAX_PATH * 2];
    OK(GetTempPathW(MAX_PATH - 160, raiz) && GetEnvironmentVariableW(L"PATH", path, 32768));
    lstrcatW(raiz, L"pp_npm_teste");
    for (int i = 0; i < 6; i++) { wsprintfW(d, L"%s%s", raiz, SUB[i]); CreateDirectoryW(d, NULL); }
    lstrcatW(d, L"\\opencode.exe");
    CloseHandle(CreateFileW(d, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL));
    SetEnvironmentVariableW(L"PATH", L"relativa;;C:");
    int nada = cli_achar(AG_CODEX, L"", achou);
    SetEnvironmentVariableW(L"PATH", raiz);
    int casa = 0, achei = cli_achar(AG_OPENCODE, L"", achou);
    if (achei) casa = wcsstr(achou, L".opencode") != NULL; /* instalado de verdade nesta máquina */
    SetEnvironmentVariableW(L"PATH", path);
    DeleteFileW(d);
    for (int i = 5; i >= 0; i--) { wsprintfW(d, L"%s%s", raiz, SUB[i]); RemoveDirectoryW(d); }
    OK(!nada && achei && (casa || wcsstr(achou, L"opencode-windows-x64\\bin\\opencode.exe")));
    DestroyWindow(h);
    return 0;
}

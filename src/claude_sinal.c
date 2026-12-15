/* Claude Code: o modo hook (--hook start|stop) e a contagem de sessões ativas.
   Incluído pelo main.c, no meio dele: usa os static de lá e não compila sozinho. */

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
    return !ag_sessao_do_pet(txt, g_dir_agente8) && sessao_claude_ler(txt, out);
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

/* Agente de IA no pet (Claude Code, ou OpenCode e Codex nas perguntas): a janelinha da pergunta, a resposta no balão e o resumo de e-mail. Desligado de fábrica.
   Incluído pelo main.c depois do outlook_tela.c: usa os static de lá e não compila sozinho. */

#define AG_ATALHO 1 /* id do Ctrl+Alt+J */
DO_PET struct {
    int ligado, email;
    AgMotor motor; /* quem responde as perguntas; o resumo de e-mail é sempre do Claude */
    WCHAR exe[N_AG_MOTOR][MAX_PATH];
    char nome[64];
    HWND wnd, edit;
    WNDPROC edit_proc;
    HFONT fonte;
    HBRUSH fundo;
    int dpi, sem_retomar;
    char pergunta[AG_PERGUNTA * 3 + 4];
    EmailNovo do_email;
} g_ag;

static int agente_quer_email(void) { return g_ag.email && g_ao[AO_EMAILS]; }
static int agente_ligado(void) { return g_ag.ligado; }

static void ag_ini(const WCHAR *chave, const WCHAR *padrao, char *out, int max) {
    WCHAR w[1024];
    GetPrivateProfileStringW(L"agente", chave, padrao, w, NQ(w), g_ini);
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, out, max, NULL, NULL)) out[0] = 0;
}

static int agente_achar(AgMotor m) {
    WCHAR c[MAX_PATH], chave[16];
    wsprintfW(chave, L"%S", AG_ID[m]);
    GetPrivateProfileStringW(L"agente", chave, L"", c, NQ(c), g_ini);
    if (!c[0] && g_ag.exe[m][0] && GetFileAttributesW(g_ag.exe[m]) != INVALID_FILE_ATTRIBUTES) return 1; /* não varre o PATH de novo */
    return cli_achar(m, c, g_ag.exe[m]);
}

static void agente_nao_achei(AgMotor m) {
    static const WCHAR *const TXT[N_AG_MOTOR] = { L"N\x00e3o achei o Claude Code aqui", L"N\x00e3o achei o OpenCode aqui",
                                                  L"N\x00e3o achei o Codex aqui" };
    g_aviso_pend = TXT[m];
}

/* a conversa do dia é de cada motor: sessao, sessao_opencode, sessao_codex */
static const WCHAR *ag_chave(const WCHAR *base) {
    static WCHAR k[32];
    wsprintfW(k, g_ag.motor == AG_CLAUDE ? L"%s" : L"%s_%S", base, AG_ID[g_ag.motor]);
    return k;
}

static void agente_ler_motor(void) {
    char id[16];
    ag_ini(L"motor", L"claude", id, sizeof id);
    g_ag.motor = ag_motor(id);
    ag_ini(L"nome", L"", g_ag.nome, sizeof g_ag.nome);
    if (!g_ag.nome[0]) lstrcpyA(g_ag.nome, g_ag.motor == AG_CLAUDE ? "Claude" : AG_NOME[g_ag.motor]);
}

static void agente_configurar(void) {
    if (g_ag.ligado && g_ligado && !g_extra) RegisterHotKey(g_wnd, AG_ATALHO, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'J');
    else UnregisterHotKey(g_wnd, AG_ATALHO);
    avisos_configurar(); /* o timer que põe a resposta no balão */
}

static void agente_ler_config(void) {
    if (g_extra) return;
    g_ag.ligado = GetPrivateProfileIntW(L"agente", L"ligado", 0, g_ini) != 0;
    g_ag.email = GetPrivateProfileIntW(L"agente", L"resumir_email", 0, g_ini) != 0;
    agente_ler_motor();
}

static void agente_salvar(void) {
    WritePrivateProfileStringW(L"agente", L"ligado", g_ag.ligado ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"agente", L"resumir_email", g_ag.email ? L"1" : L"0", g_ini);
    agente_configurar();
}

static void agente_alternar(void) {
    g_ag.ligado = !g_ag.ligado;
    if (g_ag.ligado && !agente_achar(g_ag.motor)) { g_ag.ligado = 0; agente_nao_achei(g_ag.motor); }
    agente_salvar();
}

static void agente_trocar_motor(AgMotor m) {
    static int perguntando;
    if (m == g_ag.motor || perguntando) return;
    if (cli_ocupado(CLI_PERGUNTA)) { g_aviso_pend = L"Ainda estou pensando na outra\x2026"; return; }
    if (!agente_achar(m)) { agente_nao_achei(m); return; }
    if (m != AG_CLAUDE) {
        WCHAR t[512];
        perguntando = 1;
        wsprintfW(t, L"Com o %S, o que voc\x00ea perguntar vai pro provedor do modelo configurado nele, que pode guardar ou usar o que recebe. "
                     L"Modelo gratuito costuma fazer isso.\n\nUsar o %S nas perguntas?", AG_NOME[m], AG_NOME[m]);
        int sim = MessageBoxW(g_wnd, t, L"Pixel Pet", MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING | MB_SETFOREGROUND | MB_TOPMOST) == IDYES;
        perguntando = 0;
        if (!sim) return;
    }
    WCHAR w[16];
    wsprintfW(w, L"%S", AG_ID[m]);
    WritePrivateProfileStringW(L"agente", L"motor", w, g_ini);
    agente_ler_motor();
}

/* desligou o aviso de e-mail: religar ele não traz o resumo de volta sem perguntar */
static void agente_sem_email(void) {
    g_ag.email = 0;
    WritePrivateProfileStringW(L"agente", L"resumir_email", L"0", g_ini);
}

static void agente_alternar_email(void) {
    static int perguntando;
    if (perguntando) return;
    int liga = !agente_quer_email();
    if (liga) {
        if (!agente_achar(AG_CLAUDE)) { agente_nao_achei(AG_CLAUDE); return; }
        perguntando = 1;
        int sim = MessageBoxW(g_wnd, L"O remetente, o assunto e o come\x00e7o do texto de cada e-mail novo v\x00e3o pra Anthropic, pela sua conta do "
                               L"Claude Code, pra virar um resumo no bal\x00e3o.\n\nE-mail marcado como particular ou confidencial nunca vai. "
                               L"Se o e-mail \x00e9 da empresa, confira antes se ela permite.\n\nLigar o resumo?",
                        L"Pixel Pet", MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING | MB_SETFOREGROUND | MB_TOPMOST) == IDYES;
        perguntando = 0;
        if (!sim) return;
        if (!g_ao[AO_EMAILS]) avisos_alternar(AO_EMAILS);
    }
    g_ag.email = liga;
    agente_salvar();
}

/* ---------- pergunta e resposta ---------- */

static void ag_avisar(const char *txt, int abre) {
    Aviso a = { .tipo = AV_RESPOSTA, .expira = relogio() + 12 * 3600, .ref = abre };
    lstrcpynA(a.texto, txt, AVISO_TXT);
    fila_por(&g_fila, &a);
    avisos_despachar();
}

/* o esquema da resposta, num arquivo: o Codex só lê assim */
static int ag_gravar_esquema(char *arq8, int max) {
    WCHAR arq[MAX_PATH];
    DWORD n, t = (DWORD)strlen(ag_esquema());
    wsprintfW(arq, L"%s\\esquema.json", g_dir_agente);
    HANDLE f = CreateFileW(arq, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    int ok = WriteFile(f, ag_esquema(), t, &n, NULL) && n == t;
    CloseHandle(f);
    return ok && WideCharToMultiByte(CP_UTF8, 0, arq, -1, arq8, max, NULL, NULL) > 0;
}

static int agente_enviar(void) {
    static char cmd[AG_CMD], entrada[AG_PERGUNTA * 3 + 128], env[AG_CMD];
    char exe[MAX_PATH * 3], modelo[64], pastas[2048], dia[24], hoje[24], sessao[64], esquema[MAX_PATH * 3] = "", config[MAX_PATH * 3 + 16];
    WCHAR vazia[MAX_PATH];
    int a, m, d;
    if (!agente_achar(g_ag.motor)) return 0;
    WideCharToMultiByte(CP_UTF8, 0, g_ag.exe[g_ag.motor], -1, exe, sizeof exe, NULL, NULL);
    ag_ini(ag_chave(L"modelo"), g_ag.motor == AG_CLAUDE ? L"sonnet" : L"", modelo, sizeof modelo);
    ag_ini(L"pastas", L"", pastas, sizeof pastas);
    ag_ini(ag_chave(L"dia"), L"", dia, sizeof dia);
    ag_ini(ag_chave(L"sessao"), L"", sessao, sizeof sessao);
    civil_de_dias(relogio() / 86400, &a, &m, &d);
    wsprintfA(hoje, "%04d-%02d-%02d", a, m, d);
    int retoma = !g_ag.sem_retomar && !strcmp(dia, hoje) && ag_sessao_valida(g_ag.motor, sessao);
    if (!retoma) g_ag.sem_retomar = 1;
    CreateDirectoryW(g_dir_agente, NULL);
    if (g_ag.motor == AG_CODEX && !ag_gravar_esquema(esquema, sizeof esquema)) return 0;
    wsprintfW(vazia, L"%s\\config-opencode", g_dir_agente);
    if (g_ag.motor == AG_OPENCODE) CreateDirectoryW(vazia, NULL);
    WideCharToMultiByte(CP_UTF8, 0, vazia, -1, config, sizeof config, NULL, NULL);
    AgCmd c = { g_ag.motor, exe, modelo, g_ag.nome, pastas, retoma ? sessao : NULL, esquema };
    return ag_cmd_pergunta(&c, cmd, sizeof cmd) && ag_entrada_pergunta(g_ag.pergunta, relogio(), entrada, sizeof entrada) &&
           ag_ambiente(g_ag.motor, g_ag.nome, config, env, sizeof env) &&
           cli_rodar(CLI_PERGUNTA, g_wnd, WM_CLI, g_ag.exe[g_ag.motor], cmd, entrada, g_dir_agente, env, ag_sinal_de_erro(g_ag.motor),
                     GetPrivateProfileIntW(L"agente", L"timeout_s", 120, g_ini));
}

static void ag_avisar_falha(const char *inicio, const char *fim) {
    char t[256];
    snprintf(t, sizeof t, "%s %s%s", inicio, AG_NOME[g_ag.motor], fim);
    ag_avisar(t, 0);
}

static void agente_perguntar(const WCHAR *txt) {
    if (!WideCharToMultiByte(CP_UTF8, 0, txt, -1, g_ag.pergunta, sizeof g_ag.pergunta, NULL, NULL)) return;
    g_ag.sem_retomar = 0;
    if (agente_enviar()) g_aviso_pend = L"Pensando na resposta\x2026";
    else ag_avisar_falha("N\xc3\xa3o consegui chamar o", "");
}

/* o pet só lê os LMD_MAX primeiros: depois deles a linha nunca avisaria */
static int ag_cabe_lembrete(HANDLE f, DWORD tam) {
    static char txt[LMD_ARQ_MAX];
    static LembreteMd l[LMD_MAX];
    DWORD n;
    if (!ReadFile(f, txt, tam, &n, NULL) || n != tam) return 0;
    txt[n] = 0;
    return lmd_ler(txt, l, LMD_MAX) < LMD_MAX;
}

/* uma linha no fim do lembretes.md; liga o aviso, senão ela nunca apareceria */
static int ag_anotar(const char *linha) {
    WCHAR arq[MAX_PATH];
    char fim[2] = "\n";
    DWORD n, ok = 0;
    lembretes_preparar();
    arq_dados(arq, L"lembretes.md");
    HANDLE f = CreateFileW(arq, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    DWORD tam = GetFileSize(f, NULL);
    if (tam + 1024 < LMD_ARQ_MAX && ag_cabe_lembrete(f, tam)) {
        if (tam && SetFilePointer(f, -1, NULL, FILE_END) != INVALID_SET_FILE_POINTER) ReadFile(f, fim, 1, &n, NULL);
        SetFilePointer(f, 0, NULL, FILE_END);
        if (fim[0] != '\n') WriteFile(f, "\r\n", 2, &n, NULL);
        ok = WriteFile(f, linha, (DWORD)lstrlenA(linha), &n, NULL) && WriteFile(f, "\r\n", 2, &n, NULL);
    }
    CloseHandle(f);
    if (ok && !g_ao[AO_LEMBRETES]) avisos_alternar(AO_LEMBRETES);
    g_lemb.minuto = -1;
    return (int)ok;
}

static void ag_arq_resposta(int k, WCHAR *out) { wsprintfW(out, L"%s\\resposta-%d.txt", g_dir_agente, k); }

/* a resposta inteira, pra abrir no clique do balão; devolve o número dela (as 8 últimas), 0 = não deu */
static int ag_gravar_resposta(const char *txt) {
    static int ult;
    WCHAR arq[MAX_PATH];
    DWORD n;
    int k = ult % 8 + 1;
    ag_arq_resposta(k, arq);
    HANDLE f = CreateFileW(arq, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    int ok = WriteFile(f, "\xEF\xBB\xBF", 3, &n, NULL) && WriteFile(f, txt, (DWORD)strlen(txt), &n, NULL);
    CloseHandle(f);
    if (ok) ult = k;
    return ok ? k : 0;
}

static void ag_abrir_resposta(int k) {
    WCHAR arq[MAX_PATH];
    ag_arq_resposta(k, arq);
    arq_editar(arq);
}

static void ag_pergunta_chegou(const CliRes *r) {
    static AgResposta p;
    char balao[AVISO_TXT], anotou[600] = "";
    if (!r->ok || !ag_ler_pergunta(g_ag.motor, r->saida, &p)) {
        char motivo[900], t[1100];
        if (ag_ler_erro(g_ag.motor, r->saida, motivo, sizeof motivo)) { /* numa sessão nova daria o mesmo */
            snprintf(t, sizeof t, "O %s n\xc3\xa3o respondeu: %s", AG_NOME[g_ag.motor], motivo);
            ag_avisar(t, 0);
            return;
        }
        if (!g_ag.sem_retomar) { /* a sessão de hoje pode ter sumido: tenta uma vez numa nova */
            g_ag.sem_retomar = 1;
            if (agente_enviar()) return;
        }
        ag_avisar_falha("N\xc3\xa3o consegui responder agora. Abra o", " e veja se o login e a vers\xc3\xa3o est\xc3\xa3o em dia");
        return;
    }
    if (p.sessao[0]) {
        WCHAR w[64];
        int a, m, d;
        MultiByteToWideChar(CP_UTF8, 0, p.sessao, -1, w, NQ(w));
        WritePrivateProfileStringW(L"agente", ag_chave(L"sessao"), w, g_ini);
        civil_de_dias(relogio() / 86400, &a, &m, &d);
        wsprintfW(w, L"%04d-%02d-%02d", a, m, d);
        WritePrivateProfileStringW(L"agente", ag_chave(L"dia"), w, g_ini);
    }
    if (p.lembrete[0]) {
        char curto[480];
        truncar_cp(p.lembrete + 6, 110, curto, sizeof curto); /* sem o "- [ ] " */
        snprintf(anotou, sizeof anotou, ag_anotar(p.lembrete) ? "\nAnotado: %s" : "\nN\xc3\xa3o consegui anotar: %s", curto);
    }
    int longa = contar_codepoints(p.texto) > AG_BALAO ? ag_gravar_resposta(p.texto) : 0;
    truncar_cp(p.texto, AG_BALAO, balao, AVISO_TXT - 700);
    if (longa) lstrcatA(balao, "\n(clique pra ler tudo)");
    lstrcatA(balao, anotou);
    ag_avisar(balao, longa);
}

/* ---------- resumo de e-mail ---------- */

static void ag_por_email(const EmailNovo *e, const char *txt) {
    Aviso a = { .tipo = AV_EMAIL, .expira = relogio() + 4 * 3600 };
    texto_email(e->de, txt[0] ? txt : "(sem assunto)", a.texto, AVISO_TXT);
    fila_por(&g_fila, &a);
}

/* 0 = não deu: quem chama avisa só com o assunto */
static int agente_resumir(const EmailNovo *e) {
    static char cmd[AG_CMD], entrada[AG_CORPO + 1024];
    char exe[MAX_PATH * 3], modelo[64];
    if (!agente_quer_email() || !e->corpo[0] || cli_ocupado(CLI_EMAIL) || !agente_achar(AG_CLAUDE)) return 0;
    WideCharToMultiByte(CP_UTF8, 0, g_ag.exe[AG_CLAUDE], -1, exe, sizeof exe, NULL, NULL);
    ag_ini(L"modelo_email", L"haiku", modelo, sizeof modelo);
    AgCmd c = { AG_CLAUDE, exe, modelo, g_ag.nome, "", NULL, "" };
    CreateDirectoryW(g_dir_agente, NULL);
    if (!ag_cmd_email(&c, cmd, sizeof cmd) || !ag_entrada_email(e->de, e->assunto, e->corpo, entrada, sizeof entrada)) return 0;
    g_ag.do_email = *e;
    g_ag.do_email.corpo[0] = 0;
    int ok = cli_rodar(CLI_EMAIL, g_wnd, WM_CLI, g_ag.exe[AG_CLAUDE], cmd, entrada, g_dir_agente, NULL, NULL, 90);
    SecureZeroMemory(entrada, sizeof entrada);
    return ok;
}

static void agente_chegou(int canal, CliRes *r) {
    EmailNovo e = g_ag.do_email;
    cli_liberar(canal);
    if (!r) return;
    if (r->canal == CLI_PERGUNTA) ag_pergunta_chegou(r);
    else {
        char res[AG_RESUMO * 4 + 4];
        ag_por_email(&e, r->ok && ag_ler_resumo(r->saida, res, sizeof res) ? res : e.assunto);
    }
    free(r);
}

/* ---------- a janelinha da pergunta ---------- */

static int ag_px(int v) { return MulDiv(v, g_ag.dpi, 96); }

static LRESULT CALLBACK ag_edit_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN && w == VK_ESCAPE) { PostMessageW(g_ag.wnd, WM_CLOSE, 0, 0); return 0; }
    if (m == WM_KEYDOWN && w == VK_RETURN) {
        static WCHAR t[AG_PERGUNTA + 1];
        GetWindowTextW(h, t, NQ(t));
        if (!t[wcsspn(t, L" \t")]) return 0;
        PostMessageW(g_ag.wnd, WM_CLOSE, 0, 0);
        agente_perguntar(t);
        return 0;
    }
    if (m == WM_CHAR && (w == VK_RETURN || w == VK_ESCAPE)) return 0; /* sem o bipe */
    return CallWindowProcW(g_ag.edit_proc, h, m, w, l);
}

static LRESULT CALLBACK ag_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        RECT r;
        WCHAR t[128];
        HDC dc = BeginPaint(h, &ps);
        GetClientRect(h, &r);
        cam_ret(dc, (Ret){ 0, 0, r.right, r.bottom }, 0xD97757);
        cam_ret(dc, (Ret){ 1, 1, r.right - 1, r.bottom - 1 }, 0x0D1117);
        HGDIOBJ f0 = SelectObject(dc, g_ag.fonte);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(0xE0, 0x90, 0x70));
        RECT c = { ag_px(12), ag_px(6), r.right - ag_px(12), ag_px(28) };
        int n = wsprintfW(t, L"Perguntar ao ");
        MultiByteToWideChar(CP_UTF8, 0, g_ag.nome, -1, t + n, NQ(t) - n);
        DrawTextW(dc, t, -1, &c, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        SetTextColor(dc, RGB(0x8B, 0x94, 0x9E));
        DrawTextW(dc, L"Enter envia, Esc fecha", -1, &c, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
        SelectObject(dc, f0);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)w, RGB(0xF0, 0xF6, 0xFC));
        SetBkColor((HDC)w, RGB(0x1C, 0x21, 0x28));
        return (LRESULT)g_ag.fundo;
    case WM_SETFOCUS: SetFocus(g_ag.edit); return 0;
    case WM_ACTIVATE:
        if (LOWORD(w) == WA_INACTIVE) PostMessageW(h, WM_CLOSE, 0, 0); /* clicou fora */
        else SetFocus(g_ag.edit);
        return 0;
    case WM_DESTROY:
        g_ag.wnd = NULL;
        DeleteObject(g_ag.fonte);
        DeleteObject(g_ag.fundo);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void agente_abrir(void) {
    if (!g_ag.ligado || g_extra) return;
    if (g_ag.wnd) { SetForegroundWindow(g_ag.wnd); return; }
    if (cli_ocupado(CLI_PERGUNTA)) { g_aviso_pend = L"Ainda estou pensando na outra\x2026"; return; }
    Ret corpo = { (int)g_pet.x, (int)g_pet.y, (int)g_pet.x + g_pet.w, (int)g_pet.y + g_pet.h };
    POINT c = { (corpo.l + corpo.r) / 2, (corpo.t + corpo.b) / 2 };
    g_ag.dpi = (int)GetDpiForWindow(g_wnd);
    if (g_ag.dpi < 96) g_ag.dpi = 96;
    int w = ag_px(380), h = ag_px(68);
    Ret r = posicao_balao(corpo, w, h, 2 * g_esc, tela_do_ponto(c));
    g_ag.wnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"pixel-pet-pergunta", L"Perguntar ao Pixel Pet", WS_POPUP | WS_CLIPCHILDREN,
                               r.l, r.t, w, h, NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (!g_ag.wnd) return;
    g_ag.fundo = CreateSolidBrush(RGB(0x1C, 0x21, 0x28));
    g_ag.fonte = CreateFontW(-MulDiv(10, g_ag.dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_ag.edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, ag_px(12), ag_px(34), w - ag_px(24), ag_px(22), g_ag.wnd,
                                NULL, GetModuleHandleW(NULL), NULL);
    SendMessageW(g_ag.edit, WM_SETFONT, (WPARAM)g_ag.fonte, 0);
    SendMessageW(g_ag.edit, EM_SETLIMITTEXT, AG_PERGUNTA, 0);
    g_ag.edit_proc = (WNDPROC)SetWindowLongPtrW(g_ag.edit, GWLP_WNDPROC, (LONG_PTR)ag_edit_proc);
    ShowWindow(g_ag.wnd, SW_SHOW);
    SetForegroundWindow(g_ag.wnd);
    SetFocus(g_ag.edit);
}

static void agente_menu(HMENU m) {
    HMENU s = CreatePopupMenu();
    if (g_ag.ligado) {
        WCHAR t[128];
        int n = wsprintfW(t, L"Perguntar ao ");
        MultiByteToWideChar(CP_UTF8, 0, g_ag.nome, -1, t + n, 80);
        lstrcatW(t, L"...\tCtrl+Alt+J");
        AppendMenuW(s, MF_STRING, IDM_AG_PERGUNTAR, t);
        AppendMenuW(s, MF_SEPARATOR, 0, NULL);
    }
    AppendMenuW(s, MF_STRING | (g_ag.ligado ? MF_CHECKED : 0), IDM_AG_LIGAR, L"Dois cliques pergunta \x00e0 IA");
    for (int i = 0; i < N_AG_MOTOR; i++) {
        WCHAR t[32];
        wsprintfW(t, L"Responder com o %S", AG_NOME[i]);
        AppendMenuW(s, MF_STRING | (g_ag.motor == (AgMotor)i ? MF_CHECKED : 0), IDM_AG_MOTOR0 + i, t);
    }
    AppendMenuW(s, MF_SEPARATOR, 0, NULL);
    AppendMenuW(s, MF_STRING | (agente_quer_email() ? MF_CHECKED : 0), IDM_AG_EMAIL, L"Resumir e-mails novos com o Claude");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)s, L"Agente de IA");
}

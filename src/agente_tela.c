/* Agente de IA no pet: a janelinha da pergunta, a resposta no balão e o resumo de e-mail. Desligado de fábrica.
   Incluído pelo main.c depois do outlook_tela.c: usa os static de lá e não compila sozinho. */

#define AG_ATALHO 1 /* id do Ctrl+Alt+J */
static struct {
    int ligado, email;
    WCHAR exe[MAX_PATH];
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

static int agente_achar(void) {
    WCHAR c[MAX_PATH];
    GetPrivateProfileStringW(L"agente", L"claude", L"", c, NQ(c), g_ini);
    if (!c[0] && g_ag.exe[0] && GetFileAttributesW(g_ag.exe) != INVALID_FILE_ATTRIBUTES) return 1; /* não varre o PATH de novo */
    return cli_achar_claude(c, g_ag.exe);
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
    ag_ini(L"nome", L"Claude", g_ag.nome, sizeof g_ag.nome);
}

static void agente_salvar(void) {
    WritePrivateProfileStringW(L"agente", L"ligado", g_ag.ligado ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"agente", L"resumir_email", g_ag.email ? L"1" : L"0", g_ini);
    agente_configurar();
}

static void agente_alternar(void) {
    g_ag.ligado = !g_ag.ligado;
    if (g_ag.ligado && !agente_achar()) { g_ag.ligado = 0; g_aviso_pend = L"N\x00e3o achei o Claude Code aqui"; }
    agente_salvar();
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
        if (!agente_achar()) { g_aviso_pend = L"N\x00e3o achei o Claude Code aqui"; return; }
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

static int agente_enviar(void) {
    static char cmd[AG_CMD], entrada[AG_PERGUNTA * 3 + 128];
    char exe[MAX_PATH * 3], modelo[64], pastas[2048], dia[24], hoje[24], sessao[40];
    int a, m, d;
    if (!agente_achar()) return 0;
    WideCharToMultiByte(CP_UTF8, 0, g_ag.exe, -1, exe, sizeof exe, NULL, NULL);
    ag_ini(L"modelo", L"sonnet", modelo, sizeof modelo);
    ag_ini(L"pastas", L"", pastas, sizeof pastas);
    ag_ini(L"dia", L"", dia, sizeof dia);
    ag_ini(L"sessao", L"", sessao, sizeof sessao);
    civil_de_dias(relogio() / 86400, &a, &m, &d);
    wsprintfA(hoje, "%04d-%02d-%02d", a, m, d);
    int retoma = !g_ag.sem_retomar && !strcmp(dia, hoje) && ag_sessao_valida(sessao);
    AgCmd c = { exe, modelo, g_ag.nome, pastas, retoma ? sessao : NULL };
    if (!retoma) g_ag.sem_retomar = 1;
    CreateDirectoryW(g_dir_agente, NULL);
    return ag_cmd_pergunta(&c, cmd, sizeof cmd) && ag_entrada_pergunta(g_ag.pergunta, relogio(), entrada, sizeof entrada) &&
           cli_rodar(CLI_PERGUNTA, g_wnd, WM_CLI, g_ag.exe, cmd, entrada, g_dir_agente,
                     GetPrivateProfileIntW(L"agente", L"timeout_s", 120, g_ini));
}

static void agente_perguntar(const WCHAR *txt) {
    if (!WideCharToMultiByte(CP_UTF8, 0, txt, -1, g_ag.pergunta, sizeof g_ag.pergunta, NULL, NULL)) return;
    g_ag.sem_retomar = 0;
    if (agente_enviar()) g_aviso_pend = L"Pensando na resposta\x2026";
    else ag_avisar("N\xc3\xa3o consegui chamar o Claude Code", 0);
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
    if (!r->ok || !ag_ler_pergunta(r->saida, &p)) {
        if (!g_ag.sem_retomar) { /* a sessão de hoje pode ter sumido: tenta uma vez numa nova */
            g_ag.sem_retomar = 1;
            if (agente_enviar()) return;
        }
        ag_avisar("N\xc3\xa3o consegui responder agora. Abra o Claude Code e veja se o login est\xc3\xa1 em dia", 0);
        return;
    }
    if (p.sessao[0]) {
        WCHAR w[40];
        int a, m, d;
        MultiByteToWideChar(CP_UTF8, 0, p.sessao, -1, w, NQ(w));
        WritePrivateProfileStringW(L"agente", L"sessao", w, g_ini);
        civil_de_dias(relogio() / 86400, &a, &m, &d);
        wsprintfW(w, L"%04d-%02d-%02d", a, m, d);
        WritePrivateProfileStringW(L"agente", L"dia", w, g_ini);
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
    if (!agente_quer_email() || !e->corpo[0] || cli_ocupado(CLI_EMAIL) || !agente_achar()) return 0;
    WideCharToMultiByte(CP_UTF8, 0, g_ag.exe, -1, exe, sizeof exe, NULL, NULL);
    ag_ini(L"modelo_email", L"haiku", modelo, sizeof modelo);
    AgCmd c = { exe, modelo, g_ag.nome, "", NULL };
    CreateDirectoryW(g_dir_agente, NULL);
    if (!ag_cmd_email(&c, cmd, sizeof cmd) || !ag_entrada_email(e->de, e->assunto, e->corpo, entrada, sizeof entrada)) return 0;
    g_ag.do_email = *e;
    g_ag.do_email.corpo[0] = 0;
    int ok = cli_rodar(CLI_EMAIL, g_wnd, WM_CLI, g_ag.exe, cmd, entrada, g_dir_agente, 90);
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
    AppendMenuW(s, MF_STRING | (g_ag.ligado ? MF_CHECKED : 0), IDM_AG_LIGAR, L"Dois cliques pergunta ao Claude");
    AppendMenuW(s, MF_STRING | (agente_quer_email() ? MF_CHECKED : 0), IDM_AG_EMAIL, L"Resumir e-mails novos com o Claude");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)s, L"Agente de IA");
}

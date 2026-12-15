/* Janela de configurações: outra porta pros mesmos comandos do menu, com tudo à vista.
   Incluído pelo main.c depois do menu.c: usa os static de lá e não compila sozinho. */

enum { CF_SECAO, CF_ESCOLHA, CF_LIGA };
typedef struct { int tipo, id; RECT r; WCHAR txt[48]; } CfgItem;

#define CFG_LARG   400 /* px a 96 dpi, como todas as medidas daqui */
#define CFG_MARGEM 14
#define CFG_MAX    96

static struct {
    HWND wnd;
    HFONT fonte, negrito;
    int dpi, w, h, n, y, hover, foco; /* foco: item do teclado, -1 = nenhum */
    CfgItem i[CFG_MAX];
} g_cfg;

static int cfg_px(int v) { return MulDiv(v, g_cfg.dpi, 96); }

static int cfg_ligado(int id) {
    if (id >= IDM_BICHO0 && id < IDM_BICHO0 + N_BICHOS) return !g_skin && g_bicho == id - IDM_BICHO0;
    if (id >= IDM_SKIN0 && id < IDM_SKIN0 + MAX_SKINS) return g_skin && !lstrcmpiW(g_skin_pasta, g_skins[id - IDM_SKIN0]);
    if (id >= IDM_AG_MOTOR0 && id < IDM_AG_MOTOR0 + N_AG_MOTOR) return (int)g_ag.motor == id - IDM_AG_MOTOR0;
    if (id >= IDM_AVISO0 && id < IDM_AVISO0 + N_AO) return g_ao[id - IDM_AVISO0];
    switch (id) {
    case IDM_TAM_MINI: return g_tamanho == 2;
    case IDM_TAM_P: return g_tamanho == 3;
    case IDM_TAM_M: return g_tamanho == 4;
    case IDM_TAM_G: return g_tamanho == 5;
    case IDM_CLAUDE: return g_reagir_claude;
    case IDM_MUSICA: return g_reagir_musica;
    case IDM_ARREMESSAR: return g_usar_arremesso;
    case IDM_ANDAR: return g_usar_andar;
    case IDM_ESCALAR: return g_usar_escalar;
    case IDM_PLAT: return g_usar_plat;
    case IDM_BOLA: return g_usar_bola && !g_usar_volei;
    case IDM_VOLEI: return g_usar_bola && g_usar_volei;
    case IDM_DANCAR: return g_usar_dancar;
    case IDM_DORMIR_SOZINHO: return g_dormir_sozinho;
    case IDM_ROTINA: return g_usar_rotina;
    case IDM_JANELA: return g_usar_janela;
    case IDM_AG_LIGAR: return g_ag.ligado;
    case IDM_AG_EMAIL: return agente_quer_email();
    }
    return 0;
}

/* ---------- montagem ---------- */

static void cfg_por(int tipo, int id, const WCHAR *txt, int col, int cols, int alt) {
    if (g_cfg.n == CFG_MAX) return;
    int m = cfg_px(CFG_MARGEM), util = g_cfg.w - 2 * m;
    CfgItem *c = &g_cfg.i[g_cfg.n++];
    c->tipo = tipo;
    c->id = id;
    c->r = (RECT){ m + util * col / cols, g_cfg.y, m + util * (col + 1) / cols, g_cfg.y + cfg_px(alt) };
    lstrcpynW(c->txt, txt, NQ(c->txt));
}

static void cfg_secao(const WCHAR *txt) {
    cfg_por(CF_SECAO, 0, txt, 0, 1, 28);
    g_cfg.y += cfg_px(28);
}

/* n itens em colunas, linha a linha */
static void cfg_grade(int tipo, const int *id, const WCHAR *const *txt, int n, int cols) {
    for (int k = 0; k < n; k++) cfg_por(tipo, id[k], txt[k], k % cols, cols, 26), g_cfg.y += k % cols == cols - 1 || k == n - 1 ? cfg_px(26) : 0;
}

static void cfg_montar(void) {
    static WCHAR skins[MAX_SKINS][48];
    const WCHAR *txt[N_BICHOS + MAX_SKINS];
    int id[N_BICHOS + MAX_SKINS], n = 0, ns = skins_listar(skins);
    g_cfg.w = cfg_px(CFG_LARG);
    g_cfg.n = 0;
    g_cfg.y = cfg_px(8);
    for (int i = 0; i < N_BICHOS; i++, n++) { id[n] = IDM_BICHO0 + i; txt[n] = BICHOS[i].nome; }
    for (int i = 0; i < ns; i++, n++) { id[n] = IDM_SKIN0 + i; txt[n] = skins[i]; }
    cfg_secao(L"Bichinho");
    cfg_grade(CF_ESCOLHA, id, txt, n, 3);
    cfg_secao(L"Tamanho");
    cfg_grade(CF_ESCOLHA, (const int[]){ IDM_TAM_MINI, IDM_TAM_P, IDM_TAM_M, IDM_TAM_G },
              (const WCHAR *const[]){ L"Mini", L"Pequeno", L"M\x00e9" L"dio", L"Grande" }, 4, 4);
    cfg_secao(L"A\x00e7\x00f5" L"es autom\x00e1ticas");
    cfg_grade(CF_LIGA, (const int[]){ IDM_CLAUDE, IDM_MUSICA, IDM_ANDAR, IDM_ESCALAR, IDM_PLAT, IDM_DANCAR, IDM_BOLA, IDM_VOLEI,
                                      IDM_DORMIR_SOZINHO, IDM_ROTINA, IDM_ARREMESSAR, IDM_JANELA },
              (const WCHAR *const[]){ L"Reagir ao Claude Code", L"Reagir a m\x00fasica", L"Andar", L"Escalar a borda", L"Plataformas",
                                      L"Dan\x00e7" L"ar com m\x00fasica", L"Bola de futebol", L"Bola de v\x00f4lei", L"Dormir sozinho",
                                      L"Cama e almo\x00e7" L"o", BICHOS[g_bicho].acao == ACAO_RAIO ? L"Raio ao digitar" : L"Cesta ao digitar",
                                      L"Olhar a janela" }, g_extra ? 11 : 12, 2);
    if (!g_extra) {
        const WCHAR *av[N_AO];
        int ia[N_AO];
        for (int i = 0; i < N_AO; i++) { ia[i] = IDM_AVISO0 + i; av[i] = AVISOS_OPC[i].rotulo; }
        cfg_secao(L"Avisos");
        cfg_grade(CF_LIGA, ia, av, N_AO, 1);
        cfg_secao(L"Agente de IA");
        cfg_grade(CF_LIGA, (const int[]){ IDM_AG_LIGAR, IDM_AG_EMAIL },
                  (const WCHAR *const[]){ L"Dois cliques pergunta \x00e0 IA", L"Resumir e-mails novos com o Claude" }, 2, 1);
        cfg_grade(CF_ESCOLHA, (const int[]){ IDM_AG_MOTOR0, IDM_AG_MOTOR0 + 1, IDM_AG_MOTOR0 + 2 },
                  (const WCHAR *const[]){ L"Claude Code", L"OpenCode", L"Codex" }, 3, 3);
    }
    g_cfg.h = g_cfg.y + cfg_px(12);
}

/* ---------- desenho ---------- */

static void cfg_ret(HDC dc, int l, int t, int r, int b, unsigned rgb) { cam_ret(dc, (Ret){ l, t, r, b }, rgb); }

static void cfg_texto(HDC dc, const WCHAR *s, RECT r, unsigned rgb, UINT f) {
    SetTextColor(dc, RGB(rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255));
    DrawTextW(dc, s, -1, &r, f | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
}

static void cfg_pintar(HDC dc) {
    cfg_ret(dc, 0, 0, g_cfg.w, g_cfg.h, 0x30363D);
    cfg_ret(dc, 1, 1, g_cfg.w - 1, g_cfg.h - 1, 0x0D1117);
    SetBkMode(dc, TRANSPARENT);
    for (int k = 0; k < g_cfg.n; k++) {
        const CfgItem *c = &g_cfg.i[k];
        RECT r = c->r;
        SelectObject(dc, c->tipo == CF_SECAO ? g_cfg.negrito : g_cfg.fonte);
        if (c->tipo == CF_SECAO) { cfg_texto(dc, c->txt, r, 0xE09070, 0); continue; }
        int lig = cfg_ligado(c->id), u = cfg_px(1);
        if (k == g_cfg.foco) cfg_ret(dc, r.left, r.top, r.right, r.bottom, 0x8B949E);
        if (k == g_cfg.foco) cfg_ret(dc, r.left + u, r.top + u, r.right - u, r.bottom - u, 0x0D1117);
        if (k == g_cfg.hover) cfg_ret(dc, r.left + u, r.top + u, r.right - u, r.bottom - u, 0x1C2128);
        RECT t = { r.left + cfg_px(8), r.top, r.right - cfg_px(6), r.bottom };
        if (c->tipo == CF_ESCOLHA) {
            if (lig) cfg_ret(dc, r.left + 2 * u, r.top + 2 * u, r.right - 2 * u, r.bottom - 2 * u, 0xD97757);
            cfg_texto(dc, c->txt, t, lig ? 0x0D1117 : 0xC9D1D9, 0);
            continue;
        }
        int tw = cfg_px(26), th = cfg_px(14), x = t.right - tw, y = (r.top + r.bottom - th) / 2, b = th - 4 * u;
        cfg_ret(dc, x, y, x + tw, y + th, lig ? 0x2EA043 : 0x30363D);
        int bx = lig ? x + tw - 2 * u - b : x + 2 * u;
        cfg_ret(dc, bx, y + 2 * u, bx + b, y + 2 * u + b, lig ? 0xFFFFFF : 0x8B949E);
        t.right = x - cfg_px(6);
        cfg_texto(dc, c->txt, t, lig ? 0xF0F6FC : 0x9DA7B3, 0);
    }
}

/* ---------- janela ---------- */

static int cfg_item_em(int x, int y) {
    POINT p = { x, y };
    for (int k = 0; k < g_cfg.n; k++) if (g_cfg.i[k].tipo != CF_SECAO && PtInRect(&g_cfg.i[k].r, p)) return k;
    return -1;
}

static void cfg_clicar(int k) {
    if (k < 0 || k >= g_cfg.n || !g_cfg.i[k].id) return;
    int id = g_cfg.i[k].id;
    POINT pt;
    GetCursorPos(&pt);
    executar_comando(id, pt);
    if (!g_cfg.wnd) return;
    cfg_montar(); /* o rótulo da digitação muda com o bicho */
    InvalidateRect(g_cfg.wnd, NULL, FALSE);
}

/* setas e Tab: o próximo item, na ordem, ou o mais perto na linha de cima ou de baixo */
static void cfg_tecla(WPARAM t) {
    int k = g_cfg.foco;
    if (t == VK_TAB) t = GetKeyState(VK_SHIFT) < 0 ? VK_LEFT : VK_RIGHT;
    if (k < 0) { k = cfg_item_em(g_cfg.i[1].r.left, g_cfg.i[1].r.top); t = 0; }
    if (t == VK_LEFT || t == VK_RIGHT)
        do k = (k + (t == VK_RIGHT ? 1 : g_cfg.n - 1)) % g_cfg.n; while (g_cfg.i[k].tipo == CF_SECAO);
    if (t == VK_UP || t == VK_DOWN) {
        RECT r = g_cfg.i[k].r;
        for (int y = t == VK_UP ? r.top - 2 : r.bottom + 1; y > 0 && y < g_cfg.h; y += t == VK_UP ? -cfg_px(6) : cfg_px(6)) {
            int j = cfg_item_em(r.left + 2, y);
            if (j >= 0) { k = j; break; }
        }
    }
    g_cfg.foco = k;
    InvalidateRect(g_cfg.wnd, NULL, FALSE);
}

static LRESULT CALLBACK cfg_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps), mem = CreateCompatibleDC(dc);
        HBITMAP b = CreateCompatibleBitmap(dc, g_cfg.w, g_cfg.h);
        HGDIOBJ b0 = SelectObject(mem, b), f0 = SelectObject(mem, g_cfg.fonte);
        cfg_pintar(mem);
        BitBlt(dc, 0, 0, g_cfg.w, g_cfg.h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, f0);
        SelectObject(mem, b0);
        DeleteObject(b);
        DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEMOVE: {
        int k = cfg_item_em((short)LOWORD(l), (short)HIWORD(l));
        if (k == g_cfg.hover) return 0;
        g_cfg.hover = k;
        TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 };
        TrackMouseEvent(&t);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_MOUSELEAVE: g_cfg.hover = -1; InvalidateRect(h, NULL, FALSE); return 0;
    case WM_LBUTTONUP: g_cfg.foco = -1; cfg_clicar(cfg_item_em((short)LOWORD(l), (short)HIWORD(l))); return 0;
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) PostMessageW(h, WM_CLOSE, 0, 0);
        else if (w == VK_SPACE || w == VK_RETURN) cfg_clicar(g_cfg.foco);
        else if (w == VK_TAB || (w >= VK_LEFT && w <= VK_DOWN)) cfg_tecla(w);
        return 0;
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) PostMessageW(h, WM_CLOSE, 0, 0); return 0; /* clicou fora */
    case WM_DPICHANGED: PostMessageW(h, WM_CLOSE, 0, 0); return 0;
    case WM_DESTROY:
        g_cfg.wnd = NULL;
        DeleteObject(g_cfg.fonte);
        DeleteObject(g_cfg.negrito);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void config_abrir(void) {
    if (g_cfg.wnd) { SetForegroundWindow(g_cfg.wnd); return; }
    Ret corpo = { (int)g_pet.x, (int)g_pet.y, (int)g_pet.x + g_pet.w, (int)g_pet.y + g_pet.h };
    POINT c = { (corpo.l + corpo.r) / 2, (corpo.t + corpo.b) / 2 };
    Ret tela = tela_do_ponto(c);
    g_cfg.dpi = (int)GetDpiForWindow(g_wnd);
    if (g_cfg.dpi < 96) g_cfg.dpi = 96;
    for (cfg_montar(); g_cfg.h > tela.b - tela.t && g_cfg.dpi > 60; cfg_montar()) g_cfg.dpi -= 6; /* tela baixa: encolhe até caber */
    g_cfg.hover = g_cfg.foco = -1;
    Ret r = posicao_balao(corpo, g_cfg.w, g_cfg.h, 2 * g_esc, tela);
    g_cfg.wnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"pixel-pet-config", L"Configura\x00e7\x00f5" L"es do Pixel Pet", WS_POPUP,
                                r.l, r.t, g_cfg.w, g_cfg.h, NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (!g_cfg.wnd) return;
    for (int k = 0; k < 2; k++)
        *(k ? &g_cfg.negrito : &g_cfg.fonte) = CreateFontW(-MulDiv(9, g_cfg.dpi, 72), 0, 0, 0, k ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                                                           0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    ShowWindow(g_cfg.wnd, SW_SHOW);
    SetForegroundWindow(g_cfg.wnd);
}

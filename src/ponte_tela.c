/* Widget da Terceira Ponte (menu Câmeras). Incluído pelo main.c, no meio dele: usa os static de lá (e do
   camera_tela.c) e não compila sozinho.

   As 4 fotos da Ceturb e a situação do trânsito (Google) num cartão como o da câmera, em dois modos: o completo (5),
   com as fotos em coluna e a ponte em pé ao lado, e o de bolso (3), com duas linhas. Um clique no corpo alterna;
   borda, canto e ✕ nunca. ponte_net.c baixa numa thread e manda WM_PONTE_FOTO / WM_PONTE_ROTA; ponte_agendar (no
   ID_PONTE, só com o widget aberto) decide o que pedir: fotos só no modo 5, Google só com o widget aberto, nada com o
   usuário longe. Falha de rede nunca vira erro: fica o que já tinha ("sem conexão", "sem dados"). */

DO_PET struct {
    HDC dc;
    HBITMAP dib;
    HGDIOBJ orig;
    int w, h;
    long long captura; /* Last-Modified (UTC); 0 = sem */
    int falhou;        /* o último pedido dela falhou */
} g_pfoto[N_PONTE_CAMS];

DO_PET struct {
    ULONGLONG fotos_t, rotas_t; /* GetTickCount64 do último pedido; 0 = nunca */
    int fotos_falhas, rotas_falhas, fotos_pedindo, rotas_pedindo;
    int fotos_boas;   /* da série em andamento */
    int tem;                    /* já houve uma consulta boa ao Google */
    PonteSentido s[N_SENTIDOS];
    WCHAR hora[8];              /* HH:MM da última consulta boa */
    int fotos_s, google_min;    /* [ponte] fotos_s=, google_min= */
} g_pd;

DO_PET struct {
    HWND wnd;
    HDC dc;
    HBITMAP dib;
    HGDIOBJ orig;
    unsigned *px;
    HFONT fonte, fonte_peq;
    PonteGeo g;
    int dpi, x, y, hover;
    int modo, l5, l3;       /* 5 ou 3; a largura lógica de cada modo ([ponte] largura5=, largura3=) */
    int ativo, arrastando;  /* botão apertado; já passou do limiar de 4 px */
    int em0;                /* onde apertou (ponte_em) */
    int lados, larg0, x0, y0;
    Ret area;
    POINT inicio, off;
} g_ponte;

/* texto UTF-8 num retângulo; devolve a largura em px */
static int ponte_txt(HDC dc, const char *t, int n, Ret r, unsigned rgb, UINT alinha) {
    WCHAR w[160];
    int k = MultiByteToWideChar(CP_UTF8, 0, t, n, w, NQ(w) - 1);
    if (n < 0 && k > 0) k--; /* com -1 o terminador entra na conta */
    w[k] = 0;
    cam_texto(dc, w, r, rgb, alinha);
    SIZE sz = { 0, 0 };
    GetTextExtentPoint32W(dc, w, k, &sz);
    return sz.cx;
}

static int ponte_larg_txt(HDC dc, const char *t) {
    WCHAR w[160];
    int k = MultiByteToWideChar(CP_UTF8, 0, t, -1, w, NQ(w)) - 1;
    SIZE sz = { 0, 0 };
    if (k > 0) GetTextExtentPoint32W(dc, w, k, &sz);
    return sz.cx;
}

/* a situação de um trecho / de um sentido (cinza sem dados) */
static int ponte_cls_trecho(int sentido, int t) { return g_pd.tem ? g_pd.s[sentido].trecho[t] : PONTE_SEM; }
static int ponte_cls(int sentido) { return g_pd.tem ? g_pd.s[sentido].classe : PONTE_SEM; }

static void ponte_bola(HDC dc, int cx, int cy, int r, int borda, unsigned cor) {
    HBRUSH b = CreateSolidBrush(RGB(cor >> 16 & 255, cor >> 8 & 255, cor & 255));
    HPEN p = CreatePen(PS_SOLID, borda, RGB(0x0D, 0x11, 0x17));
    HGDIOBJ b0 = SelectObject(dc, b), p0 = SelectObject(dc, p);
    Ellipse(dc, cx - r, cy - r, cx + r + 1, cy + r + 1);
    SelectObject(dc, b0);
    SelectObject(dc, p0);
    DeleteObject(b);
    DeleteObject(p);
}

static void ponte_render(void) {
    if (!g_ponte.wnd || !g_ponte.px) return;
    const PonteGeo *g = &g_ponte.g;
    HDC dc = g_ponte.dc;
    int d = g_ponte.dpi, s1 = MulDiv(1, d, 96) < 1 ? 1 : MulDiv(1, d, 96);
    long long agora = cam_agora_utc();
    char t[160], tm[16];
    cam_ret(dc, (Ret){ 0, 0, g->w, g->h }, 0x0D1117);
    HGDIOBJ fonte0 = SelectObject(dc, g_ponte.fonte);
    SetBkMode(dc, TRANSPARENT);
    if (g->modo == 5) {
        /* linha 1: "● <situação> · HH:MM"; linha 2: "→ V. Velha 4 min · → Vitória 12 min" */
        int pior = ponte_cabecalho(ponte_cls(PONTE_S), ponte_cls(PONTE_N), t, sizeof t);
        Ret r = g->cab[0];
        r.l += ponte_txt(dc, "\xe2\x97\x8f ", -1, r, PONTE_COR[pior], DT_LEFT);
        r.l += ponte_txt(dc, t, -1, r, 0xC9D1D9, DT_LEFT);
        if (g_pd.tem) {
            char h8[16];
            WideCharToMultiByte(CP_UTF8, 0, g_pd.hora, -1, h8, sizeof h8, NULL, NULL);
            snprintf(t, sizeof t, " \xc2\xb7 %s", h8);
            ponte_txt(dc, t, -1, r, 0x8B949E, DT_LEFT);
        }
        r = g->cab[1];
        for (int s = 0; s < N_SENTIDOS; s++) {
            if (s) r.l += ponte_txt(dc, " \xc2\xb7 ", -1, r, 0x8B949E, DT_LEFT);
            r.l += ponte_txt(dc, s == PONTE_S ? "\xe2\x86\x92 V. Velha " : "\xe2\x86\x92 Vit\xc3\xb3ria ", -1, r, 0xC9D1D9, DT_LEFT);
            ponte_tempo(g_pd.tem ? g_pd.s[s].dur_s : 0, tm, sizeof tm);
            r.l += ponte_txt(dc, tm, -1, r, PONTE_COR[ponte_cls(s)], DT_LEFT);
        }
        cam_ret(dc, (Ret){ 0, g->sep_y, g->w, g->sep_y + g->sep_h }, 0x30363D);
        /* as fotos, com borda neutra e a legenda só com o nome: a foto pega as duas mãos, a cor ficava ambígua
          ; a situação fica no desenho da ponte */
        SelectObject(dc, g_ponte.fonte_peq);
        SetStretchBltMode(dc, HALFTONE);
        SetBrushOrgEx(dc, 0, 0, NULL);
        for (int i = 0; i < N_PONTE_CAMS; i++) {
            Ret f = g->foto[i];
            cam_ret(dc, g->moldura[i], 0x30363D);
            if (g_pfoto[i].dib) {
                Ret c = ponte_recorte(g_pfoto[i].w, g_pfoto[i].h, f.r - f.l, f.b - f.t);
                StretchBlt(dc, f.l, f.t, f.r - f.l, f.b - f.t, g_pfoto[i].dc, c.l, c.t, c.r - c.l, c.b - c.t, SRCCOPY);
            } else {
                cam_ret(dc, f, 0x161B22);
                cam_texto(dc, g_pfoto[i].falhou ? L"sem conex\x00e3o" : L"carregando\x2026", f, 0x8B949E, DT_CENTER);
            }
            ponte_legenda(i, g_pfoto[i].dib && cam_foto_parada(g_pfoto[i].captura, agora), t, sizeof t);
            ponte_txt(dc, t, -1, g->legenda[i], 0x8B949E, DT_LEFT | DT_END_ELLIPSIS);
        }
        /* a ponte em pé: Vitória em cima, as duas mãos com 3 trechos, as câmeras perto do topo e da base */
        ponte_txt(dc, "VIT\xc3\x93RIA", -1, g->nome_cima, 0x8B949E, DT_CENTER);
        ponte_txt(dc, "V. VELHA", -1, g->nome_baixo, 0x8B949E, DT_CENTER);
        cam_ret(dc, g->lado[0], 0xE6EDF3);
        cam_ret(dc, g->lado[1], 0xE6EDF3);
        cam_ret(dc, g->meio, 0x6E7681);
        for (int s = 0; s < N_SENTIDOS; s++)
            for (int k3 = 0; k3 < 3; k3++) cam_ret(dc, ponte_trecho_ret(g, s, k3), PONTE_COR[ponte_cls_trecho(s, k3)]);
        SelectObject(dc, g_ponte.fonte);
        Ret ms = g->mao[PONTE_S], mn = g->mao[PONTE_N];
        int ym = (ms.t + ms.b) / 2, ah = g->fonte * 2;
        ponte_txt(dc, "\xe2\x86\x93", -1, (Ret){ ms.l - ah, ym - ah, ms.r + ah, ym + ah }, 0x0D1117, DT_CENTER);
        ponte_txt(dc, "\xe2\x86\x91", -1, (Ret){ mn.l - ah, ym - ah, mn.r + ah, ym + ah }, 0x0D1117, DT_CENTER);
        int bb = g->ponto_r / 3 < 1 ? 1 : g->ponto_r / 3;
        for (int k2 = 0; k2 < 2; k2++) ponte_bola(dc, g->ponto_x, g->ponto_y[k2], g->ponto_r, bb, 0xE6EDF3);
    } else {
        /* "Terceira Ponte · HH:MM" e uma linha por sentido: nome, 3 barrinhas na ordem do caminho e o tempo */
        SelectObject(dc, g_ponte.fonte_peq);
        char h8[16] = "";
        if (g_pd.tem) WideCharToMultiByte(CP_UTF8, 0, g_pd.hora, -1, h8, sizeof h8, NULL, NULL);
        snprintf(t, sizeof t, g_pd.tem ? "Terceira Ponte \xc2\xb7 %s" : "Terceira Ponte%s", h8);
        ponte_txt(dc, t, -1, g->titulo, 0x8B949E, DT_LEFT);
        SelectObject(dc, g_ponte.fonte);
        int vaga = ponte_larg_txt(dc, " 99 min"), bw = g->barra_w, gap = g->barra_gap;
        for (int s = 0; s < N_SENTIDOS; s++) {
            Ret l = g->linha[s];
            ponte_txt(dc, s == PONTE_S ? "Vit\xc3\xb3ria \xe2\x86\x92 V. Velha" : "V. Velha \xe2\x86\x92 Vit\xc3\xb3ria", -1, l,
                      0xC9D1D9, DT_LEFT);
            ponte_tempo(g_pd.tem ? g_pd.s[s].dur_s : 0, tm, sizeof tm);
            ponte_txt(dc, tm, -1, l, PONTE_COR[ponte_cls(s)], DT_RIGHT);
            int x0 = l.r - vaga - 3 * bw - 2 * gap, ym = (l.t + l.b) / 2;
            for (int k3 = 0; k3 < 3; k3++) {
                int x = x0 + k3 * (bw + gap);
                cam_ret(dc, (Ret){ x, ym - g->barra_h / 2, x + bw, ym - g->barra_h / 2 + g->barra_h },
                        PONTE_COR[ponte_cls_trecho(s, k3)]);
            }
        }
    }
    if (g_ponte.hover) cam_xis(dc, g->xis, d, s1);
    SelectObject(dc, fonte0);
    widget_cartao(g_ponte.px, g->w, g->h, g->raio, s1, WIDGET_BORDA);
    POINT pos = { g_ponte.x, g_ponte.y }, zero = { 0, 0 };
    SIZE tam = { g->w, g->h };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_ponte.wnd, NULL, &pos, &tam, g_ponte.dc, &zero, 0, &bf, ULW_ALPHA);
}

/* a área útil do monitor do widget */
static Ret ponte_area(void) {
    MONITORINFO mi = { .cbSize = sizeof mi };
    GetMonitorInfoW(MonitorFromWindow(g_ponte.wnd, MONITOR_DEFAULTTONEAREST), &mi);
    return (Ret){ mi.rcWork.left, mi.rcWork.top, mi.rcWork.right, mi.rcWork.bottom };
}

/* geometria (no modo 5, cabendo na altura da área útil), DIB e fontes na dpi da janela */
static void ponte_medir(void) {
    UINT dpi = GetDpiForWindow(g_ponte.wnd);
    g_ponte.dpi = dpi ? (int)dpi : 96;
    Ret a = ponte_area();
    g_ponte.g = ponte_geo(g_ponte.dpi, g_ponte.modo, g_ponte.modo == 5 ? g_ponte.l5 : g_ponte.l3, a.b - a.t);
    g_ponte.px = dib_nova(&g_ponte.dc, &g_ponte.dib, &g_ponte.orig, g_ponte.g.w, g_ponte.g.h);
    if (g_ponte.fonte) DeleteObject(g_ponte.fonte);
    if (g_ponte.fonte_peq) DeleteObject(g_ponte.fonte_peq);
    g_ponte.fonte = CreateFontW(-g_ponte.g.fonte, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY,
                                FIXED_PITCH | FF_MODERN, L"Consolas");
    g_ponte.fonte_peq = CreateFontW(-g_ponte.g.fonte_peq, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                                    CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
}

static void ponte_gravar(void) {
    WCHAR v[16];
    wsprintfW(v, L"%d", g_ponte.x);
    WritePrivateProfileStringW(L"ponte", L"x", v, g_ini);
    wsprintfW(v, L"%d", g_ponte.y);
    WritePrivateProfileStringW(L"ponte", L"y", v, g_ini);
    wsprintfW(v, L"%d", g_ponte.modo);
    WritePrivateProfileStringW(L"ponte", L"modo", v, g_ini);
    wsprintfW(v, L"%d", g_ponte.l5);
    WritePrivateProfileStringW(L"ponte", L"largura5", v, g_ini);
    wsprintfW(v, L"%d", g_ponte.l3);
    WritePrivateProfileStringW(L"ponte", L"largura3", v, g_ini);
}

/* o que pedir à thread agora (no ID_PONTE, ao abrir e ao alternar) */
static void ponte_agendar(void) {
    LASTINPUTINFO li = { sizeof li, 0 };
    GetLastInputInfo(&li);
    ULONGLONG agora = GetTickCount64();
    PonteAgenda a = { .modo = g_ponte.wnd ? g_ponte.modo : 0,
                      .pausa = GetTickCount() - li.dwTime > OCIOSO_MS,
                      .agora = agora, .fotos_t = g_pd.fotos_t, .rotas_t = g_pd.rotas_t,
                      .fotos_s = g_pd.fotos_s, .google_min = g_pd.google_min,
                      .fotos_falhas = g_pd.fotos_falhas, .rotas_falhas = g_pd.rotas_falhas,
                      .fotos_pedindo = g_pd.fotos_pedindo, .rotas_pedindo = g_pd.rotas_pedindo };
    int j = ponte_agenda(&a);
    if (!j || !ponte_net_pedir(g_wnd, WM_PONTE_FOTO, WM_PONTE_ROTA, j)) return;
    if (j & PONTE_J_FOTOS) {
        g_pd.fotos_pedindo = 1;
        g_pd.fotos_t = agora;
        g_pd.fotos_boas = 0;
    }
    if (j & PONTE_J_ROTAS) {
        g_pd.rotas_pedindo = 1;
        g_pd.rotas_t = agora;
    }
}

static void ponte_abrir(void) {
    if (g_ponte.wnd) return;
    g_ponte.wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
                                  L"pixel-pet-ponte", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (!g_ponte.wnd) return;
    g_pd.fotos_s = (int)GetPrivateProfileIntW(L"ponte", L"fotos_s", PONTE_FOTOS_S, g_ini);
    g_pd.google_min = (int)GetPrivateProfileIntW(L"ponte", L"google_min", PONTE_GOOGLE_MIN, g_ini);
    g_ponte.modo = GetPrivateProfileIntW(L"ponte", L"modo", 5, g_ini) == 3 ? 3 : 5;
    g_ponte.l5 = (int)GetPrivateProfileIntW(L"ponte", L"largura5", PONTE_LARG5, g_ini);
    g_ponte.l3 = (int)GetPrivateProfileIntW(L"ponte", L"largura3", PONTE_LARG3, g_ini);
    /* a posição gravada, se o monitor dela ainda existe; senão ao lado do pet */
    WCHAR vx[16], vy[16];
    int salva = GetPrivateProfileStringW(L"ponte", L"x", L"", vx, 16, g_ini) &&
                GetPrivateProfileStringW(L"ponte", L"y", L"", vy, 16, g_ini);
    PonteGeo g0 = ponte_geo(GetDpiForWindow(g_wnd), g_ponte.modo, g_ponte.modo == 5 ? g_ponte.l5 : g_ponte.l3, 0);
    int x = salva ? _wtoi(vx) : 0, y = salva ? _wtoi(vy) : 0;
    if (!salva || !cam_pos_valida(&g_telas, x, y, g0.w, g0.h)) {
        Ret corpo = { (int)g_pet.x, (int)g_pet.y - g_alto, (int)g_pet.x + g_pet.w, (int)g_pet.y + g_pet.h };
        POINT c = { (corpo.l + corpo.r) / 2, (corpo.t + corpo.b) / 2 };
        Ret b = posicao_balao(corpo, g0.w, g0.h, 2 * g_esc, tela_do_ponto(c));
        x = b.l;
        y = b.t;
    }
    SetWindowPos(g_ponte.wnd, NULL, x, y, 1, 1, SWP_NOZORDER | SWP_NOACTIVATE); /* a dpi é a do monitor de lá */
    ponte_medir();
    cam_prender(&g_telas, &x, &y, g_ponte.g.w, g_ponte.g.h);
    g_ponte.x = x;
    g_ponte.y = y;
    g_ponte.hover = g_ponte.ativo = g_ponte.arrastando = g_ponte.lados = 0;
    ponte_render();
    ShowWindow(g_ponte.wnd, SW_SHOWNOACTIVATE);
    SetTimer(g_wnd, ID_PONTE, 5000, NULL);
    ponte_agendar(); /* dado velho: pede já */
}

static void ponte_fechar(void) {
    if (!g_ponte.wnd) return;
    if (GetCapture() == g_ponte.wnd) ReleaseCapture();
    DestroyWindow(g_ponte.wnd);
    KillTimer(g_wnd, ID_PONTE);
    dib_soltar(&g_ponte.dc, &g_ponte.dib, g_ponte.orig);
    if (g_ponte.fonte) DeleteObject(g_ponte.fonte);
    if (g_ponte.fonte_peq) DeleteObject(g_ponte.fonte_peq);
    memset(&g_ponte, 0, sizeof g_ponte);
}

/* um clique no corpo: 5 <-> 3, o canto de cima/esquerda parado, inteiro na tela */
static void ponte_alternar(void) {
    g_ponte.modo = g_ponte.modo == 5 ? 3 : 5;
    ponte_medir();
    atualizar_telas();
    cam_prender(&g_telas, &g_ponte.x, &g_ponte.y, g_ponte.g.w, g_ponte.g.h);
    ponte_gravar();
    ponte_render();
    ponte_agendar(); /* foi pro 5 com fotos velhas: pede já */
}

static LRESULT CALLBACK ponte_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_MOUSEMOVE: {
        if (!g_ponte.hover) {
            g_ponte.hover = 1;
            TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 };
            TrackMouseEvent(&t);
            ponte_render();
        }
        if (!g_ponte.ativo) return 0;
        POINT c;
        GetCursorPos(&c);
        if (g_ponte.lados) { /* redimensionando: na proporção, nos limites, ao vivo */
            int nx, ny, n = ponte_redim(g_ponte.dpi, g_ponte.modo, g_ponte.larg0, g_ponte.x0, g_ponte.y0, g_ponte.lados,
                                        c.x - g_ponte.inicio.x, c.y - g_ponte.inicio.y, g_ponte.area, &nx, &ny);
            if (n == g_ponte.g.larg && nx == g_ponte.x && ny == g_ponte.y) return 0;
            if (n != g_ponte.g.larg) {
                if (g_ponte.modo == 5) g_ponte.l5 = n;
                else g_ponte.l3 = n;
                ponte_medir();
            }
            g_ponte.x = nx;
            g_ponte.y = ny;
            ponte_render();
            return 0;
        }
        if (!g_ponte.arrastando && (abs(c.x - g_ponte.inicio.x) > 4 || abs(c.y - g_ponte.inicio.y) > 4))
            g_ponte.arrastando = g_ponte.em0 == CAM_W_CORPO;
        if (g_ponte.arrastando) {
            g_ponte.x = c.x - g_ponte.off.x;
            g_ponte.y = c.y - g_ponte.off.y;
            ponte_render();
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        g_ponte.hover = 0;
        ponte_render();
        return 0;
    case WM_LBUTTONDOWN: {
        int em = ponte_em(&g_ponte.g, (short)LOWORD(l), (short)HIWORD(l), g_ponte.hover);
        if (em == CAM_W_FECHAR) {
            ponte_fechar();
            return 0;
        }
        SetCapture(h);
        GetCursorPos(&g_ponte.inicio);
        g_ponte.off.x = g_ponte.inicio.x - g_ponte.x;
        g_ponte.off.y = g_ponte.inicio.y - g_ponte.y;
        g_ponte.ativo = 1;
        g_ponte.arrastando = 0;
        g_ponte.em0 = em;
        g_ponte.lados = em & CAM_W_BORDA ? em & ~CAM_W_BORDA : 0; /* na borda: redimensiona */
        g_ponte.larg0 = g_ponte.g.larg;
        g_ponte.x0 = g_ponte.x;
        g_ponte.y0 = g_ponte.y;
        if (g_ponte.lados) g_ponte.area = ponte_area();
        return 0;
    }
    case WM_SETCURSOR: /* a seta de redimensionar na faixa da borda */
        if (LOWORD(l) == HTCLIENT) {
            POINT c;
            GetCursorPos(&c);
            HCURSOR k = cam_cursor(ponte_em(&g_ponte.g, c.x - g_ponte.x, c.y - g_ponte.y, g_ponte.hover));
            if (k) {
                SetCursor(k);
                return TRUE;
            }
        }
        break;
    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED: {
        if (!g_ponte.ativo) return 0;
        g_ponte.ativo = 0;
        POINT c;
        GetCursorPos(&c);
        if (m == WM_LBUTTONUP) ReleaseCapture();
        if (g_ponte.lados) { /* soltou a borda: inteiro na tela, e lembra tamanho e posição */
            g_ponte.lados = 0;
            atualizar_telas();
            cam_prender(&g_telas, &g_ponte.x, &g_ponte.y, g_ponte.g.w, g_ponte.g.h);
            ponte_gravar();
        } else if (g_ponte.arrastando) { /* soltou: na dpi de onde ficou, inteiro na tela, e lembra a posição */
            g_ponte.arrastando = 0;
            if ((int)GetDpiForWindow(h) != g_ponte.dpi) ponte_medir();
            atualizar_telas();
            cam_prender(&g_telas, &g_ponte.x, &g_ponte.y, g_ponte.g.w, g_ponte.g.h);
            ponte_gravar();
        } else if (m == WM_LBUTTONUP && ponte_soltou(g_ponte.em0, c.x - g_ponte.inicio.x, c.y - g_ponte.inicio.y)) {
            ponte_alternar();
            return 0;
        }
        ponte_render();
        return 0;
    }
    case WM_DPICHANGED:
        if (g_ponte.wnd) {
            ponte_medir();
            if (!g_ponte.arrastando) cam_prender(&g_telas, &g_ponte.x, &g_ponte.y, g_ponte.g.w, g_ponte.g.h);
            ponte_render();
        }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

/* uma foto chegou da thread (em série; a última fecha a série) */
static void ponte_foto_chegou(WPARAM w, CamFoto *f) {
    int i = (int)(w & 0xFF), ok = (int)(w >> 8 & 1);
    if (i >= N_PONTE_CAMS) i = N_PONTE_CAMS - 1;
    if (ok && f && f->px) {
        if (f->w != g_pfoto[i].w || f->h != g_pfoto[i].h || !g_pfoto[i].dib) {
            unsigned *px = dib_nova(&g_pfoto[i].dc, &g_pfoto[i].dib, &g_pfoto[i].orig, f->w, f->h);
            g_pfoto[i].w = px ? f->w : 0;
            g_pfoto[i].h = px ? f->h : 0;
        }
        if (g_pfoto[i].dib) {
            BITMAP bm;
            GetObjectW(g_pfoto[i].dib, sizeof bm, &bm);
            memcpy(bm.bmBits, f->px, (size_t)f->w * f->h * 4);
            if (PONTE_CAMS[i].espelhar) ponte_espelhar(bm.bmBits, f->w, f->h);
            g_pfoto[i].captura = f->captura_utc;
            g_pfoto[i].falhou = 0;
            g_pd.fotos_boas++;
        }
    } else g_pfoto[i].falhou = 1;
    if (f) {
        cam_foto_liberar(f);
        free(f);
    }
    if (i == N_PONTE_CAMS - 1) {
        g_pd.fotos_pedindo = 0;
        g_pd.fotos_falhas = g_pd.fotos_boas ? 0 : g_pd.fotos_falhas + 1;
    }
    ponte_render();
}

/* as rotas chegaram (os dois sentidos juntos) */
static void ponte_rotas_chegou(PonteRotas *r) {
    g_pd.rotas_pedindo = 0;
    if (!r) { g_pd.rotas_falhas++; return; }
    int boas = 0;
    for (int s = 0; s < N_SENTIDOS; s++)
        if (r->res[s] == PONTE_P_OK) {
            g_pd.s[s] = r->s[s];
            boas++;
        }
    if (boas) {
        SYSTEMTIME st;
        GetLocalTime(&st);
        wsprintfW(g_pd.hora, L"%02d:%02d", st.wHour, st.wMinute);
        if (!g_pd.tem) /* a primeira: o sentido que falhou fica sem dados */
            for (int s = 0; s < N_SENTIDOS; s++)
                if (r->res[s] != PONTE_P_OK) g_pd.s[s] = r->s[s];
        g_pd.tem = 1;
        g_pd.rotas_falhas = 0;
    } else if (r->motivo == PONTE_R_FALHOU) g_pd.rotas_falhas++; /* sem chave ou sem cota não é falha de rede */
    free(r);
    ponte_render();
}

/* monitor, resolução ou área útil mudou: cabe na altura e fica numa tela */
static void ponte_telas_mudaram(void) {
    if (!g_ponte.wnd) return;
    ponte_medir();
    cam_prender(&g_telas, &g_ponte.x, &g_ponte.y, g_ponte.g.w, g_ponte.g.h);
    ponte_render();
}

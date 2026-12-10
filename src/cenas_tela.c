/* Janelas das cenas do Dr. Domm (luta, raios do céu, Wakanda, martelo).
   Incluído pelo main.c, no meio dele: usa os static de lá e não compila sozinho. */

/* ---------- janela da luta: o Tór, os raios do martelo e os balões ---------- */

static unsigned cor_tor(char c) {
    for (int i = 0; i < NQ(PAL_TOR); i++)
        if (PAL_TOR[i].c == c) return 0xFF000000u | PAL_TOR[i].rgb;
    return 0;
}

/* quadrado de s x s na DIB da luta, cortado nas bordas dela (que já é a tela do Domm) */
static void luta_bloco(int x, int y, int s, unsigned c) {
    for (int j = y < 0 ? 0 : y; j < y + s && j < g_luta_h; j++)
        for (int i = x < 0 ? 0 : x; i < x + s && i < g_luta_w; i++) g_luta_px[j * g_luta_dw + i] = c;
}

/* o Tór, espelhado se virado pra esquerda e girado k quartos de volta (horário) em volta do meio do quadro */
static void luta_pintar_tor(const char *const *linhas, int x0, int y0, int s, int esp, int k) {
    int w = (k & 1) ? SPR_H : SPR_W, h = (k & 1) ? SPR_W : SPR_H;
    x0 += (SPR_W - w) * s / 2;
    y0 += (SPR_H - h) * s / 2;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int sx = x, sy = y;
            if (k == 1) { sx = y; sy = SPR_H - 1 - x; }
            else if (k == 2) { sx = SPR_W - 1 - x; sy = SPR_H - 1 - y; }
            else if (k == 3) { sx = SPR_W - 1 - y; sy = x; }
            char c = linhas[sy][esp ? SPR_W - 1 - sx : sx];
            if (c != '.') luta_bloco(x0 + x * s, y0 + y * s, s, cor_tor(c));
        }
}

/* Balão de várias linhas (balao_quebrar, pet.c), com rabinho apontando pra cabeça de quem fala. Mesmo
   desenho do balão do pet (borda, fundo branco, cantos cortados, texto escuro), medido com a mesma fonte. */
typedef struct { LinhaBalao l[BALAO_MAX_LINHAS]; int n, lh, pad, cauda; Ret r; int bico_x; const WCHAR *txt; } Balao;

static int largura_texto(const wchar_t *s, int n, void *dc) {
    SIZE t;
    GetTextExtentPoint32W((HDC)dc, s, n, &t);
    return t.cx;
}

/* mede e posiciona: o bico em (ax, ay), o corpo aberto pro lado afasta, tudo dentro da tela m */
static void balao_montar(Balao *b, HDC dc, const WCHAR *txt, int ax, int ay, int afasta, const Ret *m) {
    UINT dpi = GetDpiForWindow(g_wnd);
    if (!dpi) dpi = 96;
    TEXTMETRICW tm;
    GetTextMetricsW(dc, &tm);
    b->txt = txt;
    b->n = balao_quebrar(txt, MulDiv(BALAO_LARGURA, (int)dpi, 96), largura_texto, dc, b->l, BALAO_MAX_LINHAS);
    b->lh = tm.tmHeight;
    b->pad = g_esc * 2;
    b->cauda = g_esc * 2;
    int tw = 0;
    for (int i = 0; i < b->n; i++) {
        int w = largura_texto(txt + b->l[i].ini, b->l[i].n, dc);
        if (w > tw) tw = w;
    }
    int bw = tw + b->pad * 2, bh = b->n * b->lh + b->pad;
    int l = afasta > 0 ? ax - 4 * g_esc : ax + 4 * g_esc - bw, base = ay - g_esc / 2 - b->cauda;
    if (l + bw > m->r) l = m->r - bw;
    if (l < m->l) l = m->l;
    int t = base - bh;
    if (t < m->t) t = m->t; /* sem lugar em cima: desce (o rabinho encolhe) */
    b->r = (Ret){ l, t, l + bw, t + bh };
    b->bico_x = ax < l + b->pad ? l + b->pad : ax > l + bw - b->pad ? l + bw - b->pad : ax;
}

/* quadrado de s x s numa DIB de largura dw, cortado na parte usada (w x h) */
static void bloco_em(unsigned *px, int dw, int w, int h, int x, int y, int s, unsigned c) {
    for (int j = y < 0 ? 0 : y; j < y + s && j < h; j++)
        for (int i = x < 0 ? 0 : x; i < x + s && i < w; i++) px[(size_t)j * dw + i] = c;
}

/* o balão numa DIB (dc; pixels px com largura dw, parte usada w x h) cujo canto está em (ox, oy) na tela */
static void balao_pintar_em(HDC dc, unsigned *px, int dw, int w, int h, const Balao *b, int ox, int oy) {
    unsigned borda = cor('D'), fundo = 0xFFFFFFFFu;
    int x = b->r.l - ox, y = b->r.t - oy, bw = b->r.r - b->r.l, bh = b->r.b - b->r.t;
    for (int j = 0; j < bh; j++)
        for (int i = 0; i < bw; i++) {
            if ((i == 0 || i == bw - 1) && (j == 0 || j == bh - 1)) continue;
            int borda_aqui = i == 0 || j == 0 || i == bw - 1 || j == bh - 1;
            bloco_em(px, dw, w, h, x + i, y + j, 1, borda_aqui ? borda : fundo);
        }
    /* rabinho: triângulo pra baixo, fundido com a base do balão */
    int bx = b->bico_x - ox;
    for (int j = 0; j < b->cauda; j++) {
        int hw = (b->cauda - 1 - j) / 2;
        for (int i = -hw; i <= hw; i++) bloco_em(px, dw, w, h, bx + i, y + bh - 1 + j, 1, i == -hw || i == hw ? borda : fundo);
        if (j == b->cauda - 1) bloco_em(px, dw, w, h, bx, y + bh - 1 + j, 1, borda);
    }
    HGDIOBJ antiga = SelectObject(dc, g_fonte);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(0x2B, 0x1D, 0x17));
    for (int i = 0; i < b->n; i++) { /* cada linha centrada */
        int lw = largura_texto(b->txt + b->l[i].ini, b->l[i].n, dc);
        TextOutW(dc, x + (bw - lw) / 2, y + b->pad / 2 + i * b->lh, b->txt + b->l[i].ini, b->l[i].n);
    }
    SelectObject(dc, antiga);
    GdiFlush();
    /* GDI zera o alpha do que escreve: o miolo do balão é todo opaco */
    for (int j = 1; j < bh - 1; j++)
        for (int i = 1; i < bw - 1; i++)
            if (x + i >= 0 && x + i < w && y + j >= 0 && y + j < h) px[(size_t)(y + j) * dw + x + i] |= 0xFF000000u;
}

/* o balão na DIB da luta */
static void balao_pintar(const Balao *b, int ox, int oy) { balao_pintar_em(g_luta_dc, g_luta_px, g_luta_dw, g_luta_w, g_luta_h, b, ox, oy); }

/* acabou a cena (ou abortou): janela, DIB e DC somem juntos */
static void soltar_luta(void) {
    if (g_wluta) { DestroyWindow(g_wluta); g_wluta = NULL; }
    if (g_luta_dib) {
        SelectObject(g_luta_dc, g_luta_orig);
        DeleteObject(g_luta_dib);
        g_luta_dib = NULL;
    }
    if (g_luta_dc) { DeleteDC(g_luta_dc); g_luta_dc = NULL; }
    g_luta_orig = NULL;
    g_luta_px = NULL;
    g_luta_dw = g_luta_dh = g_luta_w = g_luta_h = 0;
}

static Ret uniao(Ret a, Ret b) {
    return (Ret){ a.l < b.l ? a.l : b.l, a.t < b.t ? a.t : b.t, a.r > b.r ? a.r : b.r, a.b > b.b ? a.b : b.b };
}

static int no_ret(const Ret *r, int x, int y) { return x >= r->l && x < r->r && y >= r->t && y < r->b; }

/* o monitor do palco onde está o ponto (o balão de quem fala fica dentro dele); fora, o do Domm */
static Ret palco_do_ponto(const Luta *l, int x, int y) {
    for (int i = 0; i < l->npalco; i++)
        if (no_ret(&l->palco[i], x, y)) return l->palco[i];
    return l->tela;
}

/* A luta tem uma janela só dela, no padrão da do raio (layered, clique passa, sem foco, fora da lista de
   chão, acima do pet), criada quando o Tór entra em cena e destruída quando ele sai (ou a cena aborta),
   com a DIB e o DC junto. Anda com o Tór a cada quadro (na travessia, de um monitor ao outro). Cobre o Tór,
   os efeitos e o balão da vez, e é cortada no palco: a área de trabalho do monitor do Domm (o Tór entra e
   sai pela borda sem aparecer no monitor do lado) ou, na travessia, a união dela com a do outro monitor. */
static void sincronizar_luta(void) {
    if (!g_ligado || !pet_luta_visivel(&g_pet)) {
        soltar_luta();
        return;
    }
    const Pet *p = &g_pet;
    const Luta *l = &p->luta;
    Ret m = l->palco[0], tor = luta_tor(p), gr = luta_grade(p);
    for (int i = 1; i < l->npalco; i++) m = uniao(m, l->palco[i]);
    if (!g_luta_dc) g_luta_dc = CreateCompatibleDC(NULL);
    if (!g_luta_dc) return;
    int ax, ay, afasta, quem = luta_balao(p, &ax, &ay, &afasta);
    Balao b = { 0 };
    Ret w = gr;
    if (quem != BALAO_NENHUM) {
        HGDIOBJ antiga = SelectObject(g_luta_dc, g_fonte);
        Ret mb = palco_do_ponto(l, ax, ay);
        balao_montar(&b, g_luta_dc, quem == BALAO_TOR ? LUTA_FALA_TOR : LUTA_FALA_DOMM, ax, ay, afasta, &mb);
        SelectObject(g_luta_dc, antiga);
        Ret br = b.r;
        br.b += b.cauda;
        w = uniao(w, br);
    }
    /* corta no palco */
    if (w.l < m.l) w.l = m.l;
    if (w.t < m.t) w.t = m.t;
    if (w.r > m.r) w.r = m.r;
    if (w.b > m.b) w.b = m.b;
    int nova = !g_wluta;
    if (nova) {
        g_wluta = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                                  L"pixel-pet-luta", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
        if (!g_wluta) return;
    }
    if (w.r <= w.l || w.b <= w.t) { /* ainda (ou já) inteiro fora da tela */
        ShowWindow(g_wluta, SW_HIDE);
        g_luta_ret = (Ret){ 0 };
        return;
    }
    int ww = w.r - w.l, wh = w.b - w.t;
    if (ww > g_luta_dw || wh > g_luta_dh) { /* cresce quando precisa; só vive enquanto a cena dura */
        if (g_luta_dib) {
            SelectObject(g_luta_dc, g_luta_orig);
            DeleteObject(g_luta_dib);
            g_luta_dib = NULL;
            g_luta_px = NULL;
        }
        int dw = ww > g_luta_dw ? ww : g_luta_dw, dh = wh > g_luta_dh ? wh : g_luta_dh;
        BITMAPINFO bi = { 0 };
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = dw;
        bi.bmiHeader.biHeight = -dh;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        g_luta_dib = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&g_luta_px, NULL, 0);
        if (!g_luta_dib) { g_luta_px = NULL; g_luta_dw = g_luta_dh = 0; return; }
        HGDIOBJ antigo = SelectObject(g_luta_dc, g_luta_dib);
        if (!g_luta_orig) g_luta_orig = antigo;
        g_luta_dw = dw;
        g_luta_dh = dh;
    }
    g_luta_w = ww;
    g_luta_h = wh;
    for (int j = 0; j < wh; j++) memset(g_luta_px + (size_t)j * g_luta_dw, 0, (size_t)ww * 4);
    int giro, esp, quadro = luta_quadro_tor(p, &giro, &esp), ox = luta_tremor(p) * g_esc;
    luta_pintar_tor(TOR_Q[quadro], tor.l + ox - w.l, tor.t - w.t, g_esc, esp, giro);
    /* os efeitos por cima do Tór (raios em volta do martelo, faíscas do contato), espelhados como ele */
    static char grade[LUTA_GH][LUTA_GW];
    luta_desenhar(p, grade);
    for (int y = 0; y < LUTA_GH; y++)
        for (int x = 0; x < LUTA_GW; x++) {
            char c = grade[y][esp ? LUTA_GW - 1 - x : x];
            if (c != '.') luta_bloco(gr.l + ox - w.l + x * g_esc, gr.t - w.t + y * g_esc, g_esc, cor_tor(c));
        }
    if (quem != BALAO_NENHUM) balao_pintar(&b, w.l, w.t);
    /* monitores de alturas diferentes: o palco não é um retângulo, e o que cai fora dos dois some */
    if (l->npalco > 1 && (l->palco[0].t != l->palco[1].t || l->palco[0].b != l->palco[1].b))
        for (int j = 0; j < wh; j++)
            for (int i = 0; i < ww; i++)
                if (!no_ret(&l->palco[0], w.l + i, w.t + j) && !no_ret(&l->palco[1], w.l + i, w.t + j))
                    g_luta_px[(size_t)j * g_luta_dw + i] = 0;
    POINT pos = { w.l, w.t }, zero = { 0, 0 };
    SIZE tam = { ww, wh };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_wluta, NULL, &pos, &tam, g_luta_dc, &zero, 0, &bf, ULW_ALPHA);
    if (nova || !IsWindowVisible(g_wluta)) ShowWindow(g_wluta, SW_SHOWNOACTIVATE);
    SetWindowPos(g_wluta, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    g_luta_ret = w;
}

/* ---------- raios do céu na investida ---------- */

static double agora_ms(void) {
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1000.0 / (double)f.QuadPart;
}

/* acabou a investida (contato ou aborto): janela, DIB, DC e grades somem juntos */
static void soltar_trovao(void) {
    if (g_wtrovao) { DestroyWindow(g_wtrovao); g_wtrovao = NULL; }
    if (g_trovao_dib) {
        SelectObject(g_trovao_dc, g_trovao_orig);
        DeleteObject(g_trovao_dib);
        g_trovao_dib = NULL;
    }
    if (g_trovao_dc) { DeleteDC(g_trovao_dc); g_trovao_dc = NULL; }
    free(g_trovao_grade);
    free(g_trovao_sujo);
    g_trovao_grade = NULL;
    g_trovao_sujo = NULL;
    g_trovao_orig = NULL;
    g_trovao_px = NULL;
    g_trovao_gw = g_trovao_gh = g_trovao_w = g_trovao_h = g_trovao_troca = 0;
}

/* Os raios do céu têm uma janela só deles (layered, clique passa, sem foco, fora da barra, do Alt+Tab e
   da lista de chão), do tamanho da área dos raios (a área de trabalho inteira: uns 16 MB de DIB em dois
   monitores Full HD), logo abaixo do Domm na ordem z. Criada quando a investida começa e destruída no
   contato ou num aborto. Só vai pra tela quando o desenho troca, a cada TROVAO_TROCA_MS mais um tick, e
   só apaga as colunas que tinham raio. */
static void sincronizar_trovao(void) {
    if (!g_ligado || !pet_trovao_visivel(&g_pet)) {
        if (g_wtrovao || g_trovao_dc || g_trovao_grade) soltar_trovao();
        g_trovao_falhou = 0;
        return;
    }
    double agora = agora_ms();
    if (g_trovao_falhou || (g_wtrovao && agora - g_trovao_quando < TROVAO_TROCA_MS)) return;
    const Pet *p = &g_pet;
    Ret a = trovao_area(p);
    int s = g_pet.h / SPR_H, nova = !g_wtrovao;
    if (nova) {
        soltar_trovao(); /* sobra de uma tentativa que falhou no meio */
        int gw, gh, w = a.r - a.l, h = a.b - a.t;
        trovao_grade(p, &gw, &gh);
        BITMAPINFO bi = { 0 };
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        g_trovao_dc = CreateCompatibleDC(NULL);
        g_trovao_dib = g_trovao_dc ? CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&g_trovao_px, NULL, 0) : NULL;
        g_trovao_grade = malloc((size_t)gw * gh);
        g_trovao_sujo = malloc((size_t)gw * sizeof *g_trovao_sujo);
        if (g_trovao_dib) g_trovao_orig = SelectObject(g_trovao_dc, g_trovao_dib);
        if (g_trovao_dib)
            g_wtrovao = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                                        L"pixel-pet-trovao", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
        if (!g_wtrovao || !g_trovao_grade || !g_trovao_sujo || gw <= 0 || gh <= 0) {
            soltar_trovao(); /* sem memória pra janela: a investida segue sem os raios do céu */
            g_trovao_falhou = 1;
            return;
        }
        for (int x = 0; x < gw; x++) { g_trovao_sujo[x][0] = gh; g_trovao_sujo[x][1] = -1; }
        g_trovao_gw = gw;
        g_trovao_gh = gh;
        g_trovao_w = w;
        g_trovao_h = h;
    }
    int gw = g_trovao_gw, gh = g_trovao_gh, w = g_trovao_w, h = g_trovao_h;
    trovao_desenhar(p, g_trovao_troca, g_trovao_grade, gw, gh);
    for (int x = 0; x < gw; x++) { /* apaga o desenho de antes, coluna por coluna */
        int *sj = g_trovao_sujo[x];
        if (sj[1] < sj[0]) continue;
        int x0 = x * s, x1 = x0 + s < w ? x0 + s : w, y1 = (sj[1] + 1) * s < h ? (sj[1] + 1) * s : h;
        for (int y = sj[0] * s; y < y1; y++) memset(g_trovao_px + (size_t)y * w + x0, 0, (size_t)(x1 - x0) * 4);
        sj[0] = gh;
        sj[1] = -1;
    }
    for (int gy = 0; gy < gh; gy++)
        for (int gx = 0; gx < gw; gx++) {
            char c = g_trovao_grade[gy * gw + gx];
            if (c == '.') continue;
            unsigned cc = cor_tor(c);
            int x0 = gx * s, y0 = gy * s, x1 = x0 + s < w ? x0 + s : w, y1 = y0 + s < h ? y0 + s : h;
            for (int y = y0; y < y1; y++)
                for (int x = x0; x < x1; x++) g_trovao_px[(size_t)y * w + x] = cc;
            if (gy < g_trovao_sujo[gx][0]) g_trovao_sujo[gx][0] = gy;
            if (gy > g_trovao_sujo[gx][1]) g_trovao_sujo[gx][1] = gy;
        }
    POINT pos = { a.l, a.t }, zero = { 0, 0 };
    SIZE tam = { w, h };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_wtrovao, NULL, &pos, &tam, g_trovao_dc, &zero, 0, &bf, ULW_ALPHA);
    if (nova) {
        ShowWindow(g_wtrovao, SW_SHOWNOACTIVATE);
        /* logo abaixo do Domm: os raios caem atrás dele e do Tór (a janela da luta vem pro topo a cada quadro) */
        SetWindowPos(g_wtrovao, g_wnd, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    g_trovao_troca++;
    g_trovao_quando = agora;
    g_trovao_ret = a;
}

/* ---------- Chegada em Wakanda: os três atores e o feixe ---------- */

static unsigned cor_ator(int a, char c) {
    const Cor *pal = a == WKA_TOR ? PAL_TOR : a == WKA_ROQUE ? PAL_ROQUE : PAL_GRUT;
    int n = a == WKA_TOR ? NQ(PAL_TOR) : a == WKA_ROQUE ? NQ(PAL_ROQUE) : NQ(PAL_GRUT);
    for (int i = 0; i < n; i++)
        if (pal[i].c == c) return 0xFF000000u | pal[i].rgb;
    return 0;
}

static unsigned cor_feixe(char c) {
    for (int i = 0; i < NQ(PAL_FEIXE); i++)
        if (PAL_FEIXE[i].c == c) return 0xFF000000u | PAL_FEIXE[i].rgb;
    return 0;
}

/* layered, clique passa, sem foco, fora da barra e do Alt+Tab, no topo: o padrão da luta e dos raios do céu */
static HWND janela_cena(const WCHAR *classe) {
    return CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, classe, L"",
                           WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
}

static HBITMAP dib_cena(int w, int h, unsigned **px) {
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    HBITMAP b = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)px, NULL, 0);
    if (!b) *px = NULL;
    return b;
}

static void soltar_atores(void) {
    for (int a = 0; a < N_WKA; a++)
        if (g_wwk[a]) { DestroyWindow(g_wwk[a]); g_wwk[a] = NULL; }
    if (g_wk_dib) {
        SelectObject(g_wk_dc, g_wk_orig);
        DeleteObject(g_wk_dib);
        g_wk_dib = NULL;
    }
    if (g_wk_dc) { DeleteDC(g_wk_dc); g_wk_dc = NULL; }
    g_wk_orig = NULL;
    g_wk_px = NULL;
    g_wk_dw = g_wk_dh = 0;
}

static void soltar_feixe(void) {
    if (g_wfeixe) { DestroyWindow(g_wfeixe); g_wfeixe = NULL; }
    if (g_feixe_dib) {
        SelectObject(g_feixe_dc, g_feixe_orig);
        DeleteObject(g_feixe_dib);
        g_feixe_dib = NULL;
    }
    if (g_feixe_dc) { DeleteDC(g_feixe_dc); g_feixe_dc = NULL; }
    free(g_feixe_grade);
    g_feixe_grade = NULL;
    g_feixe_orig = NULL;
    g_feixe_px = NULL;
    g_feixe_gw = g_feixe_gh = 0;
}

/* acabou a cena (ou abortou): as quatro janelas, as DIBs, os DCs e a grade somem juntos */
static void soltar_wakanda(void) {
    soltar_feixe();
    soltar_atores();
}

/* O feixe: janela da largura do impacto (WK_FEIXE_W pixels do sprite), do topo do monitor onde cai até o
   chão do grupo, parada; existe enquanto o feixe desce, bate e some (na chegada e na saída). Abaixo dos atores. */
static void sincronizar_feixe(void) {
    if (!g_ligado || !pet_feixe_visivel(&g_pet)) {
        if (g_wfeixe || g_feixe_dc || g_feixe_grade) soltar_feixe();
        g_feixe_falhou = 0;
        return;
    }
    if (g_feixe_falhou) return; /* sem memória pra ela: a cena segue sem o feixe */
    const Pet *p = &g_pet;
    int gw, gh, s = g_pet.h / SPR_H;
    Ret r = feixe_janela(p, &gw, &gh);
    int w = gw * s, h = gh * s;
    if (w <= 0 || h <= 0) return;
    if (!g_feixe_dib || gw != g_feixe_gw || gh != g_feixe_gh) {
        soltar_feixe();
        g_feixe_dc = CreateCompatibleDC(NULL);
        g_feixe_dib = g_feixe_dc ? dib_cena(w, h, &g_feixe_px) : NULL;
        g_feixe_grade = malloc((size_t)gw * gh);
        if (g_feixe_dib) g_feixe_orig = SelectObject(g_feixe_dc, g_feixe_dib);
        if (!g_feixe_dib || !g_feixe_grade) {
            soltar_feixe();
            g_feixe_falhou = 1;
            return;
        }
        g_feixe_gw = gw;
        g_feixe_gh = gh;
    }
    int nova = !g_wfeixe;
    if (nova) {
        g_wfeixe = janela_cena(L"pixel-pet-feixe");
        if (!g_wfeixe) return;
    }
    feixe_desenhar(p, FEIXE_REF, IMPACTO_Q, g_feixe_grade, gw, gh);
    for (int gy = 0; gy < gh; gy++)
        for (int gx = 0; gx < gw; gx++) {
            char c = g_feixe_grade[gy * gw + gx];
            unsigned cc = c == '.' ? 0 : cor_feixe(c);
            for (int y = gy * s; y < gy * s + s; y++)
                for (int x = gx * s; x < gx * s + s; x++) g_feixe_px[(size_t)y * w + x] = cc;
        }
    POINT pos = { r.l, r.t }, zero = { 0, 0 };
    SIZE tam = { w, h };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_wfeixe, NULL, &pos, &tam, g_feixe_dc, &zero, 0, &bf, ULW_ALPHA);
    if (nova || !IsWindowVisible(g_wfeixe)) ShowWindow(g_wfeixe, SW_SHOWNOACTIVATE);
    SetWindowPos(g_wfeixe, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    g_feixe_ret = r;
}

/* quadrado de s x s na DIB dos atores, cortado na parte usada (w x h) */
static void wk_bloco(int x, int y, int s, unsigned c, int w, int h) {
    for (int j = y < 0 ? 0 : y; j < y + s && j < h; j++)
        for (int i = x < 0 ? 0 : x; i < x + s && i < w; i++) g_wk_px[(size_t)j * g_wk_dw + i] = c;
}

/* Os três atores: uma janela pequena pra cada (o quadro e a grade dos efeitos em volta), que anda com ele e é
   cortada no palco (o monitor do feixe e, na travessia, o do Domm). Existem dos três aparecerem no impacto até
   sumirem no alto do feixe da saída; o que está fora do palco (ou subiu além do topo) fica escondido. */
static void sincronizar_atores(void) {
    int alguma = 0;
    for (int a = 0; a < N_WKA; a++) alguma |= g_wwk[a] != NULL;
    if (!g_ligado || !pet_wakanda_visivel(&g_pet)) {
        if (alguma || g_wk_dc) soltar_atores();
        return;
    }
    const Pet *p = &g_pet;
    const Wakanda *k = &p->wk;
    int s = g_esc;
    Ret m = k->palco[0];
    for (int i = 1; i < k->npalco; i++) m = uniao(m, k->palco[i]);
    if (!g_wk_dc) g_wk_dc = CreateCompatibleDC(NULL);
    if (!g_wk_dc) return;
    if (!g_wk_dib) {
        g_wk_dib = dib_cena(LUTA_GW * s, LUTA_GH * s, &g_wk_px);
        if (!g_wk_dib) return;
        g_wk_orig = SelectObject(g_wk_dc, g_wk_dib);
        g_wk_dw = LUTA_GW * s;
        g_wk_dh = LUTA_GH * s;
    }
    static char grade[LUTA_GH][LUTA_GW];
    for (int a = 0; a < N_WKA; a++) {
        Ret fr = { 0 };
        int q = 0, esp = 0, vis = wakanda_ator(p, a, &fr, &q, &esp);
        Ret gr = wakanda_grade(p, a), w = gr;
        if (w.l < m.l) w.l = m.l;
        if (w.t < m.t) w.t = m.t;
        if (w.r > m.r) w.r = m.r;
        if (w.b > m.b) w.b = m.b;
        int nova = !g_wwk[a];
        if (nova) {
            g_wwk[a] = janela_cena(L"pixel-pet-wakanda");
            if (!g_wwk[a]) continue;
        }
        if (!vis || w.r <= w.l || w.b <= w.t) { /* fora do palco, ou já subiu */
            ShowWindow(g_wwk[a], SW_HIDE);
            g_wk_ret[a] = (Ret){ 0 };
            continue;
        }
        int ww = w.r - w.l, wh = w.b - w.t;
        for (int j = 0; j < wh; j++) memset(g_wk_px + (size_t)j * g_wk_dw, 0, (size_t)ww * 4);
        const char *const *linhas = a == WKA_TOR ? TORM_Q[q] : a == WKA_ROQUE ? ROQUE_Q[q] : GRUT_Q[q];
        for (int y = 0; y < SPR_H; y++)
            for (int x = 0; x < SPR_W; x++) {
                char c = linhas[y][esp ? SPR_W - 1 - x : x];
                if (c != '.') wk_bloco(fr.l - w.l + x * s, fr.t - w.t + y * s, s, cor_ator(a, c), ww, wh);
            }
        /* os efeitos por cima (raios do machado, vento, o tiro, o galho comprido), espelhados como o ator */
        wakanda_efeitos(p, a, grade, GALHO_TRECHO, GALHO_PONTA);
        for (int y = 0; y < LUTA_GH; y++)
            for (int x = 0; x < LUTA_GW; x++) {
                char c = grade[y][esp ? LUTA_GW - 1 - x : x];
                if (c != '.') wk_bloco(gr.l - w.l + x * s, gr.t - w.t + y * s, s, cor_ator(a, c), ww, wh);
            }
        /* monitores de alturas diferentes: o que cai fora dos dois some */
        if (k->npalco > 1 && (k->palco[0].t != k->palco[1].t || k->palco[0].b != k->palco[1].b))
            for (int j = 0; j < wh; j++)
                for (int i = 0; i < ww; i++)
                    if (!no_ret(&k->palco[0], w.l + i, w.t + j) && !no_ret(&k->palco[1], w.l + i, w.t + j))
                        g_wk_px[(size_t)j * g_wk_dw + i] = 0;
        POINT pos = { w.l, w.t }, zero = { 0, 0 };
        SIZE tam = { ww, wh };
        BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
        UpdateLayeredWindow(g_wwk[a], NULL, &pos, &tam, g_wk_dc, &zero, 0, &bf, ULW_ALPHA);
        if (nova || !IsWindowVisible(g_wwk[a])) ShowWindow(g_wwk[a], SW_SHOWNOACTIVATE);
        SetWindowPos(g_wwk[a], HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        g_wk_ret[a] = w;
    }
}

/* o feixe primeiro, os atores depois: eles ficam na frente dele (sobem dentro do feixe) */
static void sincronizar_wakanda(void) {
    sincronizar_feixe();
    sincronizar_atores();
}

/* ---------- Cena do martelo: o portal, o Tór, o Tanus, o Capitão e o martelo ---------- */

/* o Tanus com a paleta dele, o portal com a dele (sem branco), o resto com a do Tór */
static unsigned cor_martelo(int folha, char c) {
    const Cor *pal = folha == MTF_TANUS ? PAL_TANUS : folha == MTF_PORTAL ? PAL_PORTAL : PAL_TOR;
    int n = folha == MTF_TANUS ? NQ(PAL_TANUS) : folha == MTF_PORTAL ? NQ(PAL_PORTAL) : NQ(PAL_TOR);
    for (int i = 0; i < n; i++)
        if (pal[i].c == c) return 0xFF000000u | pal[i].rgb;
    return 0;
}

/* o quadro q da folha (MTF_*): as linhas, a largura e a altura em pixels do sprite */
static const char *const *mt_linhas(int folha, int q, int *w, int *h) {
    switch (folha) {
    case MTF_TOR: *w = SPR_W; *h = SPR_H; return TOR_Q[q];
    case MTF_TORC: *w = SPR_W; *h = SPR_H; return TORC_Q[q];
    case MTF_TORM: *w = SPR_W; *h = SPR_H; return TORM_Q[q];
    case MTF_TANUS: *w = TANUS_W; *h = TANUS_H; return TANUS_Q[q];
    case MTF_CAP: *w = CAP_W; *h = SPR_H; return CAP_Q[q];
    case MTF_MARTELO: *w = MARTELO_T; *h = MARTELO_T; return MARTELO_Q[q];
    default: *w = PORTAL_W; *h = PORTAL_H; return PORTAL_Q[q];
    }
}

/* acabou a cena (ou abortou): as cinco janelas, a DIB e o DC somem juntos */
static void soltar_martelo(void) {
    for (int a = 0; a < N_MTA; a++)
        if (g_wmt[a]) { DestroyWindow(g_wmt[a]); g_wmt[a] = NULL; }
    if (g_mt_dib) {
        SelectObject(g_mt_dc, g_mt_orig);
        DeleteObject(g_mt_dib);
        g_mt_dib = NULL;
    }
    if (g_mt_dc) { DeleteDC(g_mt_dc); g_mt_dc = NULL; }
    g_mt_orig = NULL;
    g_mt_px = NULL;
    g_mt_dw = g_mt_dh = g_mt_balao = 0;
}

/* o quadro na DIB dos atores (parte usada w x h), espelhado se virado pra esquerda e girado k quartos de volta
   (horário) em volta do meio do quadro, como o luta_pintar_tor */
static void mt_pintar(const char *const *linhas, int fw, int fh, int folha, int x0, int y0, int s, int esp, int k, int w, int h) {
    int cw = (k & 1) ? fh : fw, ch = (k & 1) ? fw : fh;
    x0 += (fw - cw) * s / 2;
    y0 += (fh - ch) * s / 2;
    for (int y = 0; y < ch; y++)
        for (int x = 0; x < cw; x++) {
            int sx = x, sy = y;
            if (k == 1) { sx = y; sy = fh - 1 - x; }
            else if (k == 2) { sx = fw - 1 - x; sy = fh - 1 - y; }
            else if (k == 3) { sx = fw - 1 - y; sy = x; }
            char c = linhas[sy][esp ? fw - 1 - sx : sx];
            if (c != '.') bloco_em(g_mt_px, g_mt_dw, w, h, x0 + x * s, y0 + y * s, s, cor_martelo(folha, c));
        }
}

/* Os cinco atores: uma janela pequena pra cada (o quadro; o Tór sentado também com o balão do "Eu sabia!"), no
   padrão das da Wakanda, criadas juntas no começo da cena e destruídas no fim; andam com o ator e são cortadas
   no palco (o monitor da cena e, na travessia, o do Domm). Fora de quadro na fase (ou já no alto do feixe), a
   janela fica escondida. Por cima do feixe, de baixo pra cima: portal, Tór, Tanus, Capitão e martelo. */
static void sincronizar_martelo(void) {
    int alguma = 0;
    for (int a = 0; a < N_MTA; a++) alguma |= g_wmt[a] != NULL;
    if (!g_ligado || !pet_martelo_visivel(&g_pet)) {
        if (alguma || g_mt_dc) soltar_martelo();
        return;
    }
    const Pet *p = &g_pet;
    const Martelo *k = &p->mt;
    int s = g_esc;
    Ret m = k->palco[0];
    for (int i = 1; i < k->npalco; i++) m = uniao(m, k->palco[i]);
    if (!g_mt_dc) g_mt_dc = CreateCompatibleDC(NULL);
    if (!g_mt_dc) return;
    for (int a = 0; a < N_MTA; a++)
        if (!g_wmt[a]) g_wmt[a] = janela_cena(L"pixel-pet-martelo");
    g_mt_balao = 0;
    for (int a = 0; a < N_MTA; a++) {
        if (!g_wmt[a]) continue;
        MarteloAtor at = { 0 };
        int vis = martelo_ator(p, a, &at), fw, fh;
        Ret w = at.r;
        if (vis && (at.giro & 1)) { /* girado de lado: o desenho fica em pé em volta do mesmo meio */
            int d = (SPR_W - SPR_H) * s / 2;
            w = (Ret){ w.l + d, w.t - d, w.r - d, w.b + d };
        }
        int ax, ay, afasta, fala = vis && a == MTA_TOR && martelo_balao(p, &ax, &ay, &afasta);
        Balao b = { 0 };
        if (fala) {
            HGDIOBJ antiga = SelectObject(g_mt_dc, g_fonte);
            balao_montar(&b, g_mt_dc, MARTELO_FALA_TOR, ax, ay, afasta, &k->alvo);
            SelectObject(g_mt_dc, antiga);
            Ret br = b.r;
            br.b += b.cauda;
            w = uniao(w, br);
        }
        if (w.l < m.l) w.l = m.l;
        if (w.t < m.t) w.t = m.t;
        if (w.r > m.r) w.r = m.r;
        if (w.b > m.b) w.b = m.b;
        if (!vis || w.r <= w.l || w.b <= w.t) { /* fora de quadro nesta fase, ou já subiu */
            if (IsWindowVisible(g_wmt[a])) ShowWindow(g_wmt[a], SW_HIDE);
            g_mt_ret[a] = (Ret){ 0 };
            continue;
        }
        int ww = w.r - w.l, wh = w.b - w.t;
        if (ww > g_mt_dw || wh > g_mt_dh) { /* cresce quando precisa (o balão); só vive enquanto a cena dura */
            int dw = ww > g_mt_dw ? ww : g_mt_dw, dh = wh > g_mt_dh ? wh : g_mt_dh;
            if (g_mt_dib) {
                SelectObject(g_mt_dc, g_mt_orig);
                DeleteObject(g_mt_dib);
                g_mt_dib = NULL;
            }
            g_mt_dib = dib_cena(dw, dh, &g_mt_px);
            if (!g_mt_dib) { g_mt_dw = g_mt_dh = 0; return; }
            HGDIOBJ antigo = SelectObject(g_mt_dc, g_mt_dib);
            if (!g_mt_orig) g_mt_orig = antigo;
            g_mt_dw = dw;
            g_mt_dh = dh;
        }
        for (int j = 0; j < wh; j++) memset(g_mt_px + (size_t)j * g_mt_dw, 0, (size_t)ww * 4);
        const char *const *linhas = mt_linhas(at.folha, at.quadro, &fw, &fh);
        mt_pintar(linhas, fw, fh, at.folha, at.r.l - w.l, at.r.t - w.t, s, at.espelhar, at.giro, ww, wh);
        if (fala) {
            balao_pintar_em(g_mt_dc, g_mt_px, g_mt_dw, ww, wh, &b, w.l, w.t);
            g_mt_balao = 1;
        }
        /* monitores de alturas diferentes: o que cai fora dos dois some */
        if (k->npalco > 1 && (k->palco[0].t != k->palco[1].t || k->palco[0].b != k->palco[1].b))
            for (int j = 0; j < wh; j++)
                for (int i = 0; i < ww; i++)
                    if (!no_ret(&k->palco[0], w.l + i, w.t + j) && !no_ret(&k->palco[1], w.l + i, w.t + j))
                        g_mt_px[(size_t)j * g_mt_dw + i] = 0;
        POINT pos = { w.l, w.t }, zero = { 0, 0 };
        SIZE tam = { ww, wh };
        BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
        UpdateLayeredWindow(g_wmt[a], NULL, &pos, &tam, g_mt_dc, &zero, 0, &bf, ULW_ALPHA);
        if (!IsWindowVisible(g_wmt[a])) ShowWindow(g_wmt[a], SW_SHOWNOACTIVATE);
        SetWindowPos(g_wmt[a], HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        g_mt_ret[a] = w;
    }
}

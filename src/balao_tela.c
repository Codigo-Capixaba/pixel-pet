/* Balão arredondado das skins na tela: fonte, texto e o "pensando". Incluído pelo main.c, no meio dele: usa os static
   de lá e não compila sozinho. A conta e os pixels ficam no balao.c. */

static unsigned *dib_nova(HDC *dc, HBITMAP *dib, HGDIOBJ *orig, int w, int h);
static void dib_soltar(HDC *dc, HBITMAP *dib, HGDIOBJ orig);

#define SUAVE_PALAVRA (DT_WORDBREAK | DT_NOPREFIX)           /* palavra nunca parte no meio */
#define SUAVE_LARGURA (SUAVE_PALAVRA | DT_EDITCONTROL)       /* parte, pra caber na largura */

DO_PET struct {
    HFONT fonte;
    UINT dpi;
    WCHAR arq[MAX_PATH + 72]; /* a fonte da pasta da skin, carregada só pra este processo */
    int troca;                /* sobe a cada troca de skin: o balão aberto se redesenha */
    unsigned *px;             /* o último "pensando", que se repete a cada quadro */
    UINT px_dpi;
    int w, h, m, esc;
    WCHAR txt[128];
} g_suave;

static const BalaoEstilo *balao_estilo(void) {
    const BalaoEstilo *e = g_skin ? &skin_info(g_skin)->balao : NULL;
    return e && e->suave ? e : NULL;
}

/* antes de fechar a skin */
static void suave_soltar(void) {
    if (g_suave.fonte) DeleteObject(g_suave.fonte);
    if (g_suave.arq[0]) RemoveFontResourceExW(g_suave.arq, FR_PRIVATE, 0);
    free(g_suave.px);
    g_suave.fonte = NULL;
    g_suave.px = NULL;
    g_suave.arq[0] = 0;
    g_suave.troca++;
}

static void fechar_skin(void) {
    suave_soltar();
    skin_fechar(g_skin);
    g_skin = NULL;
}

static HFONT suave_fonte(const BalaoEstilo *e, UINT dpi) {
    if (g_suave.fonte && g_suave.dpi == dpi) return g_suave.fonte;
    if (g_suave.fonte) DeleteObject(g_suave.fonte);
    if (e->fonte_arquivo[0] && !g_suave.arq[0]) {
        WCHAR nome[NQ(e->fonte_arquivo)] = L"";
        MultiByteToWideChar(CP_UTF8, 0, e->fonte_arquivo, -1, nome, NQ(nome));
        swprintf(g_suave.arq, NQ(g_suave.arq), L"%ls\\%ls", skin_pasta(g_skin), nome);
        if (!AddFontResourceExW(g_suave.arq, FR_PRIVATE, 0)) g_suave.arq[0] = 0;
    }
    const WCHAR *familia = e->fonte[0] ? e->fonte : L"Segoe UI";
    WCHAR face[LF_FACESIZE] = L"";
    HDC dc = CreateCompatibleDC(NULL);
    for (int t = 0; t < 2; t++) {
        g_suave.fonte = CreateFontW(-MulDiv((int)(e->fonte_pt * 10 + 0.5f), (int)dpi, 720), 0, 0, 0, FW_NORMAL, 0, 0, 0,
                                    DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, familia);
        HGDIOBJ antiga = SelectObject(dc, g_suave.fonte);
        GetTextFaceW(dc, NQ(face), face);
        SelectObject(dc, antiga);
        if (!lstrcmpiW(face, familia) || t) break;
        DeleteObject(g_suave.fonte); /* família que não existe viraria uma qualquer do Windows */
        familia = L"Segoe UI";
    }
    DeleteDC(dc);
    g_suave.dpi = dpi;
    return g_suave.fonte;
}

static RECT suave_medir(const BalaoEstilo *e, UINT dpi, const WCHAR *txt, int larg, UINT f) {
    RECT r = { 0, 0, larg, 0 };
    HDC dc = CreateCompatibleDC(NULL);
    HGDIOBJ antiga = SelectObject(dc, suave_fonte(e, dpi));
    DrawTextW(dc, txt, -1, &r, f | DT_CALCRECT);
    SelectObject(dc, antiga);
    DeleteDC(dc);
    return r;
}

/* branco no preto numa DIB à parte: o verde vira a cobertura do texto */
static void suave_escrever(const BalaoEstilo *e, UINT dpi, unsigned *px, int w, int h, int x, int y, int tw, int th, const WCHAR *txt,
                           UINT f) {
    HDC dc = NULL;
    HBITMAP dib = NULL;
    HGDIOBJ orig = NULL;
    unsigned *t = dib_nova(&dc, &dib, &orig, tw, th);
    unsigned char *cob = malloc((size_t)tw * th);
    if (t && cob) {
        memset(t, 0, (size_t)tw * th * 4);
        HGDIOBJ antiga = SelectObject(dc, suave_fonte(e, dpi));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        RECT r = { 0, 0, tw, th };
        DrawTextW(dc, txt, -1, &r, f);
        GdiFlush();
        SelectObject(dc, antiga);
        for (int i = 0; i < tw * th; i++) cob[i] = (unsigned char)(t[i] >> 8);
        suave_texto(px, w, h, cob, tw, th, x, y, e->texto);
    }
    free(cob);
    if (t) dib_soltar(&dc, &dib, orig);
}

static UINT dpi_do_pet(void) {
    UINT dpi = GetDpiForWindow(g_wnd);
    return dpi ? dpi : 96;
}

/* o "pensando" da skin, sem rabicho, no lugar do balão pixelado; 0 = a skin não tem */
static int desenhar_balao_suave(const WCHAR *txt, int x, int y_base, int centrado) {
    const BalaoEstilo *e = balao_estilo();
    if (!e) return 0;
    UINT dpi = dpi_do_pet();
    if (!g_suave.px || g_suave.px_dpi != dpi || g_suave.esc != g_esc || wcsncmp(g_suave.txt, txt, NQ(g_suave.txt) - 1)) {
        float k = (float)dpi / 96;
        RECT t = suave_medir(e, dpi, txt, g_ml - (int)(24 * k), SUAVE_PALAVRA);
        int w, h, tx, ty;
        BalaoGeo g = suave_geo(e, t.right, t.bottom, g_esc, k, 0, &w, &h, &tx, &ty);
        free(g_suave.px);
        if (t.right < 1 || t.bottom < 1 || !(g_suave.px = malloc((size_t)w * h * 4))) { g_suave.px = NULL; return 0; }
        suave_pintar(g_suave.px, w, h, &g, e);
        suave_escrever(e, dpi, g_suave.px, w, h, tx, ty, t.right, t.bottom, txt, SUAVE_PALAVRA);
        g_suave.w = w;
        g_suave.h = h;
        g_suave.m = (int)g.x0;
        g_suave.esc = g_esc;
        g_suave.px_dpi = dpi;
        lstrcpynW(g_suave.txt, txt, NQ(g_suave.txt));
    }
    int m = g_suave.m, corpo = g_suave.w - 2 * m;
    POINT cabeca = { (LONG)g_pet.x + g_pet.w / 2, (LONG)g_pet.y };
    if (centrado) x = g_ml + g_pet.w / 2 - corpo / 2;
    else if (g_pet.x + g_pet.w + corpo > tela_do_ponto(cabeca).r) x = g_ml - corpo + g_esc * 2;
    x -= m;
    if (x + g_suave.w > g_ww) x = g_ww - g_suave.w;
    if (x < 0) x = 0;
    int y = y_base - g_suave.h + m;
    if (y < 0) y = 0;
    for (int j = 0; j < g_suave.h && y + j < g_wh; j++)
        for (int i = 0; i < g_suave.w && x + i < g_ww; i++) {
            unsigned *d = &g_px[(y + j) * g_ww + x + i];
            *d = hd_misturar(*d, g_suave.px[j * g_suave.w + i]);
        }
    return 1;
}

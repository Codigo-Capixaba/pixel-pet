/* Widgets das câmeras (menu Câmeras): a foto de agora num cartão arrastável e redimensionável. Só o pet principal abre.
   Incluído pelo main.c, no meio dele: usa os static de lá e não compila sozinho. */

#define CAM_ATUALIZA_MS 60000 /* depois de uma falha tenta de novo em 1 min (o ritmo é o da câmera) */
#define CAM_CONFERE_MS  5000  /* ID_CAMERA, só com widget aberto: já é hora de pedir outra foto? */

/* uma DIB de 32 bits de cima pra baixo num DC próprio; NULL = falhou (e nada fica alocado) */
static unsigned *dib_nova(HDC *dc, HBITMAP *dib, HGDIOBJ *orig, int w, int h) {
    unsigned *px = NULL;
    if (!*dc) *dc = CreateCompatibleDC(NULL);
    if (*dib) {
        SelectObject(*dc, *orig);
        DeleteObject(*dib);
        *dib = NULL;
    }
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    *dib = *dc ? CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&px, NULL, 0) : NULL;
    if (!*dib) return NULL;
    *orig = SelectObject(*dc, *dib);
    return px;
}

static void dib_soltar(HDC *dc, HBITMAP *dib, HGDIOBJ orig) {
    if (*dib) { SelectObject(*dc, orig); DeleteObject(*dib); }
    if (*dc) DeleteDC(*dc);
    *dc = NULL;
    *dib = NULL;
}

/* ---------- a última foto ---------- */

/* uma por câmera (CAMERAS); a da Windy chega já reduzida a no máximo CAM_HD_W x CAM_HD_H */
typedef struct {
    HDC dc;
    HBITMAP dib;
    HGDIOBJ orig;
    int w, h;
    long long captura;  /* Last-Modified (UTC); 0 = sem */
    WCHAR hora[8];      /* HH:MM local da captura (ou da chegada) */
    ULONGLONG chegou;   /* GetTickCount64 da última foto boa; 0 = nenhuma ainda */
    ULONGLONG pedido;   /* do último pedido */
    int falhou;         /* o último pedido falhou */
    int pedindo;
} FotoCam;
DO_PET FotoCam g_fotos[N_CAMERAS];

static void cam_pedir(int k) {
    if (g_fotos[k].pedindo) return;
    g_fotos[k].pedido = GetTickCount64();
    if (cam_net_pedir(g_wnd, WM_CAMERA, k)) g_fotos[k].pedindo = 1;
}

/* de quanto em quanto o widget pede: o ritmo da câmera; depois de uma falha, CAM_ATUALIZA_MS */
static ULONGLONG cam_ritmo_ms(int k) {
    return g_fotos[k].falhou ? CAM_ATUALIZA_MS : CAMERAS[k].atualiza_s * 1000ULL;
}

/* mais nova que o ritmo da câmera: não precisa pedir outra */
static int foto_fresca(int k) {
    return g_fotos[k].dib && !g_fotos[k].falhou && GetTickCount64() - g_fotos[k].chegou < CAMERAS[k].atualiza_s * 1000ULL;
}

static void foto_guardar(const CamFoto *f) {
    int k = f->camera;
    if (f->w != g_fotos[k].w || f->h != g_fotos[k].h || !g_fotos[k].dib) {
        unsigned *px = dib_nova(&g_fotos[k].dc, &g_fotos[k].dib, &g_fotos[k].orig, f->w, f->h);
        if (!px) { g_fotos[k].w = g_fotos[k].h = 0; return; }
        g_fotos[k].w = f->w;
        g_fotos[k].h = f->h;
    }
    BITMAP bm;
    GetObjectW(g_fotos[k].dib, sizeof bm, &bm);
    memcpy(bm.bmBits, f->px, (size_t)f->w * f->h * 4);
    g_fotos[k].captura = f->captura_utc;
    g_fotos[k].chegou = GetTickCount64();
    SYSTEMTIME st;
    if (f->captura_utc > 0) {
        ULONGLONG t = (ULONGLONG)f->captura_utc * 10000000ULL + 116444736000000000ULL;
        FILETIME u = { (DWORD)t, (DWORD)(t >> 32) }, l;
        FileTimeToLocalFileTime(&u, &l);
        FileTimeToSystemTime(&l, &st);
    } else GetLocalTime(&st);
    wsprintfW(g_fotos[k].hora, L"%02d:%02d", st.wHour, st.wMinute);
}

/* ---------- o widget ---------- */

/* um por câmera, todos com a classe pixel-pet-camera (cam_proc acha qual pelo HWND) */
typedef struct {
    HWND wnd;
    HDC dc;
    HBITMAP dib;
    HGDIOBJ orig;
    unsigned *px;
    HFONT fonte, fonte_sim; /* fonte_sim: o ícone do tempo */
    CamWidgetGeo g;
    int dpi, x, y, hover;
    int larg;              /* largura lógica da foto (a 96 dpi), [camera] largura= */
    int ativo, arrastando; /* botão apertado no corpo; já passou do limiar de 4 px */
    int lados;             /* redimensionando: os lados presos ao mouse (CAM_LADO_*); 0 = não */
    int larg0, x0, y0;     /* como estava ao apertar na borda */
    Ret area;              /* área útil do monitor do widget, ao apertar na borda */
    POINT inicio, off;
} CamW;
DO_PET CamW g_cams[N_CAMERAS];

static void cam_ret(HDC dc, Ret r, unsigned rgb) {
    RECT q = { r.l, r.t, r.r, r.b };
    HBRUSH p = CreateSolidBrush(RGB(rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255));
    FillRect(dc, &q, p);
    DeleteObject(p);
}

static void cam_texto(HDC dc, const WCHAR *t, Ret r, unsigned rgb, UINT alinha) {
    RECT q = { r.l, r.t, r.r, r.b };
    SetTextColor(dc, RGB(rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255));
    DrawTextW(dc, t, -1, &q, alinha | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
}

/* o ✕ de fechar no retângulo xis */
static void cam_xis(HDC dc, Ret xis, int d, int s1) {
    cam_ret(dc, xis, 0x0D1117);
    HPEN caneta = CreatePen(PS_SOLID, s1 + (d >= 144), RGB(0xF0, 0xF6, 0xFC));
    HGDIOBJ c0 = SelectObject(dc, caneta);
    int m = (xis.r - xis.l) / 4;
    MoveToEx(dc, xis.l + m, xis.t + m, NULL);
    LineTo(dc, xis.r - m, xis.b - m);
    MoveToEx(dc, xis.r - m - 1, xis.t + m, NULL);
    LineTo(dc, xis.l + m - 1, xis.b - m);
    SelectObject(dc, c0);
    DeleteObject(caneta);
}

#define WIDGET_BORDA 0xFF30363Du
/* o GDI deixa o alpha em 0: tudo dentro do retângulo arredondado fica opaco, a borda de s1 px por cima, os cantos
   de fora transparentes */
static void widget_cartao(unsigned *px, int w, int h, int r, int s1, unsigned cor_borda) {
    GdiFlush();
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            unsigned *p = &px[y * w + x];
            float dx = x < r ? r - x - 0.5f : x >= w - r ? x - (w - r) + 0.5f : 0;
            float dy = y < r ? r - y - 0.5f : y >= h - r ? y - (h - r) + 0.5f : 0;
            float q = dx * dx + dy * dy;
            if (q > (float)(r * r)) { *p = 0; continue; }
            int borda = x < s1 || y < s1 || x >= w - s1 || y >= h - s1 || (dx > 0 && dy > 0 && q > (r - 1.0f) * (r - 1.0f));
            *p = borda ? cor_borda : (*p | 0xFF000000u);
        }
}

/* clima_tela.c */
static int clima_rodape_ativo(void);
static unsigned clima_bolinha(void);
static void cam_rodape_clima(HDC dc, HFONT sim, int x, int lim, Ret l);

static void cam_render(int k) {
    CamW *cw = &g_cams[k];
    const FotoCam *fo = &g_fotos[k];
    if (!cw->wnd || !cw->px) return;
    const CamWidgetGeo *g = &cw->g;
    HDC dc = cw->dc;
    int d = cw->dpi, s1 = MulDiv(1, d, 96) < 1 ? 1 : MulDiv(1, d, 96);
    cam_ret(dc, (Ret){ 0, 0, g->w, g->h }, 0x0D1117);
    HGDIOBJ fonte0 = SelectObject(dc, cw->fonte);
    SetBkMode(dc, TRANSPARENT);
    long long agora = cam_agora_utc();
    if (fo->dib) {
        SetStretchBltMode(dc, HALFTONE);
        SetBrushOrgEx(dc, 0, 0, NULL);
        StretchBlt(dc, g->foto.l, g->foto.t, g->foto.r - g->foto.l, g->foto.b - g->foto.t, fo->dc, 0, 0, fo->w, fo->h,
                   SRCCOPY);
    } else {
        cam_ret(dc, g->foto, 0x161B22);
        cam_texto(dc, fo->falhou ? L"sem conex\x00e3o" : L"carregando\x2026", g->foto, 0x8B949E, DT_CENTER);
    }
    /* "● Vitória" à esquerda; a hora (ou o estado) à direita, e nas da Windy o crédito antes dela */
    Ret l = g->linha;
    l.l += MulDiv(2, d, 96);
    l.r -= MulDiv(2, d, 96);
    SIZE bola;
    GetTextExtentPoint32W(dc, L"\x25CF ", 2, &bola);
    cam_texto(dc, L"\x25CF", l, clima_bolinha(), DT_LEFT);
    WCHAR nome[32];
    MultiByteToWideChar(CP_UTF8, 0, CAMERAS[k].curto, -1, nome, NQ(nome));
    cam_texto(dc, nome, (Ret){ l.l + bola.cx, l.t, l.r, l.b }, 0xF0B48F, DT_LEFT);
    const WCHAR *dir = !fo->dib ? L"" : fo->falhou ? L"sem conex\x00e3o"
                       : cam_parada(k, fo->captura, agora) ? L"c\x00e2mera parada" : fo->hora;
    cam_texto(dc, dir, l, 0x8B949E, DT_RIGHT);
    int lim_cr = 0; /* quanto o crédito ocupa, pro tempo parar antes dele */
    if (CAMERAS[k].credito) { /* "Windy.com" logo antes da hora, mais apagado */
        WCHAR cr[32];
        MultiByteToWideChar(CP_UTF8, 0, CAMERAS[k].credito, -1, cr, NQ(cr));
        SIZE h, e;
        GetTextExtentPoint32W(dc, dir, lstrlenW(dir), &h);
        GetTextExtentPoint32W(dc, L" ", 1, &e);
        cam_texto(dc, cr, (Ret){ l.l, l.t, l.r - h.cx - (dir[0] ? 2 * e.cx : 0), l.b }, 0x6E7681, DT_RIGHT);
        SIZE c;
        GetTextExtentPoint32W(dc, cr, lstrlenW(cr), &c);
        lim_cr = c.cx + (dir[0] ? e.cx : 0);
    }
    if (clima_rodape_ativo()) {
        SIZE n, h, e;
        GetTextExtentPoint32W(dc, nome, lstrlenW(nome), &n);
        GetTextExtentPoint32W(dc, dir, lstrlenW(dir), &h);
        GetTextExtentPoint32W(dc, L" ", 1, &e);
        cam_rodape_clima(dc, cw->fonte_sim, l.l + bola.cx + n.cx, l.r - h.cx - (dir[0] ? e.cx : 0) - lim_cr, l);
    }
    if (cw->hover) cam_xis(dc, g->xis, d, s1); /* o ✕ só com o mouse em cima */
    SelectObject(dc, fonte0);
    widget_cartao(cw->px, g->w, g->h, g->raio, s1, WIDGET_BORDA);
    POINT pos = { cw->x, cw->y }, zero = { 0, 0 };
    SIZE tam = { g->w, g->h };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(cw->wnd, NULL, &pos, &tam, cw->dc, &zero, 0, &bf, ULW_ALPHA);
}

/* geometria, DIB e fonte na dpi da janela */
static void cam_medir(int k) {
    CamW *cw = &g_cams[k];
    UINT dpi = GetDpiForWindow(cw->wnd);
    cw->dpi = dpi ? (int)dpi : 96;
    cw->g = cam_widget_geo_cam(k, cw->dpi, cw->larg);
    cw->px = dib_nova(&cw->dc, &cw->dib, &cw->orig, cw->g.w, cw->g.h);
    if (cw->fonte) DeleteObject(cw->fonte);
    cw->fonte = CreateFontW(-MulDiv(9, cw->dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                            CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    if (cw->fonte_sim) DeleteObject(cw->fonte_sim);
    cw->fonte_sim = CreateFontW(-MulDiv(9, cw->dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                                CLEARTYPE_QUALITY, 0, L"Segoe UI Symbol");
}

/* a seção do config.ini da câmera ([camera], [camera_noroeste], ...) */
static void cam_secao(int k, WCHAR *out, int max) {
    MultiByteToWideChar(CP_UTF8, 0, CAMERAS[k].secao, -1, out, max);
}

static void cam_gravar_pos(int k) {
    const CamW *cw = &g_cams[k];
    WCHAR v[16], sec[32];
    cam_secao(k, sec, NQ(sec));
    wsprintfW(v, L"%d", cw->x);
    WritePrivateProfileStringW(sec, L"x", v, g_ini);
    wsprintfW(v, L"%d", cw->y);
    WritePrivateProfileStringW(sec, L"y", v, g_ini);
    wsprintfW(v, L"%d", cw->larg);
    WritePrivateProfileStringW(sec, L"largura", v, g_ini);
}

/* a área útil da tela onde está o centro do widget */
static Ret cam_area(const CamW *cw) {
    return tela_do_ponto((POINT){ cw->x + cw->g.w / 2, cw->y + cw->g.h / 2 });
}

/* o cursor de redimensionar do lado (CAM_W_BORDA | lados); 0 = não é borda */
static HCURSOR cam_cursor(int em) {
    if (!(em & CAM_W_BORDA)) return NULL;
    int h = em & (CAM_LADO_ESQ | CAM_LADO_DIR), v = em & (CAM_LADO_CIMA | CAM_LADO_BAIXO);
    LPCWSTR c = !v ? IDC_SIZEWE : !h ? IDC_SIZENS
              : (h == CAM_LADO_ESQ) == (v == CAM_LADO_CIMA) ? IDC_SIZENWSE : IDC_SIZENESW;
    return LoadCursorW(NULL, c);
}

static void cam_abrir(int k) {
    CamW *cw = &g_cams[k];
    if (cw->wnd) return;
    cw->wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
                              L"pixel-pet-camera", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (!cw->wnd) return;
    /* a posição gravada, se o monitor dela ainda existe; senão ao lado do pet (onde o balão iria) */
    WCHAR vx[16], vy[16], sec[32];
    cam_secao(k, sec, NQ(sec));
    int salva = GetPrivateProfileStringW(sec, L"x", L"", vx, 16, g_ini) &&
                GetPrivateProfileStringW(sec, L"y", L"", vy, 16, g_ini);
    cw->larg = (int)GetPrivateProfileIntW(sec, L"largura", CAMERAS[k].larg_padrao, g_ini);
    CamWidgetGeo g0 = cam_widget_geo_cam(k, GetDpiForWindow(g_wnd), cw->larg);
    int x = salva ? _wtoi(vx) : 0, y = salva ? _wtoi(vy) : 0;
    if (!salva || !cam_pos_valida(&g_telas, x, y, g0.w, g0.h)) {
        Ret corpo = { (int)g_pet.x, (int)g_pet.y - g_alto, (int)g_pet.x + g_pet.w, (int)g_pet.y + g_pet.h };
        POINT c = { (corpo.l + corpo.r) / 2, (corpo.t + corpo.b) / 2 };
        Ret b = posicao_balao(corpo, g0.w, g0.h, 2 * g_esc, tela_do_ponto(c));
        x = b.l;
        y = b.t;
        for (int i = 0; i < N_CAMERAS; i++) /* em cascata: um não nasce escondido atrás do outro */
            if (i != k && g_cams[i].wnd) { x -= 40; y -= 40; }
    }
    SetWindowPos(cw->wnd, NULL, x, y, 1, 1, SWP_NOZORDER | SWP_NOACTIVATE); /* a dpi é a do monitor de lá */
    UINT dpi = GetDpiForWindow(cw->wnd);
    int sx, sy; /* a largura gravada nos limites (os da câmera, a área útil de lá) */
    cw->larg = cam_widget_redim_cam(k, dpi ? (int)dpi : 96, cw->larg, x, y, 0, 0, 0, tela_do_ponto((POINT){ x + g0.w / 2, y + g0.h / 2 }), &sx, &sy);
    cam_medir(k);
    cam_prender(&g_telas, &x, &y, cw->g.w, cw->g.h);
    cw->x = x;
    cw->y = y;
    cw->hover = cw->ativo = cw->arrastando = cw->lados = 0;
    cam_render(k);
    ShowWindow(cw->wnd, SW_SHOWNOACTIVATE);
    if (!foto_fresca(k)) cam_pedir(k);
    SetTimer(g_wnd, ID_CAMERA, CAM_CONFERE_MS, NULL);
}

static void cam_fechar(int k) {
    CamW *cw = &g_cams[k];
    if (!cw->wnd) return;
    if (GetCapture() == cw->wnd) ReleaseCapture();
    DestroyWindow(cw->wnd);
    dib_soltar(&cw->dc, &cw->dib, cw->orig);
    if (cw->fonte) DeleteObject(cw->fonte);
    if (cw->fonte_sim) DeleteObject(cw->fonte_sim);
    memset(cw, 0, sizeof *cw);
    for (int i = 0; i < N_CAMERAS; i++)
        if (g_cams[i].wnd) return;
    KillTimer(g_wnd, ID_CAMERA);
}

static void cam_fechar_todas(void) {
    for (int k = 0; k < N_CAMERAS; k++) cam_fechar(k);
}

static void casa_foto(int k); /* casa_tela.c */

/* WM_CAMERA: a foto chegou da thread (o widget pode já ter fechado) */
static void cam_chegou(int ok, CamFoto *f) {
    int k = f->camera;
    g_fotos[k].pedindo = 0;
    g_fotos[k].falhou = !(ok && f->px);
    if (!g_fotos[k].falhou) foto_guardar(f);
    cam_foto_liberar(f);
    free(f);
    cam_render(k);
    casa_foto(k);
}

static void tick_cameras(void) {
    LASTINPUTINFO li = { sizeof li, 0 };
    if (GetLastInputInfo(&li) && GetTickCount() - li.dwTime >= OCIOSO_MS) return; /* ninguém olhando: não baixa */
    for (int k = 0; k < N_CAMERAS; k++)
        if (g_cams[k].wnd && GetTickCount64() - g_fotos[k].pedido >= cam_ritmo_ms(k)) cam_pedir(k);
}

/* monitor ou resolução mudou: nenhum widget fica fora das telas */
static void cam_telas_mudaram(void) {
    for (int k = 0; k < N_CAMERAS; k++) {
        CamW *cw = &g_cams[k];
        if (!cw->wnd) continue;
        cam_prender(&g_telas, &cw->x, &cw->y, cw->g.w, cw->g.h);
        cam_render(k);
    }
}

static LRESULT CALLBACK cam_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    int k = 0;
    while (k < N_CAMERAS && g_cams[k].wnd != h) k++;
    if (k == N_CAMERAS) return DefWindowProcW(h, m, w, l); /* ainda criando: nada nosso */
    CamW *cw = &g_cams[k];
    switch (m) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_MOUSEMOVE: {
        if (!cw->hover) {
            cw->hover = 1;
            TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 };
            TrackMouseEvent(&t);
            cam_render(k);
        }
        if (!cw->ativo) return 0;
        POINT c;
        GetCursorPos(&c);
        if (cw->lados) { /* redimensionando: 16:9, nos limites, ao vivo */
            int nx, ny, n = cam_widget_redim_cam(k, cw->dpi, cw->larg0, cw->x0, cw->y0, cw->lados, c.x - cw->inicio.x,
                                                 c.y - cw->inicio.y, cw->area, &nx, &ny);
            if (n == cw->larg && nx == cw->x && ny == cw->y) return 0;
            if (n != cw->larg) {
                cw->larg = n;
                cam_medir(k);
            }
            cw->x = nx;
            cw->y = ny;
            cam_render(k);
            return 0;
        }
        if (!cw->arrastando && (abs(c.x - cw->inicio.x) > 4 || abs(c.y - cw->inicio.y) > 4)) cw->arrastando = 1;
        if (cw->arrastando) {
            cw->x = c.x - cw->off.x;
            cw->y = c.y - cw->off.y;
            cam_render(k);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        cw->hover = 0;
        cam_render(k);
        return 0;
    case WM_LBUTTONDOWN: {
        int em = cam_widget_em(&cw->g, (short)LOWORD(l), (short)HIWORD(l), cw->hover);
        if (em == CAM_W_FECHAR) {
            cam_fechar(k);
            return 0;
        }
        SetCapture(h);
        GetCursorPos(&cw->inicio);
        cw->off.x = cw->inicio.x - cw->x;
        cw->off.y = cw->inicio.y - cw->y;
        cw->ativo = 1;
        cw->arrastando = 0;
        cw->lados = em & CAM_W_BORDA ? em & ~CAM_W_BORDA : 0; /* na borda: redimensiona */
        cw->larg0 = cw->larg;
        cw->x0 = cw->x;
        cw->y0 = cw->y;
        if (cw->lados) cw->area = cam_area(cw);
        return 0;
    }
    case WM_SETCURSOR: /* a seta de redimensionar na faixa da borda (com o botão apertado o cursor fica o que era) */
        if (LOWORD(l) == HTCLIENT) {
            POINT c;
            GetCursorPos(&c);
            HCURSOR cur = cam_cursor(cam_widget_em(&cw->g, c.x - cw->x, c.y - cw->y, cw->hover));
            if (cur) {
                SetCursor(cur);
                return TRUE;
            }
        }
        break;
    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
        if (!cw->ativo) return 0;
        cw->ativo = 0;
        if (m == WM_LBUTTONUP) ReleaseCapture();
        if (cw->lados) { /* soltou a borda: inteiro na tela, e lembra tamanho e posição */
            cw->lados = 0;
            atualizar_telas();
            cam_prender(&g_telas, &cw->x, &cw->y, cw->g.w, cw->g.h);
            cam_gravar_pos(k);
        } else if (cw->arrastando) { /* soltou: na dpi de onde ficou, inteiro na tela, e lembra a posição */
            cw->arrastando = 0;
            if ((int)GetDpiForWindow(h) != cw->dpi) cam_medir(k);
            atualizar_telas();
            cam_prender(&g_telas, &cw->x, &cw->y, cw->g.w, cw->g.h);
            cam_gravar_pos(k);
        }
        cam_render(k);
        return 0;
    case WM_DPICHANGED:
        if (cw->wnd) {
            cam_medir(k);
            if (!cw->arrastando) cam_prender(&g_telas, &cw->x, &cw->y, cw->g.w, cw->g.h);
            cam_render(k);
        }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

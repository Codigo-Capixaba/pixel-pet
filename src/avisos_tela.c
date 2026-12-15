/* Balão de avisos e quem põe avisos nele. Incluído pelo main.c, no meio dele: usa os static de lá (e do
   camera_tela.c) e não compila sozinho. Só o pet principal avisa. A fila e os textos ficam no avisos.c. */

#define AVISOS_TICK_MS 2000
#define BALAO_LARG 260
enum { AO_FIM, AO_PAUSA, AO_RECADOS, AO_CHUVA, AO_AR, AO_LEMBRETES, AO_VERSICULOS, AO_REUNIOES, AO_EMAILS, N_AO };
static const struct { const WCHAR *chave, *rotulo; } AVISOS_OPC[N_AO] = {
    { L"fim", L"Sess\x00e3o do Claude terminou" },
    { L"pausa", L"Pausa a cada 1h30 de uso" },
    { L"recados", L"Recados de outros programas" },
    { L"chuva", L"Vai chover (pede chave do Google)" },
    { L"ar", L"O ar piorou (pede chave do Google)" },
    { L"lembretes", L"Meus lembretes" },
    { L"versiculos", L"Vers\x00ed" L"culos do dia" },
    { L"reunioes", L"Reuni\x00f5" L"es do Outlook" },
    { L"emails", L"E-mails novos do Outlook" },
};
DO_PET int g_ao[N_AO]; /* [avisos] no config.ini; tudo desligado de fábrica */

static Fila g_fila; /* só o principal usa; grande demais pra cada thread ter a sua */
static void dica_da_bandeja(void);
static void ag_abrir_resposta(int k);
static int agente_ligado(void);
static void agente_sem_email(void);
DO_PET struct {
    HWND wnd; /* NULL = sem balão */
    HDC dc;
    HBITMAP dib;
    HGDIOBJ orig;
    int w, h, x, y;
    int suave, esc, esq, troca; /* o balão da skin: escala, lado do rabicho e a skin de quando foi desenhado */
    long long fecha;
    Aviso a;
} g_balao;

/* segundos do calendário local: o relógio dos avisos */
static long long relogio(void) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    return dias_civis(t.wYear, t.wMonth, t.wDay) * 86400 + t.wHour * 3600 + t.wMinute * 60 + t.wSecond;
}

static Rotina rotina_agora(void) {
    int min = (int)(relogio() % 86400 / 60);
    return rotina_do_horario(min / 60, min % 60);
}

static int outlook_em_reuniao(void);

static CtxAviso avisos_contexto(void) {
    LASTINPUTINFO li = { sizeof li, 0 };
    GetLastInputInfo(&li);
    QUERY_USER_NOTIFICATION_STATE q = QUNS_ACCEPTS_NOTIFICATIONS;
    SHQueryUserNotificationState(&q);
    return (CtxAviso){ .rot = rotina_agora(),
                       .ocupado = g_mouse.ativo || g_pet.escada.ativa || pet_lutando_a_mao(&g_pet)
                                  || (g_pet.est != E_ARREMESSO && pet_no_ar(&g_pet)) || g_pet.est == E_ESCALANDO,
                       .reuniao = em_chamada() || outlook_em_reuniao(),
                       .presente = GetTickCount() - li.dwTime < PRESENTE_S * 1000u,
                       .tela_cheia = q == QUNS_BUSY || q == QUNS_RUNNING_D3D_FULL_SCREEN || q == QUNS_PRESENTATION_MODE };
}

/* ---------- o balão ---------- */

static Ret balao_lugar(int *esquerda) {
    Ret corpo = { (int)g_pet.x, (int)g_pet.y - g_alto, (int)g_pet.x + g_pet.w, (int)g_pet.y + g_pet.h };
    POINT c = { (corpo.l + corpo.r) / 2, (corpo.t + corpo.b) / 2 };
    Ret tela = tela_do_ponto(c);
    *esquerda = 0;
    if (!g_balao.suave || !g_skin) return posicao_balao(corpo, g_balao.w, g_balao.h, 2 * g_esc, tela);
    const Skin *k = skin_info(g_skin);
    const SkinPapel *p = &k->p[SK_PARADO];
    corpo.t += skin_desce(g_skin);
    corpo.b += skin_desce(g_skin);
    if (k->fala[0] >= 0) {
        int alt = skin_alt_px();
        return balao_na_boca(corpo, MulDiv(2 * k->fala[0] - p->largura, alt, 2 * k->altura_px),
                             MulDiv(k->fala[1] - p->chao - 1, alt, k->altura_px), g_balao.w, g_balao.h, g_esc, tela, esquerda);
    }
    Ret r = posicao_balao(corpo, g_balao.w, g_balao.h, -2 * g_esc, tela);
    *esquerda = r.l < corpo.l;
    return r;
}

static int balao_pintar_aviso(void);

/* no fim de cada render: o balão anda junto com o pet */
static void balao_seguir(void) {
    if (!g_balao.wnd) return;
    int esq;
    Ret r = balao_lugar(&esq);
    if (g_balao.troca != g_suave.troca || (g_balao.suave && (g_balao.esc != g_esc || g_balao.esq != esq))) {
        balao_pintar_aviso();
        return;
    }
    if (r.l == g_balao.x && r.t == g_balao.y) return;
    g_balao.x = r.l;
    g_balao.y = r.t;
    SetWindowPos(g_balao.wnd, NULL, r.l, r.t, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static unsigned *balao_cartao(WCHAR *txt, int dpi) {
    int pad = MulDiv(10, dpi, 96);
    HFONT fonte = CreateFontW(-MulDiv(10, dpi, 72), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0,
                              L"Segoe UI");
    UINT f = DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX;
    RECT r = { 0, 0, MulDiv(BALAO_LARG, dpi, 96), 0 };
    HDC mede = CreateCompatibleDC(NULL);
    HGDIOBJ f0 = SelectObject(mede, fonte);
    DrawTextW(mede, txt, -1, &r, f | DT_CALCRECT);
    SelectObject(mede, f0);
    DeleteDC(mede);
    int w = r.right + 2 * pad, h = r.bottom + 2 * pad;
    unsigned *px = dib_nova(&g_balao.dc, &g_balao.dib, &g_balao.orig, w, h);
    if (!px) { DeleteObject(fonte); return NULL; }
    f0 = SelectObject(g_balao.dc, fonte);
    cam_ret(g_balao.dc, (Ret){ 0, 0, w, h }, 0xFFFFFF);
    SetBkMode(g_balao.dc, TRANSPARENT);
    SetTextColor(g_balao.dc, RGB(0x2B, 0x1D, 0x17));
    OffsetRect(&r, pad, pad);
    DrawTextW(g_balao.dc, txt, -1, &r, f);
    SelectObject(g_balao.dc, f0);
    DeleteObject(fonte);
    widget_cartao(px, w, h, MulDiv(8, dpi, 96), MulDiv(2, dpi, 96), cor('D'));
    g_balao.w = w;
    g_balao.h = h;
    return px;
}

/* o balão da skin; o lado do rabicho depende de onde ele cabe, então o lugar sai antes do desenho */
static unsigned *balao_da_skin(const BalaoEstilo *e, const WCHAR *txt, int dpi) {
    float k = (float)dpi / 96;
    RECT t = suave_medir(e, (UINT)dpi, txt, MulDiv(BALAO_LARG, dpi, 96), SUAVE_LARGURA);
    if (t.right < (int)(40 * k)) t.right = (int)(40 * k); /* o rabicho cabe embaixo */
    if (t.bottom < 1) return NULL;
    int w, h, tx, ty;
    BalaoGeo g = suave_geo(e, t.right, t.bottom, g_esc, k, 1, &w, &h, &tx, &ty);
    unsigned *px = dib_nova(&g_balao.dc, &g_balao.dib, &g_balao.orig, w, h);
    if (!px) return NULL;
    g_balao.w = w;
    g_balao.h = h;
    g_balao.suave = 1;
    balao_lugar(&g_balao.esq);
    g.espelha = g_balao.esq;
    suave_pintar(px, w, h, &g, e);
    suave_escrever(e, (UINT)dpi, px, w, h, tx, ty, t.right, t.bottom, txt, SUAVE_LARGURA);
    return px;
}

/* desenha o aviso de g_balao.a e põe na tela; 0 = não deu */
static int balao_pintar_aviso(void) {
    WCHAR txt[AVISO_TXT];
    if (MultiByteToWideChar(CP_UTF8, 0, g_balao.a.texto, -1, txt, NQ(txt)) <= 0) return 0;
    const BalaoEstilo *e = balao_estilo();
    int dpi = (int)dpi_do_pet(), esq;
    g_balao.suave = 0;
    g_balao.esc = g_esc;
    g_balao.troca = g_suave.troca;
    if (!(e && balao_da_skin(e, txt, dpi)) && !balao_cartao(txt, dpi)) return 0;
    if (!g_balao.wnd)
        g_balao.wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, L"pixel-pet-aviso",
                                      L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (!g_balao.wnd) return 0;
    Ret l = balao_lugar(&esq);
    g_balao.x = l.l;
    g_balao.y = l.t;
    POINT pos = { l.l, l.t }, zero = { 0, 0 };
    SIZE tam = { g_balao.w, g_balao.h };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_balao.wnd, NULL, &pos, &tam, g_balao.dc, &zero, 0, &bf, ULW_ALPHA);
    ShowWindow(g_balao.wnd, SW_SHOWNOACTIVATE);
    return 1;
}

static void balao_abrir(const Aviso *a) {
    g_balao.a = *a;
    g_balao.fecha = aviso_fecha(a, relogio());
    balao_pintar_aviso();
}

static void balao_fechar(void) {
    if (!g_balao.wnd) return;
    DestroyWindow(g_balao.wnd);
    g_balao.wnd = NULL;
    dib_soltar(&g_balao.dc, &g_balao.dib, g_balao.orig);
}

static void lembretes_mostrou(void);
static void versiculos_mostrou(int i);

static void avisos_mostrou(const Aviso *a) {
    if (a->tipo == AV_LEMBRETE) lembretes_mostrou();
    if (a->tipo == AV_VERSICULO) versiculos_mostrou(a->n);
}

/* o que estava no balão e ainda vale volta pra fila */
static void avisos_mostrar(const Aviso *a) {
    if (g_balao.wnd && (!g_balao.a.expira || g_balao.a.expira > relogio())) fila_por(&g_fila, &g_balao.a);
    balao_abrir(a);
    avisos_mostrou(a);
}

/* desligado: o que espera na fila aparece na dica do ícone, e o urgente também como notificação do Windows */
static void avisos_guardados(void) {
    static unsigned vistos[FILA_MAX];
    static int nv, tinha;
    int novo = -1;
    for (int i = 0; i < g_fila.n && novo < 0; i++) {
        const Aviso *a = &g_fila.a[i];
        if (a->tipo > AV_LEMBRETE || a->tipo == AV_RESPOSTA) continue; /* a resposta pode ter trecho de arquivo: só conta */
        unsigned h = hash_texto(a->texto, lstrlenA(a->texto)) ^ (unsigned)a->ref;
        int ja = 0;
        for (int k = 0; k < FILA_MAX; k++) ja |= vistos[k] == h;
        if (ja) continue;
        vistos[nv++ % FILA_MAX] = h;
        novo = i;
    }
    if (novo < 0 && tinha == g_fila.n) return;
    tinha = g_fila.n;
    dica_da_bandeja();
    if (novo >= 0) {
        static WCHAR txt[AVISO_TXT];
        MultiByteToWideChar(CP_UTF8, 0, g_fila.a[novo].texto, -1, txt, NQ(txt));
        lstrcpynW(g_nid.szInfo, txt, NQ(g_nid.szInfo));
        lstrcpyW(g_nid.szInfoTitle, L"Pixel Pet");
        g_nid.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND | NIIF_RESPECT_QUIET_TIME;
        g_nid.uFlags |= NIF_INFO;
    }
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
    g_nid.uFlags &= ~(UINT)NIF_INFO; /* senão a próxima troca de ícone repete a notificação */
}

/* o próximo aviso que pode aparecer; reunião começando tira do balão um menos importante, que volta pra fila */
static void avisos_despachar(void) {
    if (g_extra) return;
    long long agora = relogio();
    fila_expirar(&g_fila, agora);
    if (!g_ligado) { avisos_guardados(); return; }
    CtxAviso c = avisos_contexto();
    int i = fila_proximo(&g_fila, &c);
    if (i < 0 || (g_balao.wnd && !aviso_preempta(g_fila.a[i].tipo, g_balao.a.tipo))) return;
    Aviso novo;
    fila_tirar(&g_fila, i, &novo);
    avisos_mostrar(&novo);
    if (pet_avisar(&g_pet, novo.tipo == AV_FIM)) {
        g_troca = 0;
        if (novo.tipo == AV_PAUSA) trocar_aceno(HD_ESPREGUICAR, 34);
        else if (novo.tipo != AV_FIM) trocar_aceno(HD_CARTA, 34);
        render(); ligar_rapido(); }
}

static LRESULT CALLBACK balao_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (m == WM_LBUTTONUP) {
        int abre = g_balao.a.tipo == AV_RESPOSTA ? (int)g_balao.a.ref : 0;
        balao_fechar();
        if (abre) ag_abrir_resposta(abre);
        avisos_despachar();
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

/* ---------- quem avisa ---------- */

/* arquivo inteiro com \0 no fim; -1 = não existe, em uso ou não cabe */
static int ler_pequeno(const WCHAR *arq, char *buf, int max) {
    HANDLE f = CreateFileW(arq, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return -1;
    LARGE_INTEGER tam;
    DWORD lidos = 0;
    int ok = GetFileSizeEx(f, &tam) && tam.QuadPart < max && ReadFile(f, buf, (DWORD)tam.QuadPart, &lidos, NULL);
    CloseHandle(f);
    if (!ok) return -1;
    buf[lidos] = 0;
    return (int)lidos;
}

/* a sessão do Claude que passou de "busy" pra "idle" depois de FIM_MIN_S terminou um turno; outros estados (comando
   rodando, esperando permissão) não contam como fim */
static void avaliar_fins(long long agora) {
    static struct { DWORD pid; long long desde; int vista; } s[32];
    static int n;
    WCHAR padrao[MAX_PATH], arq[MAX_PATH];
    WIN32_FIND_DATAW fd;
    char json[8192], estado[16];
    if (!g_ao[AO_FIM] || !g_dir_sessoes[0]) { n = 0; return; }
    wsprintfW(padrao, L"%s\\*.json", g_dir_sessoes);
    HANDLE h = FindFirstFileW(padrao, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    for (int i = 0; i < n; i++) s[i].vista = 0;
    do {
        SessaoClaude sc;
        wsprintfW(arq, L"%s\\%s", g_dir_sessoes, fd.cFileName);
        if (ler_pequeno(arq, json, sizeof json) < 0 || ag_sessao_do_pet(json, g_dir_agente8) || !sessao_claude_ler(json, &sc) || json_texto(json, "status", estado, sizeof estado) < 0)
            continue;
        int i = 0;
        while (i < n && s[i].pid != sc.pid) i++;
        if (i == n) {
            if (!sc.ocupado || n == NQ(s) || !processo_e_o_mesmo(sc.pid, sc.inicio)) continue;
            s[n].pid = sc.pid;
            s[n++].desde = agora;
        }
        s[i].vista = 1;
        if (strcmp(estado, "idle")) continue;
        s[i].vista = 0;
        if (agora - s[i].desde < FIM_MIN_S) continue;
        Aviso a = { .tipo = AV_FIM, .n = 1, .expira = agora + 4 * 3600 };
        json_texto(json, "name", a.nomes[0], AVISO_NOME);
        texto_terminou((const char (*)[AVISO_NOME])a.nomes, 1, a.texto, AVISO_TXT);
        fila_por(&g_fila, &a);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    int k = 0;
    for (int i = 0; i < n; i++)
        if (s[i].vista) s[k++] = s[i];
    n = k;
}

static void avaliar_pausa(Rotina r) {
    static Pausa p;
    if (!g_ao[AO_PAUSA]) { p.iniciado = 0; return; }
    LASTINPUTINFO li = { sizeof li, 0 };
    GetLastInputInfo(&li);
    if (!pausa_tick(&p, GetTickCount64() / 1000, (GetTickCount() - li.dwTime) / 1000, r)) return;
    Aviso a = { .tipo = AV_PAUSA, .expira = relogio() + 600, .texto = PAUSA_TEXTO };
    fila_por(&g_fila, &a);
}

/* recados\*.txt: entra na fila e o arquivo sai de lá; em uso (ainda gravando), fica pra próxima volta */
static void avaliar_recados(long long agora) {
    WCHAR padrao[MAX_PATH], arq[MAX_PATH];
    WIN32_FIND_DATAW fd;
    char txt[8192];
    if (!g_ao[AO_RECADOS]) return;
    wsprintfW(padrao, L"%s\\recados\\*.txt", g_dir_cfg);
    HANDLE h = FindFirstFileW(padrao, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        if (g_fila.n == FILA_MAX) break;
        wsprintfW(arq, L"%s\\recados\\%s", g_dir_cfg, fd.cFileName);
        Aviso a = { .tipo = AV_RECADO, .expira = agora + 24 * 3600 };
        int grande = fd.nFileSizeHigh || fd.nFileSizeLow >= sizeof txt;
        if (!grande && ler_pequeno(arq, txt, sizeof txt) < 0) continue;
        if (grande || ler_recado(txt, a.texto, AVISO_TXT) < 0) lstrcpyA(a.texto, "Recado que n\xc3\xa3o consegui ler");
        if (DeleteFileW(arq)) fila_por(&g_fila, &a);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

/* ---------- liga, desliga e tick ---------- */

static void avisos_configurar(void) {
    int algum = agente_ligado();
    for (int i = 0; i < N_AO; i++) algum |= g_ao[i];
    if (algum && !g_extra) SetTimer(g_wnd, ID_AVISOS, AVISOS_TICK_MS, NULL);
    else KillTimer(g_wnd, ID_AVISOS);
}

static void avisos_ler_config(void) {
    for (int i = 0; i < N_AO; i++) g_ao[i] = GetPrivateProfileIntW(L"avisos", AVISOS_OPC[i].chave, 0, g_ini) != 0;
}

/* desligar: o que estava no balão e ainda vale espera na fila */
static void balao_guardar(void) {
    if (!g_balao.wnd) return;
    fila_por(&g_fila, &g_balao.a);
    balao_fechar();
}

static void clima_configurar(void);
static void lembretes_preparar(void);
static void avaliar_lembretes(long long agora);
static void avaliar_versiculos(long long agora);
static void avaliar_outlook(long long agora);

static void avisos_alternar(int i) {
    g_ao[i] = !g_ao[i];
    WritePrivateProfileStringW(L"avisos", AVISOS_OPC[i].chave, g_ao[i] ? L"1" : L"0", g_ini);
    if (i == AO_RECADOS && g_ao[i]) {
        WCHAR dir[MAX_PATH];
        wsprintfW(dir, L"%s\\recados", g_dir_cfg);
        CreateDirectoryW(dir, NULL);
    }
    if (i == AO_LEMBRETES && g_ao[i]) lembretes_preparar();
    if (i == AO_EMAILS && !g_ao[i]) agente_sem_email();
    avisos_configurar();
    if (i == AO_CHUVA || i == AO_AR) clima_configurar();
}

static void tick_avisos(void) {
    long long agora = relogio();
    if (g_balao.wnd && g_balao.fecha && agora >= g_balao.fecha) balao_fechar();
    avaliar_fins(agora);
    avaliar_pausa(rotina_agora());
    avaliar_recados(agora);
    avaliar_lembretes(agora);
    avaliar_versiculos(agora);
    avaliar_outlook(agora);
    avisos_despachar();
}

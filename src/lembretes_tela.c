/* Aviso dos lembretes do usuário (lembretes.md). Incluído pelo main.c depois do avisos_tela.c: usa os static de lá e
   não compila sozinho. O arquivo é do usuário: o pet cria um vazio e nunca mais escreve nele. */

#define LEMB_VEZ 16 /* quantos cabem num aviso; o resto vem no seguinte */
static struct { int minuto, n; unsigned chave[LEMB_VEZ]; } g_lemb = { .minuto = -1 };

static void arq_dados(WCHAR *out, const WCHAR *nome) { wsprintfW(out, L"%s\\%s", g_dir_cfg, nome); }

/* cria o arquivo do usuário com as instruções, se ainda não existe */
static void arq_criar(const WCHAR *arq, const char *txt) {
    HANDLE f = CreateFileW(arq, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD n;
    WriteFile(f, txt, (DWORD)lstrlenA(txt), &n, NULL);
    CloseHandle(f);
}

static void arq_editar(const WCHAR *arq) {
    WCHAR p[MAX_PATH + 2];
    wsprintfW(p, L"\"%s\"", arq);
    ShellExecuteW(NULL, L"open", L"notepad.exe", p, NULL, SW_SHOWNORMAL);
}

static void lembretes_preparar(void) {
    WCHAR arq[MAX_PATH];
    arq_dados(arq, L"lembretes.md");
    arq_criar(arq, "# Lembretes\r\n\r\nUm por linha; o pet avisa na hora. S\xc3\xb3 com a data, avisa de manh\xc3\xa3. "
                   "Troque [ ] por [x] no que j\xc3\xa1 foi feito.\r\nExemplo: - [ ] 2026-12-31 10:00 \xe2\x80\x94 "
                   "ligar pro dentista\r\n\r\n");
    g_lemb.minuto = -1;
}

static void lembretes_editar(void) {
    WCHAR arq[MAX_PATH];
    lembretes_preparar();
    arq_dados(arq, L"lembretes.md");
    arq_editar(arq);
}

/* "Lembretes de hoje": os pendentes de hoje e os atrasados; clicar abre o arquivo */
static void lembretes_menu(HMENU m) {
    static char txt[LMD_ARQ_MAX];
    static LembreteMd l[LMD_MAX];
    WCHAR arq[MAX_PATH];
    long long hoje = relogio() / 86400;
    int idx[LEMB_VEZ], q = 0;
    HMENU sub = CreatePopupMenu();
    arq_dados(arq, L"lembretes.md");
    if (ler_pequeno(arq, txt, sizeof txt) >= 0) q = lmd_devidos(l, lmd_ler(txt, l, LMD_MAX), hoje, 1439, NULL, 0, idx, LEMB_VEZ);
    for (int i = 0; i < q && i < LEMB_VEZ; i++) {
        const LembreteMd *e = &l[idx[i]];
        char tit[LEMBRETE_TITULO * 4 + 4], rot[sizeof tit + 24];
        WCHAR w[LEMBRETE_TITULO * 2 + 32];
        truncar_cp(e->texto, LEMBRETE_TITULO, tit, sizeof tit);
        if (e->dia < hoje) wsprintfA(rot, "Atrasado: %s", tit);
        else if (e->hora < 0) wsprintfA(rot, "Hoje: %s", tit);
        else wsprintfA(rot, "%02d:%02d: %s", e->hora / 60, e->hora % 60, tit);
        MultiByteToWideChar(CP_UTF8, 0, rot, -1, w, NQ(w));
        for (WCHAR *k = w; *k; k++) if (*k == L'&') *k = L'+'; /* & viraria atalho */
        AppendMenuW(sub, MF_STRING, IDM_LEMBRETES_EDITAR, w);
    }
    if (q <= 0) AppendMenuW(sub, MF_STRING | MF_GRAYED, 0, L"Nada pra hoje");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)sub, L"Lembretes de hoje");
}

static void avaliar_lembretes(long long agora) {
    static char txt[LMD_ARQ_MAX];
    static LembreteMd l[LMD_MAX];
    static unsigned av[LMD_MAX];
    static WCHAR sec[16384];
    WCHAR arq[MAX_PATH], k[16];
    if (!g_ao[AO_LEMBRETES] || agora / 60 % 1440 == g_lemb.minuto) return;
    for (int i = 0; i < g_fila.n; i++)
        if (g_fila.a[i].tipo == AV_LEMBRETE) return; /* um por vez: as chaves guardadas são dele */
    g_lemb.minuto = (int)(agora / 60 % 1440);
    arq_dados(arq, L"lembretes.md");
    if (ler_pequeno(arq, txt, sizeof txt) < 0) return;
    int n = lmd_ler(txt, l, LMD_MAX), na = 0, idx[LEMB_VEZ];
    arq_dados(arq, L"lembretes.ini");
    GetPrivateProfileSectionW(L"avisados", sec, NQ(sec), arq);
    for (WCHAR *p = sec; *p; p += lstrlenW(p) + 1) {
        unsigned c = (unsigned)wcstoul(p, NULL, 16);
        int vivo = 0;
        for (int i = 0; i < n && !vivo; i++) vivo = !l[i].feito && lmd_chave(&l[i]) == c;
        if (vivo && na < LMD_MAX) { av[na++] = c; continue; }
        wsprintfW(k, L"%08x", c); /* não é mais um lembrete pendente: sai do ini */
        WritePrivateProfileStringW(L"avisados", k, NULL, arq);
    }
    long long hoje = agora / 86400;
    int q = lmd_devidos(l, n, hoje, (int)(agora % 86400 / 60), av, na, idx, LEMB_VEZ);
    if (q <= 0) return;
    if (q > LEMB_VEZ) q = LEMB_VEZ;
    Aviso a = { .tipo = AV_LEMBRETE };
    texto_lmd_aviso(l, idx, q, hoje, a.texto, AVISO_TXT);
    if (!fila_por(&g_fila, &a)) return;
    for (int i = 0; i < q; i++) g_lemb.chave[i] = lmd_chave(&l[idx[i]]);
    g_lemb.n = q;
}

/* apareceu no balão: só agora conta como avisado, senão fechar o pet com ele na fila perdia o lembrete */
static void lembretes_mostrou(void) {
    WCHAR arq[MAX_PATH], k[16];
    arq_dados(arq, L"lembretes.ini");
    for (int i = 0; i < g_lemb.n; i++) {
        wsprintfW(k, L"%08x", g_lemb.chave[i]);
        WritePrivateProfileStringW(L"avisados", k, L"1", arq);
    }
}

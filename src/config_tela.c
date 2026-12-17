/* A janela do pet: tudo o que ele faz e tem, num lugar só. É o que o botão direito nele e o ícone da bandeja abrem.
   Incluído pelo main.c depois do menu.c: usa os static de lá e não compila sozinho. */

enum { CF_SECAO, CF_ESCOLHA, CF_LIGA, CF_BOTAO, CF_PASSO, CF_NOTA }; /* só o botão fecha a janela; o passo é um botão que deixa aberta */
typedef struct { int tipo, id, off; RECT r; WCHAR txt[64]; } CfgItem;

#define CFG_LARG   400 /* cada coluna, em px a 96 dpi, como todas as medidas daqui */
#define CFG_MARGEM 14
#define CFG_MAX    140
#define CFG_LEMB   4   /* lembretes de hoje à vista */

DO_PET struct {
    HWND wnd;
    HFONT fonte, negrito;
    int dpi, dpi_fonte, w, h, n, hover, foco; /* foco: item do teclado, -1 = nenhum */
    int x, larg, y, col;                      /* montagem: a coluna da vez, a linha e a posição nela */
    int alvo, extra[MAX_EXTRA + 1];           /* o pet da grade de bichinhos; extra: o bicho de cada um, -1 desligado, -2 skin */
    POINT pt;                                 /* o cursor quando abriu */
    CfgItem *i;
} g_cfg;

static int cfg_px(int v) { return MulDiv(v, g_cfg.dpi, 96); }

static int cfg_ligado(int id) {
    if (id >= IDM_BICHO0 && id < IDM_BICHO0 + N_BICHOS) return !g_skin && g_bicho == id - IDM_BICHO0;
    if (id >= IDM_SKIN0 && id < IDM_SKIN0 + MAX_SKINS) return g_skin && !lstrcmpiW(g_skin_pasta, g_skins[id - IDM_SKIN0]);
    if (id >= IDM_AG_MOTOR0 && id < IDM_AG_MOTOR0 + N_AG_MOTOR) return (int)g_ag.motor == id - IDM_AG_MOTOR0;
    if (id >= IDM_ALVO0 && id <= IDM_ALVO0 + MAX_EXTRA) return g_cfg.alvo == id - IDM_ALVO0;
    if (id >= IDM_EXTRA0 && id < IDM_EXTRA0 + 32 * MAX_EXTRA) return g_cfg.extra[(id - IDM_EXTRA0) / 32 + 1] == (id - IDM_EXTRA0) % 32 - 1;
    if (id >= IDM_CAM0 && id < IDM_CAM0 + N_CAMERAS) return g_cams[id - IDM_CAM0].wnd != NULL;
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
    case IDM_INICIAR: return inicio_windows_ligado();
    case IDM_PONTE: return g_ponte.wnd != NULL;
    case IDM_CLIMA: return g_cl.rodape;
    case IDM_AG_LIGAR: return g_ag.ligado;
    case IDM_AG_EMAIL: return agente_quer_email();
    }
    return 0;
}

/* ---------- montagem ---------- */

static void cfg_fim_linha(void) {
    if (g_cfg.col) g_cfg.y += cfg_px(26);
    g_cfg.col = 0;
}

static void cfg_coluna(int k, int colunas, int y) {
    g_cfg.x = cfg_px(CFG_MARGEM) + k * (cfg_px(CFG_LARG) - cfg_px(CFG_MARGEM) / 2);
    g_cfg.larg = g_cfg.w - 2 * cfg_px(CFG_MARGEM);
    if (colunas > 1) g_cfg.larg = (g_cfg.larg - cfg_px(CFG_MARGEM)) / 2;
    g_cfg.y = y;
    g_cfg.col = 0;
}

/* o próximo da linha de cols; cheia, desce */
static void cfg_item(int tipo, int id, const WCHAR *txt, int off, int cols) {
    if (g_cfg.n == CFG_MAX) return;
    CfgItem *c = &g_cfg.i[g_cfg.n++];
    int k = g_cfg.col++;
    *c = (CfgItem){ .tipo = tipo, .id = id, .off = off };
    c->r = (RECT){ g_cfg.x + g_cfg.larg * k / cols, g_cfg.y, g_cfg.x + g_cfg.larg * (k + 1) / cols, g_cfg.y + cfg_px(26) };
    lstrcpynW(c->txt, txt, NQ(c->txt));
    if (g_cfg.col == cols) cfg_fim_linha();
}

static void cfg_secao(const WCHAR *txt) {
    cfg_fim_linha();
    g_cfg.y += cfg_px(4);
    cfg_item(CF_SECAO, 0, txt, 0, 1);
}

static void cfg_cenas(int cols) {
    if (BICHOS[g_bicho].acao == ACAO_ARROTO) {
        cfg_item(CF_BOTAO, IDM_ARROTO, L"Arrotar fogo", !g_ligado || !pet_pode_arroto_agora(&g_pet), cols);
        cfg_fim_linha();
        return;
    }
    if (BICHOS[g_bicho].acao != ACAO_RAIO) return;
    cfg_item(CF_BOTAO, IDM_LUTAR, L"Lutar agora", !g_ligado || !pet_pode_lutar_agora(&g_pet), cols);
    cfg_item(CF_BOTAO, IDM_WAKANDA, L"Chegada em Wakanda", !g_ligado || !pet_pode_wakanda(&g_pet), cols);
    cfg_item(CF_BOTAO, IDM_MARTELO, L"Cena do martelo", !g_ligado || !pet_pode_martelo(&g_pet), cols);
    cfg_fim_linha();
}

static void cfg_pets(void) {
    WCHAR t[64];
    cfg_secao(L"Pets na tela");
    wsprintfW(t, L"Pet 1: %s", g_skin ? skin_info(g_skin)->nome : BICHOS[g_bicho].nome);
    cfg_item(CF_ESCOLHA, IDM_ALVO0, t, 0, 2);
    for (int s = 1; s <= MAX_EXTRA; s++) {
        WCHAR ini[MAX_PATH], skin[8];
        ini_extra(s, ini);
        int b = GetPrivateProfileIntW(L"pet", L"bicho", 0, ini);
        GetPrivateProfileStringW(L"pet", L"skin", L"", skin, NQ(skin), ini);
        g_cfg.extra[s] = !extra_vivo(s) ? -1 : skin[0] ? -2 : b >= 0 && b < N_BICHOS ? b : 0;
        wsprintfW(t, L"Pet %d: %s", s + 1, g_cfg.extra[s] == -1 ? L"desligado" : g_cfg.extra[s] == -2 ? L"skin" : BICHOS[g_cfg.extra[s]].nome);
        cfg_item(CF_ESCOLHA, IDM_ALVO0 + s, t, 0, 2);
    }
}

static void cfg_bichos(void) {
    WCHAR t[64], skins[MAX_SKINS][48];
    int s = g_cfg.alvo, base = s ? IDM_EXTRA0 + (s - 1) * 32 : 0;
    wsprintfW(t, s ? L"Bichinho do pet %d" : L"Bichinho", s + 1);
    cfg_secao(t);
    for (int i = 0; i < N_BICHOS; i++) cfg_item(CF_ESCOLHA, s ? base + 1 + i : IDM_BICHO0 + i, BICHOS[i].nome, 0, 3);
    if (s) cfg_item(CF_ESCOLHA, base, L"Desligado", 0, 3);
    else {
        int n = skins_listar(skins);
        for (int i = 0; i < n; i++) cfg_item(CF_ESCOLHA, IDM_SKIN0 + i, skins[i], 0, 3);
        cfg_item(CF_BOTAO, IDM_SKINS_PASTA, L"Minhas skins...", 0, 3);
    }
    cfg_secao(s ? L"Tamanho do pet 1" : L"Tamanho");
    cfg_item(CF_ESCOLHA, IDM_TAM_MINI, L"Mini", 0, 4);
    cfg_item(CF_ESCOLHA, IDM_TAM_P, L"Pequeno", 0, 4);
    cfg_item(CF_ESCOLHA, IDM_TAM_M, L"M\x00e9" L"dio", 0, 4);
    cfg_item(CF_ESCOLHA, IDM_TAM_G, L"Grande", 0, 4);
    if (!g_skin) return;
    wsprintfW(t, L"Skin: %d%%", g_skin_pct);
    cfg_item(CF_NOTA, 0, t, 0, 4);
    cfg_item(CF_PASSO, IDM_SKIN_MENOS, L"\x2212", g_skin_pct <= SKIN_PCT_MIN, 4);
    cfg_item(CF_PASSO, IDM_SKIN_MAIS, L"+", g_skin_pct >= SKIN_PCT_MAX, 4);
}

static void cfg_acoes(void) {
    cfg_secao(g_cfg.alvo ? L"A\x00e7\x00f5" L"es autom\x00e1ticas do pet 1" : L"A\x00e7\x00f5" L"es autom\x00e1ticas");
    cfg_item(CF_LIGA, IDM_CLAUDE, L"Reagir ao Claude Code", 0, 2);
    cfg_item(CF_LIGA, IDM_MUSICA, L"Reagir a m\x00fasica", 0, 2);
    cfg_item(CF_LIGA, IDM_ANDAR, L"Andar", 0, 2);
    cfg_item(CF_LIGA, IDM_ESCALAR, L"Escalar a borda", 0, 2);
    cfg_item(CF_LIGA, IDM_PLAT, L"Plataformas", 0, 2);
    cfg_item(CF_LIGA, IDM_DANCAR, L"Dan\x00e7" L"ar com m\x00fasica", 0, 2);
    cfg_item(CF_LIGA, IDM_BOLA, L"Bola de futebol", 0, 2);
    cfg_item(CF_LIGA, IDM_VOLEI, L"Bola de v\x00f4lei", 0, 2);
    cfg_item(CF_LIGA, IDM_DORMIR_SOZINHO, L"Dormir sozinho", 0, 2);
    cfg_item(CF_LIGA, IDM_ROTINA, L"Cama e almo\x00e7" L"o", 0, 2);
    cfg_item(CF_LIGA, IDM_ARREMESSAR, BICHOS[g_bicho].acao == ACAO_RAIO ? L"Raio ao digitar" : BICHOS[g_bicho].acao == ACAO_ARROTO ? L"Arrotar ao digitar" : L"Cesta ao digitar", 0, 2);
    if (!g_extra) cfg_item(CF_LIGA, IDM_JANELA, L"Olhar a janela", 0, 2);
    if (!g_cfg.alvo) cfg_item(CF_LIGA, IDM_INICIAR, L"Iniciar com o Windows", 0, 2);
}

static void cfg_cameras(void) {
    cfg_secao(L"C\x00e2meras");
    for (int k = 0; k < N_CAMERAS; k++) {
        WCHAR nome[48];
        MultiByteToWideChar(CP_UTF8, 0, CAMERAS[k].nome, -1, nome, NQ(nome));
        cfg_item(CF_LIGA, IDM_CAM0 + k, nome, 0, 2);
    }
    cfg_item(CF_LIGA, IDM_PONTE, L"Terceira Ponte", 0, 2);
    if (g_cl.tem_chave) cfg_item(CF_LIGA, IDM_CLIMA, L"Tempo e ar no rodap\x00e9", 0, 2);
    cfg_item(CF_BOTAO, IDM_OLHAR_JANELA, L"Olhar a janela agora", !casa_pode_manual(), 2);
}

static void cfg_avisos(void) {
    cfg_secao(L"Avisos");
    for (int i = 0; i < N_AO; i++) cfg_item(CF_LIGA, IDM_AVISO0 + i, AVISOS_OPC[i].rotulo, 0, 1);
    if (g_ao[AO_LEMBRETES]) {
        WCHAR l[CFG_LEMB][64];
        int q = lembretes_hoje(l, CFG_LEMB);
        for (int i = 0; i < q && i < CFG_LEMB; i++) cfg_item(CF_NOTA, 0, l[i], 0, 1);
        if (q > CFG_LEMB) {
            wsprintfW(l[0], L"e mais %d pra hoje", q - CFG_LEMB);
            cfg_item(CF_NOTA, 0, l[0], 0, 1);
        }
        if (!q) cfg_item(CF_NOTA, 0, L"Nenhum lembrete pra hoje", 0, 1);
    }
    cfg_item(CF_BOTAO, IDM_LEMBRETES_EDITAR, L"Editar meus lembretes...", 0, 2);
    cfg_item(CF_BOTAO, IDM_VERSICULOS_EDITAR, L"Usar os meus vers\x00ed" L"culos...", 0, 2);
    if (g_ao[AO_VERSICULOS]) cfg_item(CF_BOTAO, IDM_VERSICULO_AGORA, L"Vers\x00ed" L"culo de agora", 0, 2);
    cfg_item(CF_NOTA, 0, L"B\x00ed" L"blia Livre, CC BY 3.0 BR", 0, 2); /* crédito que a licença pede */
}

static void cfg_agente(void) {
    cfg_secao(L"Agente de IA");
    cfg_item(CF_LIGA, IDM_AG_LIGAR, L"Dois cliques pergunta \x00e0 IA", 0, 1);
    cfg_item(CF_LIGA, IDM_AG_EMAIL, L"Resumir e-mails novos com o Claude", 0, 1);
    cfg_item(CF_ESCOLHA, IDM_AG_MOTOR0, L"Claude Code", 0, 3);
    cfg_item(CF_ESCOLHA, IDM_AG_MOTOR0 + 1, L"OpenCode", 0, 3);
    cfg_item(CF_ESCOLHA, IDM_AG_MOTOR0 + 2, L"Codex", 0, 3);
    if (!g_ag.ligado) return;
    WCHAR t[160] = L"Perguntar ao ";
    MultiByteToWideChar(CP_UTF8, 0, g_ag.nome, -1, t + lstrlenW(t), 80);
    lstrcatW(t, L" (Ctrl+Alt+J)");
    cfg_item(CF_BOTAO, IDM_AG_PERGUNTAR, t, 0, 1);
}

static void cfg_dupla(void) {
    cfg_secao(!g_rede_ligada ? L"Pets em dupla" : !rede_cli_ativa() ? L"Pets em dupla: conectando\x2026"
              : rede_alguem_presente() ? L"Pets em dupla: com amigo" : L"Pets em dupla: esperando amigo");
    cfg_item(CF_BOTAO, IDM_SOLO, g_solo ? L"Parar a bombinha" : L"Bombinha contra o rob\x00f4", 0, 2);
    cfg_item(CF_BOTAO, IDM_REDE_SALA, L"Criar sala neste PC", 0, 2);
    cfg_item(CF_BOTAO, IDM_REDE_CRIAR, L"Convite em servidor externo", 0, 2);
    cfg_item(CF_BOTAO, IDM_REDE_ENTRAR, L"Entrar com o convite copiado", 0, 2);
    if (!g_rede_ligada) return;
    cfg_item(CF_BOTAO, IDM_JOGO, g_jogo.ativo && !g_solo ? L"Parar o jogo" : L"Jogar bombinha", 0, 2);
    cfg_item(CF_BOTAO, IDM_REDE_SAIR, L"Desconectar", 0, 2);
}

static void cfg_rodape(void) {
    WCHAR t[48];
    cfg_fim_linha();
    g_cfg.y += cfg_px(8);
    if (g_extra) { cfg_item(CF_BOTAO, IDM_FECHAR, L"Remover este pet", 0, 1); return; }
    cfg_item(CF_BOTAO, IDM_LIGAR, L"Desligar", 0, 4);
    if (atualizacao_pronta()) {
        wsprintfW(t, L"Atualizar para %S", atualizacao_versao());
        cfg_item(CF_BOTAO, IDM_ATUALIZAR, t, 0, 4);
    } else
        cfg_item(CF_BOTAO, IDM_BUSCAR_ATUALIZACAO, atualizacao_buscando() ? L"Buscando atualiza\x00e7\x00f5" L"es\x2026" : L"Buscar atualiza\x00e7\x00f5" L"es",
                 atualizacao_buscando(), 4);
    wsprintfW(t, L"Vers\x00e3o %S", VERSAO_ATUAL);
    cfg_item(CF_NOTA, 0, t, 0, 4);
    cfg_item(CF_BOTAO, IDM_FECHAR, L"Fechar o pet", 0, 4);
}

static void cfg_montar(void) {
    int duas = g_ligado && !g_extra;
    g_cfg.w = cfg_px(duas ? 2 * CFG_LARG : CFG_LARG);
    g_cfg.n = 0;
    cfg_coluna(0, 1, cfg_px(10));
    if (!g_ligado) {
        cfg_item(CF_BOTAO, IDM_LIGAR, L"Ligar", 0, 2);
        cfg_item(CF_BOTAO, IDM_FECHAR, L"Fechar o pet", 0, 2);
        cfg_cenas(2);
    } else {
        int cols = 3;
        cfg_item(CF_BOTAO, IDM_DORMIR, g_pet.est == E_DORMINDO ? L"Acordar" : L"Dormir", 0, cols);
        cfg_item(CF_BOTAO, IDM_SENTAR, g_pet.sentar_fixo ? L"Levantar" : L"Sentar", 0, cols);
        cfg_item(CF_BOTAO, IDM_STANDBY, pet_em_standby(&g_pet) ? L"Sair do standby" : L"Standby (DVD)", 0, cols);
        cfg_item(CF_BOTAO, IDM_ESCALAR_AGORA, L"Escalar", 0, cols);
        cfg_item(CF_BOTAO, IDM_CHAMAR, L"Chamar aqui", 0, cols);
        cfg_item(CF_BOTAO, IDM_CRIAR_PLAT, L"Criar plataforma", 0, cols);
        cfg_fim_linha();
        cfg_cenas(duas ? 3 : 2);
        int y = g_cfg.y, fim;
        cfg_coluna(0, duas ? 2 : 1, y);
        if (duas) cfg_pets();
        cfg_bichos();
        cfg_acoes();
        if (duas) {
            cfg_cameras();
            cfg_fim_linha();
            fim = g_cfg.y;
            cfg_coluna(1, 2, y);
            cfg_avisos();
            cfg_agente();
            cfg_dupla();
            cfg_fim_linha();
            cfg_coluna(0, 1, fim > g_cfg.y ? fim : g_cfg.y);
        }
        cfg_rodape();
    }
    cfg_fim_linha();
    g_cfg.h = g_cfg.y + cfg_px(10);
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
        int lig = cfg_ligado(c->id), u = cfg_px(1) > 0 ? cfg_px(1) : 1;
        if (c->tipo == CF_NOTA) { r.left += cfg_px(8); cfg_texto(dc, c->txt, r, 0x7D8590, 0); continue; }
        if (c->tipo == CF_BOTAO || c->tipo == CF_PASSO) {
            int b = k == g_cfg.foco ? 0x8B949E : 0x30363D, f = c->off ? 0x0D1117 : k == g_cfg.hover ? 0x30363D : 0x1C2128;
            cfg_ret(dc, r.left + 2 * u, r.top + 2 * u, r.right - 2 * u, r.bottom - 2 * u, (unsigned)b);
            cfg_ret(dc, r.left + 3 * u, r.top + 3 * u, r.right - 3 * u, r.bottom - 3 * u, (unsigned)f);
            InflateRect(&r, -cfg_px(6), 0);
            cfg_texto(dc, c->txt, r, c->off ? 0x484F58 : 0xE6EDF3, DT_CENTER);
            continue;
        }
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

static int cfg_vivo(int k) { return g_cfg.i[k].tipo != CF_SECAO && g_cfg.i[k].tipo != CF_NOTA && !g_cfg.i[k].off; }

static int cfg_item_em(int x, int y) {
    POINT p = { x, y };
    for (int k = 0; k < g_cfg.n; k++) if (cfg_vivo(k) && PtInRect(&g_cfg.i[k].r, p)) return k;
    return -1;
}

/* monta no tamanho que cabe em tela: numa tela baixa, encolhe */
static void cfg_arrumar(Ret tela) {
    g_cfg.dpi = (int)GetDpiForWindow(g_wnd);
    if (g_cfg.dpi < 96) g_cfg.dpi = 96;
    for (cfg_montar(); (g_cfg.h > tela.b - tela.t || g_cfg.w > tela.r - tela.l) && g_cfg.dpi > 60; cfg_montar()) g_cfg.dpi -= 6;
    if (g_cfg.dpi == g_cfg.dpi_fonte) return;
    for (int k = 0; k < 2; k++) {
        HFONT *f = k ? &g_cfg.negrito : &g_cfg.fonte;
        if (*f) DeleteObject(*f);
        *f = CreateFontW(-MulDiv(9, g_cfg.dpi, 72), 0, 0, 0, k ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                         L"Segoe UI");
    }
    g_cfg.dpi_fonte = g_cfg.dpi;
}

/* encosta dentro de tela; sem caber, fica à vista o topo */
static void cfg_prender(Ret tela, int *x, int *y) {
    if (*x > tela.r - g_cfg.w) *x = tela.r - g_cfg.w;
    if (*y > tela.b - g_cfg.h) *y = tela.b - g_cfg.h;
    if (*x < tela.l) *x = tela.l;
    if (*y < tela.t) *y = tela.t;
}

static void cfg_clicar(int k) {
    if (k < 0 || k >= g_cfg.n || !cfg_vivo(k)) return;
    int id = g_cfg.i[k].id;
    POINT pt = g_cfg.pt;
    if (g_cfg.i[k].tipo == CF_BOTAO) {
        DestroyWindow(g_cfg.wnd);
        executar_comando(id, pt);
        return;
    }
    if (id >= IDM_ALVO0 && id <= IDM_ALVO0 + MAX_EXTRA) g_cfg.alvo = id - IDM_ALVO0;
    else executar_comando(id, pt);
    if (!g_cfg.wnd) return;
    RECT r;
    GetWindowRect(g_cfg.wnd, &r);
    Ret tela = tela_do_ponto((POINT){ (r.left + r.right) / 2, (r.top + r.bottom) / 2 });
    int x = r.left, y = r.top;
    cfg_arrumar(tela); /* rótulos, linhas e altura mudam com o que está ligado */
    if (g_cfg.foco >= g_cfg.n || (g_cfg.foco >= 0 && !cfg_vivo(g_cfg.foco))) g_cfg.foco = -1;
    g_cfg.hover = -1;
    cfg_prender(tela, &x, &y);
    SetWindowPos(g_cfg.wnd, NULL, x, y, g_cfg.w, g_cfg.h, SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(g_cfg.wnd, NULL, FALSE);
}

/* setas e Tab: o próximo item, na ordem, ou o mais perto na linha de cima ou de baixo */
static void cfg_tecla(WPARAM t) {
    int k = g_cfg.foco;
    if (t == VK_TAB) t = GetKeyState(VK_SHIFT) < 0 ? VK_LEFT : VK_RIGHT;
    if (k < 0) { for (k = 0; k < g_cfg.n - 1 && !cfg_vivo(k);) k++; t = 0; }
    if (t == VK_LEFT || t == VK_RIGHT)
        do k = (k + (t == VK_RIGHT ? 1 : g_cfg.n - 1)) % g_cfg.n; while (!cfg_vivo(k));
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
        free(g_cfg.i);
        g_cfg.fonte = g_cfg.negrito = NULL;
        g_cfg.i = NULL;
        g_cfg.dpi_fonte = g_cfg.n = 0;
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

/* bandeja: perto do cursor, que o pet pode estar em outra tela ou desligado; senão, ao lado do pet */
static void config_abrir(int bandeja) {
    if (g_cfg.wnd) { SetForegroundWindow(g_cfg.wnd); return; }
    g_ult_mexida = GetTickCount();
    if (!g_extra) extra_sincronizar();
    if (!(g_cfg.i = calloc(CFG_MAX, sizeof *g_cfg.i))) return;
    GetCursorPos(&g_cfg.pt);
    Ret corpo = { (int)g_pet.x, (int)g_pet.y - g_alto, (int)g_pet.x + g_pet.w, (int)g_pet.y + g_pet.h };
    Ret tela = tela_do_ponto(bandeja ? g_cfg.pt : (POINT){ (corpo.l + corpo.r) / 2, (corpo.t + corpo.b) / 2 });
    g_cfg.alvo = 0;
    g_cfg.hover = g_cfg.foco = -1;
    cfg_arrumar(tela);
    Ret r = bandeja ? (Ret){ g_cfg.pt.x - g_cfg.w / 2, g_cfg.pt.y - g_cfg.h, 0, 0 } : posicao_balao(corpo, g_cfg.w, g_cfg.h, 2 * g_esc, tela);
    cfg_prender(tela, &r.l, &r.t);
    g_cfg.wnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"pixel-pet-config", L"Pixel Pet", WS_POPUP,
                                r.l, r.t, g_cfg.w, g_cfg.h, NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (!g_cfg.wnd) { cfg_proc(NULL, WM_DESTROY, 0, 0); return; }
    ShowWindow(g_cfg.wnd, SW_SHOW);
    SetForegroundWindow(g_cfg.wnd);
}

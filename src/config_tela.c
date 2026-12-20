/* A janela do pet: tudo o que ele faz e tem, num lugar só. É o que o botão direito nele e o ícone da bandeja abrem.
   Incluído pelo main.c depois do menu.c: usa os static de lá e não compila sozinho. */

enum { CF_SECAO, CF_ESCOLHA, CF_LIGA, CF_BOTAO, CF_PASSO, CF_NOTA, CF_ABA }; /* só o botão fecha a janela; o passo é um botão que deixa aberta */
enum { ABA_PET, ABA_COMPORTAMENTO, ABA_AVISOS, ABA_INTEGRACOES, ABA_ACOES, ABA_DUPLA, N_ABAS };
/* icone: o preview + 1, 0 = sem; placa: card do bicho na grade; x_id: o que o x no canto do item faz, 0 = sem x; destaque: 1 = o botão
   laranja, 2 = o contornado; dir: 1 = nota na ponta direita, 2 = a versão; seg: botão do tamanho do texto; teste: ação forçada;
   alt e ix: altura e recuo laterais do botão (px a 96 dpi; 0 de altura = a da linha menos o vão) */
typedef struct { int tipo, id, off, icone, placa, x_id, destaque, dir, seg, teste, alt, ix; RECT r; WCHAR txt[64]; } CfgItem;

#define CFG_LARG   400 /* cada coluna, em px a 96 dpi, como todas as medidas daqui */
#define CFG_MARGEM 14
#define CFG_MAX    200
#define CFG_LEMB   4   /* lembretes de hoje à vista */
#define CFG_PREV   32  /* lado do preview na memória; desenha na escala da tela */
#define CFG_NPREV  (N_BICHOS + MAX_SKINS)

DO_PET struct {
    HWND wnd;
    HFONT fonte, negrito;
    int dpi, dpi_fonte, w, h, n, hover, foco; /* foco: item do teclado, -1 = nenhum */
    int x, larg, y, col;                      /* montagem: a coluna da vez, a linha e a posição nela */
    int lin, fluxo, y0;                       /* altura da linha em px a 96 dpi; onde vai o próximo botão da fila; onde a coluna começa */
    WCHAR ultima[48];                         /* a última ação forçada */
    int aba, y_abas, y_rodape, cx;            /* a aba aberta, onde acabam as abas e começa o rodapé, e o x do último clique */
    int alt_aba[N_ABAS], alt_dpi;             /* até onde cada aba chega (todas ficam com a altura da maior) */
    unsigned *prev;                           /* previews dos bichos e das skins, feitos na primeira vez que a grade os pede */
    unsigned char prev_ok[CFG_NPREV];
    int alvo, extra[MAX_EXTRA + 1];           /* o pet da grade de bichinhos; extra: o bicho de cada um, -1 desligado, -2 skin */
    POINT pt;                                 /* o cursor quando abriu */
    CfgItem *i;
} g_cfg;

static int cfg_px(int v) { return MulDiv(v, g_cfg.dpi, 96); }

static int cfg_ligado(int id) {
    if (id >= IDM_BICHO0 && id < IDM_BICHO0 + N_BICHOS) return !g_skin && g_bicho == id - IDM_BICHO0;
    if (id >= IDM_SKIN0 && id < IDM_SKIN0 + MAX_SKINS) return g_skin && !lstrcmpiW(g_skin_pasta, g_skins[id - IDM_SKIN0]);
    if (id >= IDM_AG_MOTOR0 && id < IDM_AG_MOTOR0 + N_AG_MOTOR) return (int)g_ag.motor == id - IDM_AG_MOTOR0;
    if (id >= IDM_ABA0 && id < IDM_ABA0 + N_ABAS) return g_cfg.aba == id - IDM_ABA0;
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

/* as cores e medidas do protótipo do menu */
#define COR_FUNDO    0x14171D
#define COR_LINHA    0x2C323C
#define COR_BOTAO    0x1F242C
#define COR_BORDA    0x333A45
#define COR_PASSAR   0x2A303A
#define COR_TEXTO    0xE6E8EB
#define COR_MUDO     0x9AA3AE
#define COR_APAGADO  0x5B6470
#define COR_ACENTO   0xD97757
#define COR_TITULO   0xF0A07F
#define COR_CARD     0x1A1E25
#define COR_CARD_SEL 0x2A2420

static void cfg_fontes(void) {
    if (g_cfg.dpi == g_cfg.dpi_fonte) return;
    for (int k = 0; k < 2; k++) {
        HFONT *f = k ? &g_cfg.negrito : &g_cfg.fonte;
        if (*f) DeleteObject(*f);
        *f = CreateFontW(-MulDiv(10, g_cfg.dpi, 72), 0, 0, 0, k ? FW_SEMIBOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                         L"Segoe UI");
    }
    g_cfg.dpi_fonte = g_cfg.dpi;
}

static int cfg_larg_txt(const WCHAR *s, int negrito) {
    HDC dc = GetDC(NULL);
    HGDIOBJ antes = SelectObject(dc, negrito ? g_cfg.negrito : g_cfg.fonte);
    SIZE z = { 0 };
    GetTextExtentPoint32W(dc, s, lstrlenW(s), &z);
    SelectObject(dc, antes);
    ReleaseDC(NULL, dc);
    return z.cx;
}

static void cfg_fim_linha(void) {
    if (g_cfg.col) g_cfg.y += cfg_px(g_cfg.lin);
    g_cfg.col = 0;
    g_cfg.fluxo = 0;
}

static void cfg_coluna(int k, int colunas, int y) {
    g_cfg.x = cfg_px(CFG_MARGEM) + k * (cfg_px(CFG_LARG) - cfg_px(CFG_MARGEM) / 2);
    g_cfg.larg = g_cfg.w - 2 * cfg_px(CFG_MARGEM);
    if (colunas > 1) g_cfg.larg = (g_cfg.larg - cfg_px(CFG_MARGEM)) / 2;
    g_cfg.y = y;
    g_cfg.y0 = y;
    g_cfg.col = 0;
    g_cfg.fluxo = 0;
}

/* o próximo da linha de cols; cheia, desce */
static void cfg_item(int tipo, int id, const WCHAR *txt, int off, int cols) {
    if (g_cfg.n == CFG_MAX) return;
    CfgItem *c = &g_cfg.i[g_cfg.n++];
    int k = g_cfg.col++;
    *c = (CfgItem){ .tipo = tipo, .id = id, .off = off, .ix = 3 };
    c->r = (RECT){ g_cfg.x + g_cfg.larg * k / cols, g_cfg.y, g_cfg.x + g_cfg.larg * (k + 1) / cols, g_cfg.y + cfg_px(g_cfg.lin) };
    if (tipo == CF_LIGA && k < cols - 1) c->r.right -= cfg_px(24); /* respiro entre as colunas de interruptor */
    lstrcpynW(c->txt, txt, NQ(c->txt));
    if (g_cfg.col == cols) cfg_fim_linha();
}

/* um item com posição e largura próprias (px da tela), a partir da esquerda da coluna; não anda com a linha */
static CfgItem *cfg_item_x(int tipo, int id, const WCHAR *txt, int off, int x0, int w) {
    if (g_cfg.n == CFG_MAX) return NULL;
    CfgItem *c = &g_cfg.i[g_cfg.n++];
    *c = (CfgItem){ .tipo = tipo, .id = id, .off = off };
    c->r = (RECT){ g_cfg.x + x0, g_cfg.y, g_cfg.x + x0 + w, g_cfg.y + cfg_px(g_cfg.lin) };
    lstrcpynW(c->txt, txt, NQ(c->txt));
    g_cfg.col = 1; /* a linha tem algo: o fim dela desce */
    return c;
}

/* botão do tamanho do texto, em fila: o próximo vem logo depois, com 6 px de vão */
static CfgItem *cfg_seg(int tipo, int id, const WCHAR *txt, int off, int extra) {
    int w = cfg_larg_txt(txt, 0) + cfg_px(32) + extra;
    CfgItem *c = cfg_item_x(tipo, id, txt, off, g_cfg.fluxo, w);
    if (c) { c->seg = 1; c->alt = 32; }
    g_cfg.fluxo += w + cfg_px(6);
    return c;
}

static void cfg_secao(const WCHAR *txt) {
    cfg_fim_linha();
    if (g_cfg.y > g_cfg.y0) g_cfg.y += cfg_px(14);
    int lin = g_cfg.lin;
    g_cfg.lin = 28;
    cfg_item(CF_SECAO, 0, txt, 0, 1);
    g_cfg.lin = lin;
}

static void cfg_nota(const WCHAR *txt) {
    cfg_fim_linha();
    int lin = g_cfg.lin;
    g_cfg.lin = 26;
    cfg_item(CF_NOTA, 0, txt, 0, 1);
    g_cfg.lin = lin;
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

/* o preview do slot k: bicho (k < N_BICHOS) ou skin da pasta g_skins[k - N_BICHOS]; 0 = não deu */
static int cfg_preview(int k) {
    if (!g_cfg.prev) return 0;
    unsigned *px = g_cfg.prev + (size_t)k * CFG_PREV * CFG_PREV;
    if (!g_cfg.prev_ok[k]) {
        if (k < N_BICHOS) icone_do_bicho(k, px, CFG_PREV, 1), g_cfg.prev_ok[k] = 1;
        else {
            SkinAberta *s = skin_da_pasta(g_skins[k - N_BICHOS]);
            g_cfg.prev_ok[k] = s && skin_icone(s, px, CFG_PREV, 1) ? 1 : 2;
            if (s) skin_fechar(s);
        }
    }
    return g_cfg.prev_ok[k] == 1;
}

/* os pets que existem, na ordem dos lugares, com o x de remover nos extras; o + aparece enquanto couber mais um */
static void cfg_pets(void) {
    WCHAR t[64];
    int vivos = 1, livre = 0;
    for (int s = 1; s <= MAX_EXTRA; s++) {
        WCHAR ini[MAX_PATH], skin[8];
        ini_extra(s, ini);
        int b = GetPrivateProfileIntW(L"pet", L"bicho", 0, ini);
        GetPrivateProfileStringW(L"pet", L"skin", L"", skin, NQ(skin), ini);
        g_cfg.extra[s] = !extra_vivo(s) ? -1 : skin[0] ? -2 : b >= 0 && b < N_BICHOS ? b : 0;
        if (g_cfg.extra[s] != -1) vivos++;
        else if (!livre) livre = s;
    }
    if (g_cfg.alvo && g_cfg.extra[g_cfg.alvo] == -1) g_cfg.alvo = 0; /* o pet da grade foi removido */
    wsprintfW(t, L"Pets na tela \x00b7 %d de %d", vivos, MAX_EXTRA + 1);
    cfg_secao(t);
    for (int s = 0; s <= MAX_EXTRA; s++) {
        if (s && g_cfg.extra[s] == -1) continue;
        int slot = s ? (g_cfg.extra[s] >= 0 ? g_cfg.extra[s] : -1) : (g_skin ? -1 : g_bicho);
        if (!s) lstrcpynW(t, g_skin ? skin_info(g_skin)->nome : BICHOS[g_bicho].nome, NQ(t));
        else lstrcpynW(t, g_cfg.extra[s] == -2 ? L"Skin" : BICHOS[g_cfg.extra[s]].nome, NQ(t));
        CfgItem *c = cfg_seg(CF_ESCOLHA, IDM_ALVO0 + s, t, 0, cfg_px(slot >= 0 ? 24 : 0) + (s ? cfg_px(28) : 0) );
        if (!c) continue;
        if (s) c->x_id = IDM_REM_PET0 + s;
        if (slot >= 0 && cfg_preview(slot)) c->icone = slot + 1;
    }
    if (livre) {
        CfgItem *c = cfg_seg(CF_PASSO, IDM_ADD_PET, L"+ Adicionar pet", 0, 0);
        if (c) c->destaque = 2;
    }
    cfg_fim_linha();
}

/* a placa do bicho (ou da skin) na grade: o preview em cima e o nome embaixo */
static void cfg_placa(int id, const WCHAR *txt, int slot) {
    int n = g_cfg.n;
    cfg_item(CF_ESCOLHA, id, txt, 0, 6);
    if (g_cfg.n > n) {
        g_cfg.i[n].placa = 1;
        if (cfg_preview(slot)) g_cfg.i[n].icone = slot + 1;
    }
}

static void cfg_bichos(void) {
    WCHAR t[64], skins[MAX_SKINS][48];
    int s = g_cfg.alvo, base = s ? IDM_EXTRA0 + (s - 1) * 32 : 0;
    cfg_secao(g_extra ? L"Bichinho" : L"Bichinho \x00b7 do pet selecionado");
    int lin = g_cfg.lin;
    g_cfg.lin = 82;
    for (int i = 0; i < N_BICHOS; i++) cfg_placa(s ? base + 1 + i : IDM_BICHO0 + i, BICHOS[i].nome, i);
    if (!s) {
        int n = skins_listar(skins);
        for (int i = 0; i < n; i++) cfg_placa(IDM_SKIN0 + i, skins[i], N_BICHOS + i);
    }
    cfg_fim_linha();
    g_cfg.lin = lin;
    if (!s) {
        cfg_seg(CF_BOTAO, IDM_SKINS_PASTA, L"Minhas skins\x2026", 0, 0);
        cfg_fim_linha();
    }
    cfg_secao(s ? L"Tamanho do pet 1" : L"Tamanho");
    cfg_seg(CF_ESCOLHA, IDM_TAM_MINI, L"Mini", 0, 0);
    cfg_seg(CF_ESCOLHA, IDM_TAM_P, L"Pequeno", 0, 0);
    cfg_seg(CF_ESCOLHA, IDM_TAM_M, L"M\x00e9" L"dio", 0, 0);
    cfg_seg(CF_ESCOLHA, IDM_TAM_G, L"Grande", 0, 0);
    if (g_skin && !s) { /* o ajuste da skin, na ponta direita da linha */
        int q = cfg_px(32), vao = cfg_px(6);
        wsprintfW(t, L"Skin: %d%%", g_skin_pct);
        CfgItem *n = cfg_item_x(CF_NOTA, 0, t, 0, g_cfg.larg - 2 * q - vao - cfg_larg_txt(t, 0) - cfg_px(24), cfg_larg_txt(t, 0) + cfg_px(16));
        if (n) n->dir = 1;
        cfg_item_x(CF_PASSO, IDM_SKIN_MENOS, L"\x2212", g_skin_pct <= SKIN_PCT_MIN, g_cfg.larg - 2 * q - vao, q);
        cfg_item_x(CF_PASSO, IDM_SKIN_MAIS, L"+", g_skin_pct >= SKIN_PCT_MAX, g_cfg.larg - q, q);
    }
    cfg_fim_linha();
}

static void cfg_acoes(const WCHAR *titulo) {
    if (titulo) cfg_secao(titulo);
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
}

static int cfg_aviso_clima(int i) { return i == AO_CHUVA || i == AO_AR; }

/* o rótulo do aviso sem o "(pede chave do Google)": o título do Clima já diz */
static const WCHAR *cfg_rotulo_aviso(int i) {
    return i == AO_CHUVA ? L"Vai chover" : i == AO_AR ? L"O ar piorou" : AVISOS_OPC[i].rotulo;
}

static void cfg_avisos(void) {
    for (int i = 0; i < N_AO; i++) if (!cfg_aviso_clima(i)) cfg_item(CF_LIGA, IDM_AVISO0 + i, AVISOS_OPC[i].rotulo, 0, 1);
    if (g_ao[AO_LEMBRETES]) {
        WCHAR l[CFG_LEMB][64];
        int q = lembretes_hoje(l, CFG_LEMB);
        for (int i = 0; i < q && i < CFG_LEMB; i++) cfg_nota(l[i]);
        if (q > CFG_LEMB) {
            wsprintfW(l[0], L"e mais %d pra hoje", q - CFG_LEMB);
            cfg_nota(l[0]);
        }
        if (!q) cfg_nota(L"Nenhum lembrete pra hoje");
    }
    cfg_fim_linha();
    g_cfg.y += cfg_px(10);
    cfg_seg(CF_BOTAO, IDM_LEMBRETES_EDITAR, L"Editar meus lembretes\x2026", 0, 0);
    cfg_seg(CF_BOTAO, IDM_VERSICULOS_EDITAR, L"Usar os meus vers\x00ed" L"culos\x2026", 0, 0);
    if (g_ao[AO_VERSICULOS]) cfg_seg(CF_BOTAO, IDM_VERSICULO_AGORA, L"Vers\x00ed" L"culo de agora", 0, 0);
    cfg_fim_linha();
    cfg_nota(L"B\x00ed" L"blia Livre, CC BY 3.0 BR"); /* crédito que a licença pede */
}

static void cfg_agente(void) {
    cfg_secao(L"Agente de IA");
    cfg_seg(CF_ESCOLHA, IDM_AG_MOTOR0, L"Claude Code", 0, 0);
    cfg_seg(CF_ESCOLHA, IDM_AG_MOTOR0 + 1, L"OpenCode", 0, 0);
    cfg_seg(CF_ESCOLHA, IDM_AG_MOTOR0 + 2, L"Codex", 0, 0);
    cfg_fim_linha();
    cfg_item(CF_LIGA, IDM_AG_LIGAR, L"Dois cliques pergunta \x00e0 IA", 0, 1);
    cfg_item(CF_LIGA, IDM_AG_EMAIL, L"Resumir e-mails novos com o Claude", 0, 1);
    if (!g_ag.ligado) return;
    WCHAR t[160] = L"Perguntar ao ";
    MultiByteToWideChar(CP_UTF8, 0, g_ag.nome, -1, t + lstrlenW(t), 80);
    lstrcatW(t, L" (Ctrl+Alt+J)");
    cfg_seg(CF_BOTAO, IDM_AG_PERGUNTAR, t, 0, 0);
    cfg_fim_linha();
}

static void cfg_clima(void) {
    cfg_secao(L"Clima \x00b7 precisa de chave do Google");
    for (int i = 0; i < N_AO; i++) if (cfg_aviso_clima(i)) cfg_item(CF_LIGA, IDM_AVISO0 + i, cfg_rotulo_aviso(i), 0, 1);
    if (g_cl.tem_chave) cfg_item(CF_LIGA, IDM_CLIMA, L"Tempo e ar no rodap\x00e9", 0, 1);
}

static void cfg_dupla(void) {
    cfg_nota(!g_rede_ligada ? L"Jogue com outro pet: contra o rob\x00f4, numa sala neste PC ou por convite." : !rede_cli_ativa() ? L"Pets em dupla: conectando\x2026"
             : rede_alguem_presente() ? L"Pets em dupla: com amigo" : L"Pets em dupla: esperando amigo");
    int lin = g_cfg.lin;
    g_cfg.lin = 42;
    cfg_item(CF_BOTAO, IDM_SOLO, g_solo ? L"Parar a bombinha" : L"Bombinha contra o rob\x00f4", 0, 2);
    cfg_item(CF_BOTAO, IDM_REDE_SALA, L"Criar sala neste PC", 0, 2);
    cfg_item(CF_BOTAO, IDM_REDE_CRIAR, L"Convite em servidor externo", 0, 2);
    cfg_item(CF_BOTAO, IDM_REDE_ENTRAR, L"Entrar com o convite copiado", 0, 2);
    if (g_rede_ligada) {
        cfg_item(CF_BOTAO, IDM_JOGO, g_jogo.ativo && !g_solo ? L"Parar o jogo" : L"Jogar bombinha", 0, 2);
        cfg_item(CF_BOTAO, IDM_REDE_SAIR, L"Desconectar", 0, 2);
    }
    cfg_fim_linha();
    g_cfg.lin = lin;
}

/* o grupo de ações forçadas: 4 por linha */
static void cfg_forcas(const WCHAR *grupo, const int *ids, const WCHAR *const *rot, const int *off, int n) {
    cfg_nota(grupo);
    int lin = g_cfg.lin;
    g_cfg.lin = 36;
    for (int k = 0; k < n; k++) {
        cfg_item(CF_PASSO, ids[k], rot[k], off[k], 4);
        g_cfg.i[g_cfg.n - 1].teste = 1;
    }
    cfg_fim_linha();
    g_cfg.lin = lin;
}

/* as ações de sempre e, embaixo, o que força o pet a fazer algo na hora, pra testar */
static void cfg_aba_acoes(void) {
    int lin = g_cfg.lin, cols = 3;
    g_cfg.lin = 42;
    cfg_item(CF_BOTAO, IDM_DORMIR, g_pet.est == E_DORMINDO ? L"Acordar" : L"Dormir", 0, cols);
    cfg_item(CF_BOTAO, IDM_SENTAR, g_pet.sentar_fixo ? L"Levantar" : L"Sentar", 0, cols);
    cfg_item(CF_BOTAO, IDM_STANDBY, pet_em_standby(&g_pet) ? L"Sair do standby" : L"Standby (DVD)", 0, cols);
    cfg_item(CF_BOTAO, IDM_ESCALAR_AGORA, L"Escalar", 0, cols);
    cfg_item(CF_BOTAO, IDM_CHAMAR, L"Chamar aqui", 0, cols);
    cfg_item(CF_BOTAO, IDM_CRIAR_PLAT, L"Criar plataforma", 0, cols);
    cfg_item(CF_BOTAO, IDM_OLHAR_JANELA, L"Olhar a janela agora", !casa_pode_manual(), cols);
    cfg_fim_linha();
    g_cfg.lin = lin;
    cfg_secao(L"For\x00e7" L"ar uma a\x00e7\x00e3o \x00b7 para teste");
    if (g_cfg.ultima[0]) { /* o último que você forçou, na ponta direita do título */
        WCHAR u[64];
        wsprintfW(u, L"\x00daltima: %s", g_cfg.ultima);
        int w = cfg_larg_txt(u, 0) + cfg_px(16);
        CfgItem *n = cfg_item_x(CF_NOTA, 0, u, 0, g_cfg.larg - w, w);
        if (n) n->dir = 1;
        g_cfg.y -= 0;
    }
    cfg_fim_linha();
    const int bola = g_usar_bola, acao = BICHOS[g_bicho].acao, voo = BICHOS[g_bicho].subida == SUBIDA_VOO;
    {
        const int ids[] = { IDM_FORCAR0 + FORCA_ANDAR, IDM_FORCAR0 + FORCA_CORRER, IDM_FORCAR0 + FORCA_PULAR, IDM_FORCAR0 + FORCA_SALTAR, IDM_FORCAR0 + FORCA_CAIR,
                            IDM_FORCAR0 + FORCA_VOO, IDM_FORCAR0 + FORCA_ESCADA };
        const WCHAR *const rot[] = { L"Andar", L"Correr", L"Pular", L"Saltar", L"Cair", L"Voar", L"Subir escada" };
        const int off[] = { 0, !bola, 0, 0, 0, !g_usar_plat || !voo, !g_usar_plat || voo };
        cfg_forcas(L"MOVIMENTO", ids, rot, off, 7);
    }
    {
        const int ids[] = { IDM_FORCAR0 + FORCA_PARADO, IDM_FORCAR0 + FORCA_PENSAR, IDM_FORCAR0 + FORCA_ACENAR, IDM_FORCAR0 + FORCA_OUVIR, IDM_FORCAR0 + FORCA_DANCAR,
                            IDM_FORCAR0 + FORCA_TRABALHAR, IDM_FORCAR0 + FORCA_ALMOCO, IDM_FORCAR0 + FORCA_CAMA };
        const WCHAR *const rot[] = { L"Parado", L"Pensar", L"Acenar", L"Ouvir m\x00fasica", (L"Dan\x00e7" L"ar"), L"Trabalhar", L"Almo\x00e7o", L"Cama" };
        const int off[] = { 0, 0, 0, 0, 0, 0, 0, 0 };
        cfg_forcas(L"POSES", ids, rot, off, 8);
    }
    {
        const int ids[] = { IDM_FORCAR0 + FORCA_BOLA, IDM_FORCAR0 + FORCA_BOLA, IDM_FORCAR0 + FORCA_ARREMESSAR, IDM_SOLO };
        const WCHAR *const rot[] = { L"Chutar bola", L"Saque (v\x00f4lei)", L"Arremessar", g_solo ? L"Parar bombinha" : L"Bombinha" };
        const int off[] = { !bola || g_usar_volei, !bola || !g_usar_volei, acao != ACAO_CESTA, 0 };
        cfg_forcas(L"BOLA E JOGOS", ids, rot, off, 4);
    }
    {
        cfg_nota(L"ESPECIAIS");
        int lin2 = g_cfg.lin;
        g_cfg.lin = 36;
        cfg_item(CF_PASSO, IDM_FORCAR0 + FORCA_TEMPESTADE, L"Tempestade", 0, 4);
        g_cfg.i[g_cfg.n - 1].teste = 1;
        if (acao == ACAO_RAIO) {
            cfg_item(CF_PASSO, IDM_FORCAR0 + FORCA_RAIO, L"Raio", 0, 4);
            g_cfg.i[g_cfg.n - 1].teste = 1;
        }
        cfg_cenas(4);
        g_cfg.lin = lin2;
    }
    {
        const int ids[] = { IDM_VERSICULO_AGORA, IDM_AVISO_TESTE, IDM_LEMBRETE_TESTE };
        const WCHAR *const rot[] = { (L"Vers\x00ed" L"culo agora"), L"Aviso de teste", L"Lembrete" };
        const int off[] = { 0, 0, 0 };
        cfg_forcas(L"AVISOS", ids, rot, off, 3);
    }
}

static void cfg_aba(int aba) {
    switch (aba) {
    case ABA_PET: cfg_pets(); cfg_bichos(); break;
    case ABA_COMPORTAMENTO:
        cfg_nota(L"O que o pet faz sozinho enquanto voc\x00ea trabalha.");
        cfg_acoes(NULL);
        break;
    case ABA_AVISOS: cfg_avisos(); break;
    case ABA_INTEGRACOES: cfg_agente(); cfg_clima(); cfg_cameras(); break;
    case ABA_ACOES: cfg_aba_acoes(); break;
    case ABA_DUPLA: cfg_dupla(); break;
    }
}

/* o rodapé do protótipo: a versão e o buscar à esquerda, o desligar e o fechar à direita */
static void cfg_rodape_abas(void) {
    WCHAR t[48];
    cfg_fim_linha();
    g_cfg.y += cfg_px(10);
    int lin = g_cfg.lin;
    g_cfg.lin = 36;
    const WCHAR *ver = VERSAO_ATUAL[0] >= '0' && VERSAO_ATUAL[0] <= '9' ? L"v%S" : L"%S";
    wsprintfW(t, ver, VERSAO_ATUAL);
    int wv = cfg_larg_txt(t, 0) + cfg_px(12);
    CfgItem *n = cfg_item_x(CF_NOTA, 0, t, 0, 0, wv);
    if (n) n->dir = 2;
    g_cfg.fluxo = wv + cfg_px(4);
    if (atualizacao_pronta()) {
        wsprintfW(t, L"Atualizar para %S", atualizacao_versao());
        cfg_seg(CF_BOTAO, IDM_ATUALIZAR, t, 0, 0);
    } else
        cfg_seg(CF_BOTAO, IDM_BUSCAR_ATUALIZACAO, atualizacao_buscando() ? L"Buscando atualiza\x00e7\x00f5" L"es\x2026" : L"Buscar atualiza\x00e7\x00f5" L"es",
                atualizacao_buscando(), 0);
    int wf = cfg_larg_txt(L"Fechar o pet", 1) + cfg_px(36), wd = cfg_larg_txt(L"Desligar", 0) + cfg_px(28);
    cfg_item_x(CF_BOTAO, IDM_LIGAR, L"Desligar", 0, g_cfg.larg - wf - cfg_px(6) - wd, wd);
    CfgItem *f = cfg_item_x(CF_BOTAO, IDM_FECHAR, L"Fechar o pet", 0, g_cfg.larg - wf, wf);
    if (f) f->destaque = 1;
    cfg_fim_linha();
    g_cfg.lin = lin;
}

static void cfg_rodape(void) {
    if (!g_extra) { cfg_rodape_abas(); return; }
    cfg_fim_linha();
    g_cfg.y += cfg_px(8);
    cfg_item(CF_BOTAO, IDM_FECHAR, L"Remover este pet", 0, 1);
}

static void cfg_abas(void) {
    static const WCHAR *const NOMES[N_ABAS] = { L"Pet", L"Comportamento", L"Avisos", L"Integra\x00e7\x00f5" L"es", L"A\x00e7\x00f5" L"es", L"Em dupla" };
    int lin = g_cfg.lin, x = 0;
    g_cfg.lin = 42;
    for (int a = 0; a < N_ABAS; a++) {
        int w = cfg_larg_txt(NOMES[a], 1) + cfg_px(28);
        cfg_item_x(CF_ABA, IDM_ABA0 + a, NOMES[a], 0, x, w);
        x += w + cfg_px(2);
    }
    cfg_fim_linha();
    g_cfg.lin = lin;
    g_cfg.y_abas = g_cfg.y - cfg_px(1);
    g_cfg.y += cfg_px(10);
}

static void cfg_montar(void) {
    cfg_fontes();
    g_cfg.n = 0;
    g_cfg.lin = 40;
    g_cfg.y_abas = 0;
    if (!g_ligado) {
        g_cfg.w = cfg_px(CFG_LARG);
        cfg_coluna(0, 1, cfg_px(14));
        g_cfg.lin = 42;
        cfg_item(CF_BOTAO, IDM_LIGAR, L"Ligar", 0, 2);
        cfg_item(CF_BOTAO, IDM_FECHAR, L"Fechar o pet", 0, 2);
        cfg_cenas(2);
    } else if (g_extra) { /* o extra não tem abas: a grade dele e as ações dele */
        g_cfg.w = cfg_px(CFG_LARG);
        cfg_coluna(0, 1, cfg_px(14));
        int cols = 3;
        g_cfg.lin = 42;
        cfg_item(CF_BOTAO, IDM_DORMIR, g_pet.est == E_DORMINDO ? L"Acordar" : L"Dormir", 0, cols);
        cfg_item(CF_BOTAO, IDM_SENTAR, g_pet.sentar_fixo ? L"Levantar" : L"Sentar", 0, cols);
        cfg_item(CF_BOTAO, IDM_STANDBY, pet_em_standby(&g_pet) ? L"Sair do standby" : L"Standby (DVD)", 0, cols);
        cfg_item(CF_BOTAO, IDM_ESCALAR_AGORA, L"Escalar", 0, cols);
        cfg_item(CF_BOTAO, IDM_CHAMAR, L"Chamar aqui", 0, cols);
        cfg_item(CF_BOTAO, IDM_CRIAR_PLAT, L"Criar plataforma", 0, cols);
        cfg_fim_linha();
        cfg_cenas(2);
        g_cfg.lin = 40;
        cfg_bichos();
        cfg_acoes(L"A\x00e7\x00f5" L"es autom\x00e1ticas");
        cfg_rodape();
    } else {
        g_cfg.w = cfg_px(CFG_LARG * 3 / 2);
        if (g_cfg.alt_dpi != g_cfg.dpi) {
            for (int a = 0; a < N_ABAS; a++) g_cfg.alt_aba[a] = -1;
            g_cfg.alt_dpi = g_cfg.dpi;
        }
        cfg_coluna(0, 1, cfg_px(14));
        cfg_abas();
        int topo = g_cfg.y, fim = topo;
        /* todas as abas têm a altura da maior: o rodapé não pula. As outras são medidas uma vez e descartadas */
        for (int a = 0; a < N_ABAS; a++) {
            if (a != g_cfg.aba && g_cfg.alt_aba[a] >= 0) { if (g_cfg.alt_aba[a] > fim) fim = g_cfg.alt_aba[a]; continue; }
            int n0 = g_cfg.n;
            cfg_coluna(0, 1, topo);
            cfg_aba(a);
            cfg_fim_linha();
            g_cfg.alt_aba[a] = g_cfg.y;
            if (g_cfg.y > fim) fim = g_cfg.y;
            if (a != g_cfg.aba) g_cfg.n = n0;
        }
        for (int a = 0; a < N_ABAS; a++) if (g_cfg.alt_aba[a] > fim) fim = g_cfg.alt_aba[a];
        fim += cfg_px(16);
        if (fim < cfg_px(724)) fim = cfg_px(724); /* mesma altura do protótipo (780 no total) */
        cfg_coluna(0, 1, fim);
        g_cfg.y_rodape = fim;
        cfg_rodape();
    }
    cfg_fim_linha();
    g_cfg.h = g_cfg.y + cfg_px(14);
}

/* ---------- desenho ---------- */

static COLORREF cfg_cor(unsigned rgb) { return RGB(rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255); }

static void cfg_ret(HDC dc, int l, int t, int r, int b, unsigned rgb) { cam_ret(dc, (Ret){ l, t, r, b }, rgb); }

/* caixa de cantos redondos com borda de 1 px (raio em px a 96 dpi); borda 0xFFFFFFFF = sem borda */
static void cfg_caixa(HDC dc, RECT r, unsigned fundo, unsigned borda, int raio) {
    int u = cfg_px(1) > 0 ? cfg_px(1) : 1, d = 2 * cfg_px(raio);
    if (borda != 0xFFFFFFFFu) {
        HRGN a = CreateRoundRectRgn(r.left, r.top, r.right + 1, r.bottom + 1, d, d);
        HBRUSH b = CreateSolidBrush(cfg_cor(borda));
        FillRgn(dc, a, b);
        DeleteObject(b);
        DeleteObject(a);
        r.left += u; r.top += u; r.right -= u; r.bottom -= u;
        d = d > 2 * u ? d - 2 * u : 0;
    }
    HRGN a = CreateRoundRectRgn(r.left, r.top, r.right + 1, r.bottom + 1, d, d);
    HBRUSH b = CreateSolidBrush(cfg_cor(fundo));
    FillRgn(dc, a, b);
    DeleteObject(b);
    DeleteObject(a);
}

static void cfg_texto(HDC dc, const WCHAR *s, RECT r, unsigned rgb, UINT f) {
    SetTextColor(dc, cfg_cor(rgb));
    DrawTextW(dc, s, -1, &r, f | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
}

/* o preview sobre o fundo do card (alpha direto), esticado pra escala da tela */
static void cfg_icone(HDC dc, const unsigned *src, int x, int y, int s, unsigned fundo) {
    unsigned buf[CFG_PREV * CFG_PREV], fr = fundo >> 16 & 255, fg = fundo >> 8 & 255, fb = fundo & 255;
    for (int i = 0; i < CFG_PREV * CFG_PREV; i++) {
        unsigned p = src[i], a = p >> 24;
        buf[i] = ((p >> 16 & 255) * a + fr * (255 - a)) / 255 << 16 | ((p >> 8 & 255) * a + fg * (255 - a)) / 255 << 8 | ((p & 255) * a + fb * (255 - a)) / 255;
    }
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = CFG_PREV;
    bi.bmiHeader.biHeight = -CFG_PREV;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    SetStretchBltMode(dc, HALFTONE);
    SetBrushOrgEx(dc, 0, 0, NULL);
    StretchDIBits(dc, x, y, s, s, 0, 0, CFG_PREV, CFG_PREV, buf, &bi, DIB_RGB_COLORS, SRCCOPY);
}

/* o retângulo que o botão desenha dentro do espaço do item: o vão entre vizinhos fica de fora */
static RECT cfg_visivel(const CfgItem *c) {
    int u = cfg_px(1) > 0 ? cfg_px(1) : 1;
    RECT r = c->r;
    int h = c->alt ? cfg_px(c->alt) : r.bottom - r.top - 6 * u, y = (r.top + r.bottom - h) / 2;
    return (RECT){ r.left + cfg_px(c->ix), y, r.right - cfg_px(c->ix), y + h };
}

static void cfg_pintar(HDC dc) {
    int u = cfg_px(1) > 0 ? cfg_px(1) : 1;
    cfg_ret(dc, 0, 0, g_cfg.w, g_cfg.h, COR_LINHA);
    cfg_ret(dc, u, u, g_cfg.w - u, g_cfg.h - u, COR_FUNDO);
    SetBkMode(dc, TRANSPARENT);
    if (g_cfg.y_abas) { /* a linha das abas e a do rodapé */
        int m = cfg_px(CFG_MARGEM);
        cfg_ret(dc, m, g_cfg.y_abas, g_cfg.w - m, g_cfg.y_abas + u, COR_LINHA);
        cfg_ret(dc, m, g_cfg.y_rodape + cfg_px(4), g_cfg.w - m, g_cfg.y_rodape + cfg_px(4) + u, COR_LINHA);
    }
    for (int k = 0; k < g_cfg.n; k++) {
        const CfgItem *c = &g_cfg.i[k];
        RECT r = c->r;
        int lig = cfg_ligado(c->id), sobre = k == g_cfg.hover, foco = k == g_cfg.foco;
        SelectObject(dc, c->tipo == CF_SECAO || c->tipo == CF_ABA || c->destaque == 1 ? g_cfg.negrito : g_cfg.fonte);
        if (c->tipo == CF_SECAO) { /* "Titulo · complemento": o título laranja, o resto apagado */
            const WCHAR *ponto = wcschr(c->txt, 0x00b7);
            if (!ponto) { cfg_texto(dc, c->txt, r, COR_TITULO, 0); continue; }
            WCHAR t[64];
            int n = (int)(ponto - c->txt);
            while (n > 0 && c->txt[n - 1] == L' ') n--;
            lstrcpynW(t, c->txt, n + 1);
            SIZE z = { 0 };
            GetTextExtentPoint32W(dc, t, n, &z);
            cfg_texto(dc, t, r, COR_TITULO, 0);
            SelectObject(dc, g_cfg.fonte);
            r.left += z.cx + cfg_px(6);
            cfg_texto(dc, ponto, r, COR_MUDO, 0);
            continue;
        }
        if (c->tipo == CF_NOTA) {
            if (c->dir == 2) { cfg_texto(dc, c->txt, r, COR_MUDO, 0); continue; }
            if (c->dir) { cfg_texto(dc, c->txt, r, COR_MUDO, DT_RIGHT); continue; }
            r.left += cfg_px(8);
            cfg_texto(dc, c->txt, r, COR_MUDO, 0);
            continue;
        }
        if (c->tipo == CF_ABA) {
            if (foco) cfg_caixa(dc, (RECT){ r.left + 2 * u, r.top + 4 * u, r.right - 2 * u, r.bottom - 4 * u }, COR_FUNDO, 0x8B949E, 3);
            if (lig) cfg_ret(dc, r.left, r.bottom - 2 * u, r.right, r.bottom, COR_ACENTO);
            cfg_texto(dc, c->txt, r, lig ? COR_TITULO : sobre ? 0xFFFFFF : COR_MUDO, DT_CENTER);
            continue;
        }
        if (c->placa) {
            RECT v = { r.left + 3 * u, r.top + 3 * u, r.right - 3 * u, r.bottom - 3 * u };
            unsigned fundo = lig ? COR_CARD_SEL : sobre ? 0x262C35 : COR_CARD;
            cfg_caixa(dc, v, fundo, lig ? COR_ACENTO : foco ? 0x8B949E : sobre ? 0x6B7480 : COR_LINHA, 6);
            int s = cfg_px(32);
            if (c->icone) cfg_icone(dc, g_cfg.prev + (size_t)(c->icone - 1) * CFG_PREV * CFG_PREV, (r.left + r.right - s) / 2, v.top + cfg_px(11), s, fundo);
            RECT tr = { v.left + 2 * u, v.bottom - cfg_px(26), v.right - 2 * u, v.bottom - cfg_px(8) };
            cfg_texto(dc, c->txt, tr, lig ? COR_TITULO : COR_TEXTO, DT_CENTER);
            continue;
        }
        if (c->tipo == CF_BOTAO || c->tipo == CF_PASSO || c->seg) {
            RECT v = cfg_visivel(c);
            int sel = c->seg && c->tipo == CF_ESCOLHA && lig;
            unsigned fundo = c->off ? COR_FUNDO : sel ? COR_ACENTO : sobre ? COR_PASSAR : COR_BOTAO;
            unsigned borda = foco ? 0x8B949E : sel ? COR_ACENTO : COR_BORDA, texto = c->off ? COR_APAGADO : sel ? COR_FUNDO : COR_TEXTO;
            if (c->destaque == 1) { fundo = sobre ? 0xE48A6C : COR_ACENTO; borda = 0xFFFFFFFFu; texto = COR_FUNDO; }
            if (c->destaque == 2) { fundo = sobre ? COR_PASSAR : COR_FUNDO; borda = 0x6B7480; texto = COR_TITULO; }
            cfg_caixa(dc, v, fundo, borda, 4);
            RECT t = { v.left + cfg_px(8), v.top, v.right - cfg_px(8), v.bottom };
            UINT f = DT_CENTER;
            if (c->icone) { /* o pet no chip: o preview e o nome */
                cfg_icone(dc, g_cfg.prev + (size_t)(c->icone - 1) * CFG_PREV * CFG_PREV, v.left + cfg_px(10), (v.top + v.bottom - cfg_px(16)) / 2, cfg_px(16), fundo);
                t.left = v.left + cfg_px(34);
                f = 0;
            }
            if (c->x_id) { /* o x de remover, no canto */
                RECT xr = { v.right - cfg_px(28), v.top, v.right, v.bottom };
                cfg_ret(dc, xr.left, v.top + 3 * u, xr.left + u, v.bottom - 3 * u, sel ? COR_FUNDO : COR_BORDA);
                cfg_texto(dc, L"\x00d7", xr, sel ? COR_FUNDO : COR_MUDO, DT_CENTER);
                t.right = xr.left - cfg_px(4);
            }
            cfg_texto(dc, c->txt, t, texto, f);
            continue;
        }
        if (foco) cfg_caixa(dc, (RECT){ r.left, r.top + 2 * u, r.right, r.bottom - 2 * u }, COR_FUNDO, 0x8B949E, 4);
        RECT t = { r.left + cfg_px(8), r.top, r.right - cfg_px(6), r.bottom };
        int tw = cfg_px(38), th = cfg_px(20), x = r.right - cfg_px(6) - tw, y = (r.top + r.bottom - th) / 2, b = cfg_px(14);
        cfg_ret(dc, x, y, x + tw, y + th, lig ? COR_TEXTO : 0x6B7480);
        cfg_ret(dc, x + u, y + u, x + tw - u, y + th - u, lig ? 0x2FBF4F : COR_PASSAR);
        int bx = lig ? x + u + cfg_px(20) : x + u + cfg_px(2);
        cfg_ret(dc, bx, y + u + cfg_px(2), bx + b, y + u + cfg_px(2) + b, lig ? 0xFFFFFF : COR_MUDO);
        t.right = x - cfg_px(10);
        cfg_texto(dc, c->txt, t, lig ? COR_TEXTO : COR_MUDO, 0);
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
    if (g_cfg.i[k].teste) lstrcpynW(g_cfg.ultima, g_cfg.i[k].txt, NQ(g_cfg.ultima));
    if (g_cfg.i[k].x_id && g_cfg.cx >= g_cfg.i[k].r.right - cfg_px(24)) id = g_cfg.i[k].x_id; /* o x do chip */
    if (g_cfg.i[k].tipo == CF_BOTAO) {
        DestroyWindow(g_cfg.wnd);
        executar_comando(id, pt);
        return;
    }
    if (id >= IDM_ABA0 && id < IDM_ABA0 + N_ABAS) g_cfg.aba = id - IDM_ABA0;
    else if (id >= IDM_ALVO0 && id <= IDM_ALVO0 + MAX_EXTRA) g_cfg.alvo = id - IDM_ALVO0;
    else {
        int livre = 0;
        for (int s = MAX_EXTRA; s >= 1; s--) if (g_cfg.extra[s] == -1) livre = s;
        executar_comando(id, pt);
        if (id == IDM_ADD_PET && livre && extra_vivo(livre)) g_cfg.alvo = livre; /* o novo já vem selecionado */
    }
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
    case WM_LBUTTONUP:
        g_cfg.foco = -1;
        g_cfg.cx = (short)LOWORD(l);
        cfg_clicar(cfg_item_em((short)LOWORD(l), (short)HIWORD(l)));
        g_cfg.cx = -1;
        return 0;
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
        free(g_cfg.prev);
        g_cfg.prev = NULL;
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
    g_cfg.prev = calloc((size_t)CFG_NPREV * CFG_PREV * CFG_PREV, sizeof *g_cfg.prev); /* sem ele a grade fica só com texto */
    memset(g_cfg.prev_ok, 0, sizeof g_cfg.prev_ok);
    GetCursorPos(&g_cfg.pt);
    Ret corpo = { (int)g_pet.x, (int)g_pet.y - g_alto, (int)g_pet.x + g_pet.w, (int)g_pet.y + g_pet.h };
    Ret tela = tela_do_ponto(bandeja ? g_cfg.pt : (POINT){ (corpo.l + corpo.r) / 2, (corpo.t + corpo.b) / 2 });
    g_cfg.alvo = 0;
    g_cfg.aba = ABA_PET;
    g_cfg.cx = -1;
    g_cfg.ultima[0] = 0;
    g_cfg.alt_dpi = 0;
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

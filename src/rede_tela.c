/* Pets em dupla, vizinhos (os pets desta tela) e o jogo da bombinha: janelas, timers e mensagens.
   Incluído pelo main.c, no meio dele: usa os static de lá e não compila sozinho. */

/* ---------- pets em dupla (docs/rede.md) ---------- */

typedef struct {
    int ativo, presente, bicho, acao, dir, tick;
    float x, y, alvo_x, alvo_y; /* x do canto esquerdo, y dos pés */
    unsigned ultimo_ms;
    unsigned long long desenhado; /* o que já está na janela, pra não redesenhar à toa */
    RedePeer peer;
    HWND wnd;
} Remoto;

DO_PET Remoto g_remoto[REDE_MAX_PEERS];
DO_PET RedeConvite g_rede_convite; /* o segredo da sala fica só aqui, na memória */
DO_PET int g_rede_slot = -1, g_rede_ligada, g_rede_dono_bola = -1, g_rede_bola_ocioso;
DO_PET unsigned g_rede_seq;
static void jogo_parar(void);

#define REDE_SUMIU_MS 10000

static Ret rede_area(void) {
    POINT origem = { 0, 0 };
    return tela_do_ponto(origem); /* sempre a principal: é nela que o pet do colega aparece */
}

static int limitar(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

static void remoto_esconder(Remoto *r) {
    if (r->wnd) { DestroyWindow(r->wnd); r->wnd = NULL; }
    r->ativo = 0;
    r->desenhado = 0;
}

static void remoto_limpar(int slot) {
    remoto_esconder(&g_remoto[slot]);
    memset(&g_remoto[slot], 0, sizeof g_remoto[slot]);
    rede_peer_init(&g_remoto[slot].peer);
}

static void rede_desligar_cliente(void) {
    rede_cli_fechar();
    KillTimer(g_wnd, ID_REDE);
    for (int i = 0; i < REDE_MAX_PEERS; i++) remoto_limpar(i);
    g_rede_slot = -1;
    g_rede_ligada = 0;
    g_rede_dono_bola = -1;
}

static void rede_desligar(void) {
    jogo_parar();
    rede_desligar_cliente();
    rede_srv_parar();
}

static int rede_ligar(const RedeConvite *c) {
    rede_desligar_cliente();
    g_rede_convite = *c;
    if (!rede_cli_conectar(c, g_wnd, WM_REDE)) return 0;
    g_rede_ligada = 1;
    SetTimer(g_wnd, ID_REDE, 66, NULL);
    return 1;
}

static int rede_alguem_presente(void) {
    for (int i = 0; i < REDE_MAX_PEERS; i++)
        if (g_remoto[i].presente) return 1;
    return 0;
}

/* ---------- vizinhos: os pets desta tela (o principal e os extras) se enxergam por aqui ---------- */

typedef struct { volatile LONG ms, cx, pes, ativo, caca, alvo, toques, w, h, hits, hit_x, hit_dir, bola; } Viz;
/* a bola única entre os pets locais: o dono (quem chutou ou pegou por último) simula e publica; os outros copiam */
typedef struct { volatile LONG dono, seq, x, y, vx, vy, est, ms; } BolaViz;
DO_PET BolaViz *g_vbola;
DO_PET LONG g_vbola_visto;
#define N_VIZ (MAX_EXTRA + 1)
static Viz g_viz_todos[N_VIZ]; /* de todas as threads: cada uma só escreve na sua linha, campo a campo */
static BolaViz g_vbola_todos;
DO_PET Viz *g_viz;      /* 0 = principal; o resto, os extras. NULL no simulador */
DO_PET LONG g_viz_toques[N_VIZ], g_viz_hits[N_VIZ];

static void vizinhos_iniciar(void) {
    g_viz = g_viz_todos;
    g_vbola = &g_vbola_todos;
    for (int i = 0; i < N_VIZ; i++) { g_viz_toques[i] = g_viz[i].toques; g_viz_hits[i] = g_viz[i].hits; }
}

static void vizinhos_sair(void) {
    if (g_viz) g_viz[g_extra].ativo = 0;
}

/* vizinho vivo, no mesmo nível de chão, o mais perto; -1 se não há */
static int vizinho_mais_perto(DWORD agora, float meu_x, LONG meu_pes) {
    int melhor = -1;
    float dmin = 1e9f;
    for (int i = 0; i < N_VIZ; i++) {
        const Viz *v = &g_viz[i];
        if (i == g_extra || !v->ativo || agora - (DWORD)v->ms > 3000) continue;
        LONG dy = v->pes - meu_pes;
        if ((dy < 0 ? -dy : dy) > g_pet.h) continue;
        float d = v->cx - meu_x;
        if (d < 0) d = -d;
        if (d < dmin) { dmin = d; melhor = i; }
    }
    return melhor;
}

static void bola_publicar(void) {
    g_vbola->x = (LONG)g_bola.x;
    g_vbola->y = (LONG)g_bola.y;
    g_vbola->vx = (LONG)(g_bola.vx * 1000);
    g_vbola->vy = (LONG)(g_bola.vy * 1000);
    g_vbola->est = g_bola.est;
    g_vbola->ms = (LONG)GetTickCount();
    g_vbola->seq++;
}

/* chutei ou peguei a bola: ela passa a ser minha, e já publico pra ninguém sobrescrever */
static void bola_local_tocada(void) {
    if (!g_vbola || !g_wbola) return;
    g_vbola->dono = g_extra;
    bola_publicar();
}

static void bola_local_tick(void) {
    if (!g_vbola || !g_wbola || rede_alguem_presente()) return;
    DWORD agora = GetTickCount();
    LONG d = g_vbola->dono;
    int valido = d >= 0 && d < N_VIZ && g_viz[d].ativo && g_viz[d].bola && agora - (DWORD)g_viz[d].ms <= 3000;
    if (!valido) g_vbola->dono = d = g_extra;
    if (d == g_extra) { bola_publicar(); return; }
    if (g_vbola->seq == g_vbola_visto || (g_mouse.ativo && g_mouse.na_bola)) return;
    g_vbola_visto = g_vbola->seq;
    g_bola.x = (float)g_vbola->x;
    g_bola.y = (float)g_vbola->y;
    g_bola.vx = g_vbola->vx / 1000.0f;
    g_bola.vy = g_vbola->vy / 1000.0f;
    g_bola.est = g_vbola->est == BOLA_PEGA || g_vbola->est == BOLA_NA_MAO ? BOLA_PEGA
               : g_bola.vx == 0 && g_bola.vy == 0 ? BOLA_PARADA : BOLA_MOVENDO;
    render_bola();
    if (g_bola.est == BOLA_MOVENDO) ligar_rapido();
}

/* x do corpo do primeiro vizinho que a linha y encontra à frente de xi; -1 se nenhum */
static int raio_encontra_pet(int lado, int xi, int y) {
    if (!g_viz) return -1;
    DWORD agora = GetTickCount();
    int achado = -1, melhor = 1 << 30;
    for (int i = 0; i < N_VIZ; i++) {
        const Viz *v = &g_viz[i];
        if (i == g_extra || !v->ativo || agora - (DWORD)v->ms > 3000) continue;
        int esq = v->cx - v->w / 2, dir = v->cx + v->w / 2;
        if (y < v->pes - v->h || y > v->pes) continue;
        int e;
        if (lado > 0) { if (dir <= xi) continue; e = esq > xi ? esq : xi; }
        else { if (esq >= xi) continue; e = dir < xi ? dir : xi; }
        int d = e > xi ? e - xi : xi - e;
        if (d < melhor) { melhor = d; achado = e; }
    }
    return achado;
}

static void vizinhos_tick(void) {
    if (!g_viz || g_extra < 0) return;
    DWORD agora = GetTickCount();
    float meu_x = g_pet.x + g_pet.w / 2.0f;
    LONG meu_pes = (LONG)(g_pet.y + g_pet.h);
    int perto = vizinho_mais_perto(agora, meu_x, meu_pes), rede = rede_alguem_presente();
    if (!rede) {
        g_pet.pega_pega = perto >= 0;
        g_pet.amigo = perto >= 0;
        if (perto >= 0) g_pet.amigo_x = (float)g_viz[perto].cx;
    }
    for (int i = 0; i < N_VIZ && !rede; i++) {
        const Viz *v = &g_viz[i];
        if (i == g_extra || !v->ativo || agora - (DWORD)v->ms > 3000) continue;
        float d = v->cx - meu_x;
        if (d < 0) d = -d;
        if (v->caca && v->alvo == g_extra && d <= 10 * g_pet.w) {
            g_pet.amigo = 1;
            g_pet.amigo_x = (float)v->cx;
            if (pet_fugir(&g_pet)) ligar_rapido();
        }
        if (v->toques != g_viz_toques[i]) { /* o vizinho me alcançou: agora o pegador sou eu */
            g_viz_toques[i] = v->toques;
            if (d <= 2 * g_pet.w) {
                g_pet.amigo = 1;
                g_pet.amigo_x = (float)v->cx;
                if (pet_cacar(&g_pet)) ligar_rapido();
            }
        }
    }
    /* o raio de outro pet chegou onde estou: voo pra trás */
    for (int i = 0; i < N_VIZ; i++) {
        const Viz *v = &g_viz[i];
        if (v->hits == g_viz_hits[i]) continue;
        g_viz_hits[i] = v->hits;
        float d = v->hit_x - meu_x;
        if (i != g_extra && (d < 0 ? -d : d) <= g_pet.w && !g_pet.desligado && g_pet.est != E_PEGO) {
            pet_soltar(&g_pet, &g_telas, (float)v->hit_dir * 9, -7);
            ligar_rapido();
        }
    }
    Viz *m = &g_viz[g_extra];
    if (pet_raio_acertou(&g_pet)) { m->hit_x = g_pet.raio.acerto_x; m->hit_dir = g_pet.raio.lado; m->hits++; }
    m->w = g_pet.w;
    m->h = g_pet.h;
    m->bola = g_wbola != NULL;
    m->cx = (LONG)meu_x;
    m->pes = meu_pes;
    m->caca = pet_cacando(&g_pet);
    m->alvo = perto;
    if (g_pet.pegou) { g_pet.pegou = 0; m->toques++; }
    m->ativo = g_ligado && !g_pet.desligado;
    m->ms = (LONG)agora;
    bola_local_tick();
}

static void rede_enviar_estado(void) {
    POINT centro = { (LONG)g_pet.x + g_pet.w / 2, (LONG)g_pet.y + g_pet.h / 2 };
    Ret t = tela_do_ponto(centro);
    int w = t.r - t.l, h = t.b - t.t;
    if (w <= 0 || h <= 0 || g_rede_slot < 0) return; /* sem slot o relay ainda não me deu lugar na sala */
    RedeMsg m = { .tipo = REDE_ESTADO, .slot = g_rede_slot, .bicho = g_bicho, .acao = rede_acao_do_estado(g_pet.est),
                  .seq = ++g_rede_seq, .ts_ms = GetTickCount() };
    m.x_rel = limitar((int)((g_pet.x + g_pet.w / 2 - t.l) * (float)REDE_REL_MAX / w), 0, REDE_REL_MAX);
    m.y_rel = limitar((int)((g_pet.y + g_pet.h - t.t) * (float)REDE_REL_MAX / h), 0, REDE_REL_MAX);
    unsigned char b[REDE_TAM_MSG], pacote[REDE_TAM_PACOTE];
    if (!rede_codificar(&m, b)) return;
    rede_selar(&g_rede_convite, b, pacote);
    rede_cli_enviar(pacote);
}

static void rede_estado_recebido(int slot, const RedeMsg *m) {
    Remoto *r = &g_remoto[slot];
    Ret a = rede_area();
    float largura = (float)(SPR_W * g_esc);
    int no_ar = m->acao == RA_PEGO || m->acao == RA_NO_AR;
    float ax = a.l + m->x_rel * (float)(a.r - a.l) / REDE_REL_MAX - largura / 2;
    /* parado, andando e afins: o chão da minha tela; no ar, a altura que ele mandou */
    float ay = no_ar ? a.t + m->y_rel * (float)(a.b - a.t) / REDE_REL_MAX : (float)a.b;
    if (!r->ativo) { r->x = ax; r->y = ay; r->dir = 1; }
    else if (ax > r->alvo_x + 1) r->dir = 1;
    else if (ax < r->alvo_x - 1) r->dir = -1;
    r->ativo = r->presente = 1;
    r->bicho = m->bicho;
    r->acao = m->acao;
    r->alvo_x = ax;
    r->alvo_y = ay;
    r->ultimo_ms = GetTickCount();
}

/* dono da bola: quem chutou ou pegou por último; sem ninguém, o menor slot da sala. Só o dono transmite. */
static int rede_dono_bola(void) {
    if (g_rede_dono_bola == g_rede_slot) return g_rede_slot;
    if (g_rede_dono_bola >= 0 && g_remoto[g_rede_dono_bola].presente) return g_rede_dono_bola;
    int menor = g_rede_slot;
    for (int i = 0; i < REDE_MAX_PEERS; i++)
        if (g_remoto[i].presente && i < menor) menor = i;
    return menor;
}

static void rede_enviar_bola(void) {
    if (!g_wbola || g_rede_slot < 0 || !rede_alguem_presente()) return;
    POINT c = { (LONG)g_bola.x + g_bola.d / 2, (LONG)g_bola.y + g_bola.d / 2 };
    Ret t = tela_do_ponto(c);
    int w = t.r - t.l, h = t.b - t.t;
    if (w <= 0 || h <= 0) return;
    RedeMsg m = { .tipo = REDE_BOLA, .slot = g_rede_slot, .acao = g_bola.est == BOLA_PEGA || g_bola.est == BOLA_NA_MAO ? RA_PEGO : RA_PARADO,
                  .seq = ++g_rede_seq, .ts_ms = GetTickCount() };
    m.x_rel = limitar((int)((c.x - t.l) * (float)REDE_REL_MAX / w), 0, REDE_REL_MAX);
    m.y_rel = limitar((int)((c.y - t.t) * (float)REDE_REL_MAX / h), 0, REDE_REL_MAX);
    m.vx = rede_vel_codificar(g_bola.vx, g_bola.d);
    m.vy = rede_vel_codificar(g_bola.vy, g_bola.d);
    unsigned char b[REDE_TAM_MSG], pacote[REDE_TAM_PACOTE];
    if (!rede_codificar(&m, b)) return;
    rede_selar(&g_rede_convite, b, pacote);
    rede_cli_enviar(pacote);
}

static void rede_bola_tocada(void) {
    bola_local_tocada();
    if (!g_rede_ligada || g_rede_slot < 0) return;
    g_rede_dono_bola = g_rede_slot;
    rede_enviar_bola();
}

/* a bola de quem transmite vira a minha; a física local só preenche o espaço entre uma mensagem e outra */
static void rede_bola_recebida(int slot, const RedeMsg *m) {
    if (!g_wbola || (g_mouse.ativo && g_mouse.na_bola)) return;
    Ret a = rede_area();
    g_bola.x = a.l + m->x_rel * (float)(a.r - a.l) / REDE_REL_MAX - g_bola.d / 2.0f;
    g_bola.y = a.t + m->y_rel * (float)(a.b - a.t) / REDE_REL_MAX - g_bola.d / 2.0f;
    g_bola.vx = rede_vel_decodificar(m->vx, g_bola.d);
    g_bola.vy = rede_vel_decodificar(m->vy, g_bola.d);
    g_bola.est = m->acao == RA_PEGO ? BOLA_PEGA : (m->vx == 0 && m->vy == 0 ? BOLA_PARADA : BOLA_MOVENDO);
    g_rede_dono_bola = slot;
    render_bola();
    ligar_rapido();
}

/* ---------- bombinha (docs/rede.md) ---------- */

DO_PET Jogo g_jogo;
DO_PET HWND g_wjogo;
DO_PET HDC g_jogo_dc;
DO_PET HBITMAP g_jogo_dib, g_jogo_orig;
DO_PET unsigned *g_jogo_px;
DO_PET int g_jogo_w, g_jogo_h, g_vento, g_bomba_voando, g_bomba_minha, g_expl_t, g_mira_ativa, g_n_trilha;
DO_PET Bomba g_bomba;
DO_PET POINT g_expl, g_mira_fim, g_trilha[14];
DO_PET ULONGLONG g_tonto_ate;

/* modo solo: o "colega" é um robô local, sem rede */
#define EXPL_N 26
typedef struct { float x, y, vx, vy; } Faisca;
DO_PET Faisca g_faisca[18];
DO_PET unsigned g_expl_seed;
DO_PET int g_solo, g_placar_eu, g_placar_bot, g_bot_x_rel;
DO_PET Remoto g_bot;
DO_PET ULONGLONG g_bot_atira_em, g_bot_acorda_em;

static int jogo_ha_oponente(void) { return g_solo || rede_alguem_presente(); }
static void render_remoto(Remoto *r);

static void jogo_timer(void) { SetTimer(g_wnd, ID_JOGO, 33, NULL); }

/* posição do meu pet em fração da tela onde ele está, igual à que vai no estado */
static int pet_rel(int *x, int *y) {
    POINT centro = { (LONG)g_pet.x + g_pet.w / 2, (LONG)g_pet.y + g_pet.h / 2 };
    Ret t = tela_do_ponto(centro);
    int w = t.r - t.l, h = t.b - t.t;
    if (w <= 0 || h <= 0) return 0;
    *x = limitar((int)((g_pet.x + g_pet.w / 2 - t.l) * (float)REDE_REL_MAX / w), 0, REDE_REL_MAX);
    *y = limitar((int)((g_pet.y + g_pet.h - t.t) * (float)REDE_REL_MAX / h), 0, REDE_REL_MAX);
    return 1;
}

/* o arco é sempre desenhado na tela principal, que é onde o boneco do colega aparece */
static POINT rel_para_tela(float x, float y) {
    POINT p = { limitar((int)x, 0, BOMBA_REL) * (LONG)g_jogo_w / BOMBA_REL, limitar((int)y, 0, BOMBA_REL) * (LONG)g_jogo_h / BOMBA_REL };
    return p;
}

static void j_disco(int cx, int cy, int r, unsigned c) {
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) {
            int x = cx + dx, y = cy + dy;
            if (dx * dx + dy * dy <= r * r && x >= 0 && y >= 0 && x < g_jogo_w && y < g_jogo_h) g_jogo_px[y * g_jogo_w + x] = c;
        }
}

static unsigned premult(unsigned rgb, int a) {
    if (a > 255) a = 255;
    unsigned r = (rgb >> 16 & 255) * (unsigned)a / 255, g = (rgb >> 8 & 255) * (unsigned)a / 255, b = (rgb & 255) * (unsigned)a / 255;
    return (unsigned)a << 24 | r << 16 | g << 8 | b;
}

static void j_disco_a(int cx, int cy, int r, unsigned rgb, int a) {
    if (a > 0) j_disco(cx, cy, r, premult(rgb, a));
}

static void j_anel(int cx, int cy, int r, int esp, unsigned rgb, int a) {
    if (a <= 0) return;
    unsigned c = premult(rgb, a);
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) {
            int d2 = dx * dx + dy * dy, x = cx + dx, y = cy + dy, in = (r - esp) * (r - esp);
            if (d2 <= r * r && d2 >= in && x >= 0 && y >= 0 && x < g_jogo_w && y < g_jogo_h) g_jogo_px[y * g_jogo_w + x] = c;
        }
}

static void j_pontilhado(POINT a, POINT b, unsigned c) {
    float dx = (float)(b.x - a.x), dy = (float)(b.y - a.y), n = sqrtf(dx * dx + dy * dy);
    int passos = (int)(n / 14);
    for (int i = 0; i <= passos; i++) j_disco(a.x + (int)(dx * i / (passos ? passos : 1)), a.y + (int)(dy * i / (passos ? passos : 1)), 3, c);
}

static void j_painel(const WCHAR *txt) {
    SIZE t;
    HGDIOBJ antiga = SelectObject(g_jogo_dc, g_fonte);
    GetTextExtentPoint32W(g_jogo_dc, txt, lstrlenW(txt), &t);
    int pad = 10, bw = t.cx + pad * 2, bh = t.cy + pad, x = (g_jogo_w - bw) / 2, y = 6;
    for (int j = 0; j < bh; j++)
        for (int i = 0; i < bw; i++) {
            int borda = i == 0 || j == 0 || i == bw - 1 || j == bh - 1;
            if (x + i >= 0 && x + i < g_jogo_w && y + j < g_jogo_h) g_jogo_px[(y + j) * g_jogo_w + x + i] = borda ? 0xFFFFC800u : 0xFF2B1D17u;
        }
    SetBkMode(g_jogo_dc, TRANSPARENT);
    SetTextColor(g_jogo_dc, RGB(0xFF, 0xF0, 0xC8));
    TextOutW(g_jogo_dc, x + pad, y + pad / 2, txt, lstrlenW(txt));
    SelectObject(g_jogo_dc, antiga);
    /* o GDI zera o alpha do que escreve: o painel inteiro é opaco */
    for (int j = 0; j < bh; j++)
        for (int i = 0; i < bw; i++)
            if (x + i >= 0 && x + i < g_jogo_w && y + j < g_jogo_h) g_jogo_px[(y + j) * g_jogo_w + x + i] |= 0xFF000000u;
}

static void render_jogo(void) {
    if (!g_wjogo || !g_jogo_px) return;
    memset(g_jogo_px, 0, (size_t)g_jogo_w * g_jogo_h * 4);
    Ret a = rede_area();
    WCHAR txt[120];
    int kmh = (g_vento < 0 ? -g_vento : g_vento) * 3;
    if (g_solo) {
        if (jogo_posso_atirar(&g_jogo, GetTickCount()))
            wsprintfW(txt, L"Solo: sua vez! Arraste a partir do pet   |   Vento %d km/h %s   |   Voc\x00ea %d x %d Rob\x00f4", kmh, g_vento > 0 ? L">>" : g_vento < 0 ? L"<<" : L"", g_placar_eu, g_placar_bot);
        else wsprintfW(txt, L"Solo: vez do rob\x00f4   |   Voc\x00ea %d x %d Rob\x00f4", g_placar_eu, g_placar_bot);
    } else if (!rede_alguem_presente()) lstrcpyW(txt, L"Bombinha: esperando o colega entrar");
    else if (jogo_posso_atirar(&g_jogo, GetTickCount()))
        wsprintfW(txt, L"Bombinha: sua vez! Arraste a partir do pet   |   Vento %d km/h %s", kmh, g_vento > 0 ? L">>" : g_vento < 0 ? L"<<" : L"");
    else lstrcpyW(txt, L"Bombinha: vez do colega");
    j_painel(txt);

    int r = g_esc * 2 < 6 ? 6 : g_esc * 2;
    for (int i = 0; i < g_n_trilha; i++) j_disco(g_trilha[i].x, g_trilha[i].y, 2 + i / 3, 0xFF8A8A8Au);
    if (g_bomba_voando) {
        POINT p = rel_para_tela(g_bomba.x, g_bomba.y);
        int rb = r * 5 / 2; /* a bomba é bem maior que a base da explosão */
        j_disco(p.x, p.y, rb + 5, 0xFF101010u);  /* anel escuro por fora: o claro some em fundo claro */
        j_disco(p.x, p.y, rb + 3, 0xFFE8E8E8u);  /* anel claro: o corpo escuro some em fundo escuro */
        j_disco(p.x, p.y, rb, 0xFF1E1E1Eu);
        j_disco(p.x - rb / 3, p.y - rb / 3, rb / 3 + 1, 0xFF8A8A8Au);
        j_disco(p.x + rb * 2 / 3, p.y - rb - 3, 6, 0xFFFFA000u);
        j_disco(p.x + rb * 2 / 3, p.y - rb - 3, 3, 0xFFFFF0A0u);
    }
    if (g_expl_t > 0) {
        int k = EXPL_N - g_expl_t, R = r * 8, cx = g_expl.x, cy = g_expl.y;
        float cresce = k < 10 ? k / 10.0f : (EXPL_N - k) / (float)(EXPL_N - 10);
        for (int i = 0; i < 5 && k >= 6; i++) { /* fumaça sobe e some */
            int sobe = k - 6;
            j_disco_a(cx + (i - 2) * R / 4, cy - sobe * r / 2 - i * r / 2, R / 3 + sobe, 0x505050, 170 - sobe * 8);
        }
        unsigned sd = g_expl_seed;
        for (int i = 0; i < 9; i++) { /* bola de fogo irregular */
            sd = sd * 1103515245u + 12345u;
            float ang = i * 0.698f + (sd >> 16 & 255) / 255.0f * 0.5f, v = 0.7f + (sd >> 24 & 127) / 127.0f * 0.6f;
            int lr = (int)(R * 0.5f * cresce * v) + 2;
            int lx = cx + (int)(cosf(ang) * lr), ly = cy + (int)(sinf(ang) * lr);
            j_disco_a(lx, ly, lr, 0xFF4A00, 255);
            j_disco_a(lx, ly, lr * 2 / 3, 0xFF9A00, 255);
        }
        j_disco_a(cx, cy, (int)(R * 0.55f * cresce) + 2, 0xFFD040, 255);
        j_disco_a(cx, cy, (int)(R * 0.3f * cresce), 0xFFF6C8, 255);
        if (k < 4) j_disco_a(cx, cy, R * (k + 1) / 3, 0xFFFFFF, 255); /* clarão do começo */
        if (k < 14) j_anel(cx, cy, k * R / 7 + 4, 4, 0xFFE0A0, 210 - k * 15); /* onda de choque */
        for (int i = 0; i < 18 && k < 22; i++) /* faíscas com gravidade */
            j_disco_a((int)(g_faisca[i].x + g_faisca[i].vx * k), (int)(g_faisca[i].y + g_faisca[i].vy * k + 0.2f * k * k), 3, k < 11 ? 0xFFE000 : 0xFF7A00, 255 - k * 8);
    }
    if (g_mira_ativa) {
        POINT de = { (LONG)g_pet.x + g_pet.w / 2 - a.l, (LONG)g_pet.y + g_pet.h / 2 - a.t }, ate = { g_mira_fim.x - a.l, g_mira_fim.y - a.t };
        j_pontilhado(de, ate, 0xFFFF3B3Bu);
        j_disco(ate.x, ate.y, 8, 0xFFFF3B3Bu);
    }
    if (g_tonto_ate) {
        float ang = GetTickCount() / 120.0f;
        for (int k = 0; k < 3; k++)
            j_disco((int)(g_pet.x + g_pet.w / 2 - a.l + cosf(ang + k * 2.094f) * g_pet.w / 2), (int)(g_pet.y - a.t + sinf(ang + k * 2.094f) * 10), 4, 0xFFFFE000u);
    }
    POINT pos = { a.l, a.t }, zero = { 0, 0 };
    SIZE tam = { g_jogo_w, g_jogo_h };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_wjogo, NULL, &pos, &tam, g_jogo_dc, &zero, 0, &bf, ULW_ALPHA);
    if (!IsWindowVisible(g_wjogo)) ShowWindow(g_wjogo, SW_SHOWNOACTIVATE);
}

static int jogo_janela(void) {
    if (g_wjogo) return 1;
    Ret a = rede_area();
    g_jogo_w = a.r - a.l;
    g_jogo_h = a.b - a.t;
    if (g_jogo_w <= 0 || g_jogo_h <= 0) return 0;
    if (!g_jogo_dc) g_jogo_dc = CreateCompatibleDC(NULL);
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = g_jogo_w;
    bi.bmiHeader.biHeight = -g_jogo_h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    g_jogo_dib = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&g_jogo_px, NULL, 0);
    if (!g_jogo_dib) { g_jogo_px = NULL; return 0; }
    g_jogo_orig = SelectObject(g_jogo_dc, g_jogo_dib);
    g_wjogo = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                              L"pixel-pet-bola", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (!g_wjogo) {
        SelectObject(g_jogo_dc, g_jogo_orig);
        DeleteObject(g_jogo_dib);
        g_jogo_dib = NULL;
        g_jogo_px = NULL;
        return 0;
    }
    return 1;
}

static void jogo_soltar(void) {
    if (g_wjogo) DestroyWindow(g_wjogo);
    g_wjogo = NULL;
    dib_soltar(&g_jogo_dc, &g_jogo_dib, g_jogo_orig);
    g_jogo_px = NULL;
}

static void jogo_parar(void) {
    if (g_tonto_ate) { g_tonto_ate = 0; g_dormiu_manual = 0; pet_acordar(&g_pet); }
    if (g_mira_ativa) { g_mira_ativa = 0; ReleaseCapture(); }
    memset(&g_jogo, 0, sizeof g_jogo);
    g_bomba_voando = g_expl_t = g_n_trilha = 0;
    KillTimer(g_wnd, ID_JOGO);
    KillTimer(g_wnd, ID_SOLO);
    remoto_esconder(&g_bot);
    memset(&g_bot, 0, sizeof g_bot);
    g_solo = g_placar_eu = g_placar_bot = 0;
    g_bot_atira_em = g_bot_acorda_em = 0;
    if (g_wjogo) {
        DestroyWindow(g_wjogo);
        g_wjogo = NULL;
        SelectObject(g_jogo_dc, g_jogo_orig);
        DeleteObject(g_jogo_dib);
        g_jogo_dib = NULL;
        g_jogo_px = NULL;
    }
}

static void jogo_alternar(void) {
    if (g_jogo.ativo && !g_solo) { jogo_parar(); render(); return; }
    jogo_parar(); /* sai do solo, se estiver nele */
    if (!jogo_janela()) return;
    jogo_iniciar(&g_jogo);
    g_vento = bomba_vento_sortear(rnd);
    render_jogo();
}

/* acerto no meu pet: o PC do alvo é quem decide, então só aqui ele fica tonto */
static void jogo_tonto(void) {
    g_tonto_ate = GetTickCount64() + 3000;
    g_dormiu_manual = 1;
    pet_dormir(&g_pet);
    render();
    ligar_rapido();
    jogo_timer();
}

static void jogo_explodir(POINT c) {
    int r = g_esc * 2 < 6 ? 6 : g_esc * 2;
    if (c.y > g_jogo_h - r * 7) c.y = g_jogo_h - r * 7; /* no chão, sobe um pouco pra bola de fogo caber */
    g_expl = c;
    g_expl_t = EXPL_N;
    g_expl_seed = GetTickCount() * 2654435761u;
    for (int i = 0; i < 18; i++) {
        float ang = (rnd() % 628) / 100.0f, v = (3 + rnd() % 9) * g_esc / 3.0f;
        g_faisca[i] = (Faisca){ (float)c.x, (float)c.y, cosf(ang) * v, sinf(ang) * v - g_esc };
    }
}

/* só pra desenhar: o meu tiro termina onde o boneco do colega está, mesmo que ele decida diferente */
static int bomba_acerta_remoto(const Remoto *r) {
    Ret a = rede_area();
    int w = a.r - a.l, h = a.b - a.t;
    if (!r->ativo || w <= 0 || h <= 0) return 0;
    int x = (int)((r->x + SPR_W * g_esc / 2.0f - a.l) * BOMBA_REL / w);
    int y = (int)((r->y - a.t) * (float)BOMBA_REL / h);
    return bomba_acertou(&g_bomba, x, y);
}

static int bomba_no_fantasma(void) {
    for (int i = 0; i < REDE_MAX_PEERS; i++)
        if (bomba_acerta_remoto(&g_remoto[i])) return 1;
    return g_solo && bomba_acerta_remoto(&g_bot);
}

static void solo_fim_do_voo(int acertou) {
    ULONGLONG agora = GetTickCount64();
    if (g_bomba_minha) {
        if (acertou) { g_placar_eu++; g_bot.acao = RA_DORMINDO; g_bot_acorda_em = agora + 3000; g_bot_atira_em = agora + 3800; }
        else g_bot_atira_em = agora + 1400;
    } else {
        if (acertou) g_placar_bot++;
        if (g_bot.acao != RA_DORMINDO) g_bot.acao = RA_PARADO;
        g_jogo.aguardando = 0;
        g_vento = bomba_vento_sortear(rnd); /* vento da minha próxima jogada */
    }
}

static void tick_jogo(void) {
    if (g_bomba_voando) {
        POINT p = rel_para_tela(g_bomba.x, g_bomba.y);
        if (g_n_trilha == 14) { memmove(g_trilha, g_trilha + 1, 13 * sizeof g_trilha[0]); g_n_trilha = 13; }
        g_trilha[g_n_trilha++] = p;
        int voando = bomba_tick(&g_bomba), mx, my;
        int acertou = g_bomba_minha ? bomba_no_fantasma() : (pet_rel(&mx, &my) && bomba_acertou(&g_bomba, mx, my));
        if (acertou || !voando) {
            g_bomba_voando = 0;
            g_n_trilha = 0;
            jogo_explodir(rel_para_tela(g_bomba.x, g_bomba.y));
            if (acertou && !g_bomba_minha) jogo_tonto();
            if (g_solo) solo_fim_do_voo(acertou);
        }
    }
    if (g_expl_t > 0) g_expl_t--;
    if (g_tonto_ate && GetTickCount64() >= g_tonto_ate) {
        g_tonto_ate = 0;
        g_dormiu_manual = 0;
        pet_acordar(&g_pet);
        render();
    }
    render_jogo();
    if (!g_bomba_voando && g_expl_t <= 0 && !g_mira_ativa && !g_tonto_ate) KillTimer(g_wnd, ID_JOGO);
}

static void jogo_disparar(int vx, int vy) {
    int x, y;
    if (!pet_rel(&x, &y)) return;
    if (!g_solo) { /* no solo não há ninguém pra avisar */
        if (g_rede_slot < 0) return;
        RedeMsg m = { .tipo = REDE_TIRO, .slot = g_rede_slot, .bicho = g_bicho, .acao = g_vento + BOMBA_VENTO_MAX, .x_rel = x, .y_rel = y,
                      .vx = vx, .vy = vy, .seq = ++g_rede_seq, .ts_ms = GetTickCount() };
        unsigned char b[REDE_TAM_MSG], pacote[REDE_TAM_PACOTE];
        if (!rede_codificar(&m, b)) return;
        rede_selar(&g_rede_convite, b, pacote);
        rede_cli_enviar(pacote);
    }
    jogo_atirei(&g_jogo, GetTickCount());
    bomba_iniciar(&g_bomba, x, y, vx, vy, g_vento);
    g_bomba_voando = 1;
    g_bomba_minha = 1;
    g_n_trilha = 0;
    jogo_timer();
}

static void bot_atirar(void) {
    int mx, my, vx, vy;
    if (!pet_rel(&mx, &my)) { g_jogo.aguardando = 0; return; }
    int vento = bomba_vento_sortear(rnd);
    bot_mirar(g_bot_x_rel, mx, vento, 3, rnd, &vx, &vy);
    bomba_iniciar(&g_bomba, g_bot_x_rel, BOMBA_REL, vx, vy, vento);
    g_bomba_voando = 1;
    g_bomba_minha = 0;
    g_n_trilha = 0;
    g_bot.acao = RA_CHUTANDO;
    jogo_timer();
}

static void solo_tick(void) {
    if (!g_solo) return;
    ULONGLONG agora = GetTickCount64();
    g_bot.tick++;
    if (g_bot_acorda_em && agora >= g_bot_acorda_em) { g_bot_acorda_em = 0; g_bot.acao = RA_PARADO; }
    if (g_bot_atira_em && agora >= g_bot_atira_em && !g_bomba_voando && !g_tonto_ate) { g_bot_atira_em = 0; bot_atirar(); }
    render_remoto(&g_bot);
}

static void solo_iniciar(void) {
    jogo_parar();
    if (!jogo_janela()) return;
    jogo_iniciar(&g_jogo);
    g_solo = 1;
    int mx = 5000, my;
    pet_rel(&mx, &my);
    g_bot_x_rel = 1500 + (int)(rnd() % 7000);
    if (g_bot_x_rel - mx < 2500 && mx - g_bot_x_rel < 2500) g_bot_x_rel = mx < 5000 ? 8000 : 2000; /* longe de mim */
    g_bot.ativo = g_bot.presente = 1;
    g_bot.bicho = (g_bicho + 1 + (int)(rnd() % (N_BICHOS - 1))) % N_BICHOS;
    g_bot.dir = g_bot_x_rel > mx ? -1 : 1;
    Ret a = rede_area();
    g_bot.x = a.l + g_bot_x_rel * (float)(a.r - a.l) / BOMBA_REL - SPR_W * g_esc / 2.0f;
    g_bot.y = (float)a.b;
    g_vento = bomba_vento_sortear(rnd);
    SetTimer(g_wnd, ID_SOLO, 100, NULL);
    render_remoto(&g_bot);
    render_jogo();
}


static void rede_tiro_recebido(int slot, const RedeMsg *m) {
    if (!g_jogo.ativo || g_solo || g_bomba_voando || !jogo_aceita_tiro(&g_jogo, slot, GetTickCount())) return;
    bomba_iniciar(&g_bomba, m->x_rel, m->y_rel, m->vx, m->vy, m->acao - BOMBA_VENTO_MAX);
    g_bomba_voando = 1;
    g_bomba_minha = 0;
    g_n_trilha = 0;
    g_vento = bomba_vento_sortear(rnd); /* vento da minha próxima jogada */
    jogo_timer();
}

static void rede_receber(const RedeEvento *ev) {
    switch (ev->tipo) {
    case REDE_EV_BEMVINDO: g_rede_slot = ev->slot; break;
    case REDE_EV_ENTROU:
        if (ev->slot != g_rede_slot) { remoto_limpar(ev->slot); g_remoto[ev->slot].presente = 1; jogo_colega_mudou(&g_jogo, ev->slot); }
        break;
    case REDE_EV_SAIU: remoto_limpar(ev->slot); jogo_colega_mudou(&g_jogo, ev->slot); break;
    case REDE_EV_CAIU: rede_desligar(); break;
    case REDE_EV_DADO: {
        RedeMsg m;
        unsigned char msg[REDE_TAM_MSG];
        Remoto *r = &g_remoto[ev->slot];
        /* selo primeiro: só quem tem o convite fala; e o slot de dentro tem que ser o que o relay diz */
        if (ev->slot == g_rede_slot || !rede_abrir(&g_rede_convite, ev->pacote, REDE_TAM_PACOTE, msg)
            || !rede_decodificar(msg, REDE_TAM_MSG, N_BICHOS, &m) || m.slot != ev->slot) break;
        if (!rede_peer_aceita(&r->peer, &m, GetTickCount())) break;
        if (m.tipo == REDE_ESTADO) rede_estado_recebido(ev->slot, &m);
        else if (m.tipo == REDE_BOLA) rede_bola_recebida(ev->slot, &m);
        else if (m.tipo == REDE_TIRO) rede_tiro_recebido(ev->slot, &m);
        break;
    }
    }
}

static void render_remoto(Remoto *r) {
    if (!g_px) return;
    const Bicho *b = &BICHOS[r->bicho];
    int t = r->tick / 3, pose = P_PARADO, idx = 0;
    switch (r->acao) {
    case RA_ANDANDO: case RA_CORRENDO: pose = P_ANDAR; idx = t; break;
    case RA_SENTADO: pose = P_SENTADO; break;
    case RA_DORMINDO: pose = P_DORMINDO; idx = t & 1; break;
    case RA_ACENANDO: pose = P_ACENO; idx = t % 2; break;
    case RA_CHUTANDO: pose = P_CHUTANDO; break;
    case RA_PEGO: pose = P_PEGO; idx = t; break;
    case RA_NO_AR: pose = P_CAINDO; break;
    case RA_DANCANDO: pose = P_OUVINDO; idx = t; break;
    }
    const char *const *q = b->pose[pose].q[idx % b->pose[pose].n];
    int px = (int)r->x - g_ml, py = (int)r->y - SPR_H * g_esc - g_mt, esp = r->dir < 0;
    int fase_z = r->acao == RA_DORMINDO ? t : 0;
    unsigned long long chave = ((unsigned long long)(size_t)q << 20) ^ ((unsigned long long)(unsigned)px << 40)
                               ^ ((unsigned long long)(unsigned)py << 8) ^ (unsigned)esp ^ ((unsigned)fase_z << 2) ^ 1ULL;
    if (r->wnd && chave == r->desenhado) return;

    if (!r->wnd) {
        r->wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                                 L"pixel-pet-bola", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
        if (!r->wnd) return;
        ShowWindow(r->wnd, SW_SHOWNOACTIVATE);
    }
    r->desenhado = chave;
    memset(g_px, 0, (size_t)g_ww * g_wh * 4);
    g_bicho_cor = r->bicho;
    int hd = hd_id_por_nome(b->nome);
    if (hd < 0 || !hd_desenhar(hd, pose, idx, 0, 0, esp, g_px, g_ww, g_wh, g_ml, g_mt, g_esc))
        desenhar_sprite(q, SPR_W, SPR_H, g_ml, g_mt, g_esc, esp, cor_pet);
    if (r->acao == RA_DORMINDO) {
        int s = (g_esc + 1) / 2;
        for (int k = 0; k < 2; k++) {
            int fase = (fase_z * 4 + k * 10) % 20;
            desenhar_sprite(SPR_LETRA_Z, Z_T, Z_T, g_ml + g_pet.w * 3 / 4 + fase * s / 2,
                            g_mt + 2 * g_esc - fase * g_esc * 3 / 4, s, 0, cor);
        }
    }
    g_bicho_cor = -1;
    POINT pos = { px, py }, zero = { 0, 0 };
    SIZE tam = { g_ww, g_wh };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(r->wnd, NULL, &pos, &tam, g_memdc, &zero, 0, &bf, ULW_ALPHA);
}

static void tick_rede(void) {
    unsigned agora = GetTickCount();
    if (rede_alguem_presente()) {
        rede_enviar_estado();
        /* bola parada só avisa de vez em quando, pra quem entrar depois a achar */
        if (g_wbola && rede_dono_bola() == g_rede_slot && (g_bola.est != BOLA_PARADA || ++g_rede_bola_ocioso >= 15)) {
            rede_enviar_bola();
            g_rede_bola_ocioso = 0;
        }
    }
    DO_PET int hud_tick;
    if (g_jogo.ativo && ++hud_tick >= 15) { hud_tick = 0; render_jogo(); } /* painel de turno e vento atualiza a cada 1 s */
    int tem_amigo = 0;
    float amigo_x = 0, melhor = 1e9f;
    for (int i = 0; i < REDE_MAX_PEERS; i++) {
        Remoto *r = &g_remoto[i];
        if (!r->ativo) continue;
        if (agora - r->ultimo_ms > REDE_SUMIU_MS) { remoto_esconder(r); continue; }
        r->x += (r->alvo_x - r->x) * 0.4f;
        r->y += (r->alvo_y - r->y) * 0.4f;
        r->tick++;
        render_remoto(r);
        float cx = r->x + g_pet.w / 2.0f, d = cx - (g_pet.x + g_pet.w / 2.0f);
        if (d < 0) d = -d;
        if (d < melhor) { melhor = d; amigo_x = cx; tem_amigo = 1; }
    }
    g_pet.amigo = tem_amigo;
    g_pet.amigo_x = amigo_x;
}

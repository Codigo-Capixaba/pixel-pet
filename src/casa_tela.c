/* Janela de casa: de vez em quando (ou por "Olhar a janela") aparece uma janela com cortinas no chão do pet, ele vai
   até ela e fica de costas olhando a foto de uma câmera. Geometria, fases e sorteio ficam no camera.c.
   Incluído pelo main.c, no meio dele: usa os static de lá (e do camera_tela.c) e não compila sozinho. */

#define CASA_PREPARO_MS  20000 /* a foto não chegou nesse tempo: tenta a próxima câmera */
#define CASA_SORTEIO_MS  20000 /* sorteada e o pet não decidiu nada nesse tempo (ocupado): fica pra próxima */
#define CASA_REPETE_MS   5000  /* na hora do sorteio sem condição: confere de novo */
#define CASA_PRESENTE_MS 120000 /* só aparece se alguém mexeu no PC há menos que isso */

enum { CASA_NADA, CASA_SORTEADA, CASA_PREPARANDO, CASA_ATIVA };
DO_PET struct {
    int estado;
    ULONGLONG desde;   /* quando entrou no estado; ativa, é o zero do relógio do evento */
    int falhas;        /* seguidas: o intervalo dobra */
    int manual;        /* pedida no menu: sem as condições do sorteio */
    HWND wnd;
    HDC dc, vdc;       /* a janela; a foto já reduzida pro vidro */
    HBITMAP dib, vdib;
    HGDIOBJ orig, vorig;
    unsigned *px, *vpx;
    CamGeo g;
    int x, y;
    int mandou, dentro; /* o pet já foi mandado pra lá; casa_passo em andamento (o render chama de volta) */
    float alvo;        /* centro do pet na chegada */
    CamEvento ev;
    int cam, rod;      /* a câmera deste evento; onde o rodízio do próximo começa */
    unsigned tentadas; /* as que falharam neste evento (bits 1 << câmera) */
} g_casa;

static int casa_ativa(void) { return g_casa.estado == CASA_ATIVA; }

static void casa_estado(int estado) {
    g_casa.estado = estado;
    g_casa.desde = GetTickCount64();
    SetTimer(g_wnd, ID_CASA, 1000, NULL);
}

/* o próximo sorteio; com a opção desligada, nenhum timer */
static void casa_agendar(void) {
    if (g_usar_janela && g_ligado && !g_extra) SetTimer(g_wnd, ID_CASA, (UINT)cam_intervalo_s(rnd(), g_casa.falhas) * 1000, NULL);
    else KillTimer(g_wnd, ID_CASA);
}

static void casa_tirar_pet(void) {
    if (g_pet.est != E_JANELA && !g_pet.indo_janela) return;
    pet_sair_janela(&g_pet);
    render();
    if (precisa_timer()) ligar_rapido();
    else agendar_lento();
}

/* acaba em qualquer fase e marca a próxima. falha: o intervalo dobra */
static void casa_fim(int falha) {
    if (g_casa.estado == CASA_NADA) return;
    g_casa.estado = CASA_NADA; /* antes de mexer no pet: o render dele não volta aqui */
    g_pet.janela_pode = g_pet.pediu_janela = 0;
    casa_tirar_pet();
    if (g_casa.wnd) DestroyWindow(g_casa.wnd);
    g_casa.wnd = NULL;
    dib_soltar(&g_casa.dc, &g_casa.dib, g_casa.orig);
    dib_soltar(&g_casa.vdc, &g_casa.vdib, g_casa.vorig);
    g_casa.px = g_casa.vpx = NULL;
    if (!g_casa.manual) g_casa.falhas = falha ? g_casa.falhas + 1 : 0;
    g_casa.manual = 0;
    casa_agendar();
}

/* reduz a foto uma vez só, e não a cada quadro das cortinas */
static void casa_vidro(void) {
    const FotoCam *fo = &g_fotos[g_casa.cam];
    int vw = g_casa.g.foto.r - g_casa.g.foto.l, vh = g_casa.g.foto.b - g_casa.g.foto.t;
    if (!fo->dib) return;
    if (!g_casa.vpx && !(g_casa.vpx = dib_nova(&g_casa.vdc, &g_casa.vdib, &g_casa.vorig, vw, vh))) return;
    SetStretchBltMode(g_casa.vdc, HALFTONE);
    SetBrushOrgEx(g_casa.vdc, 0, 0, NULL);
    StretchBlt(g_casa.vdc, 0, 0, vw, vh, fo->dc, 0, 0, fo->w, fo->h, SRCCOPY);
    GdiFlush();
}

static void casa_render(void) {
    if (!g_casa.wnd || !g_casa.px) return;
    const CamGeo *g = &g_casa.g;
    int w = g->w, c = g->cel, vw = g->vidro.r - g->vidro.l, e, d;
    memset(g_casa.px, 0, (size_t)w * g->h * 4);
    const Ret *rs[2] = { &g->moldura, &g->parapeito };
    for (int k = 0; k < 2; k++)
        for (int y = rs[k]->t; y < rs[k]->b; y++)
            for (int x = rs[k]->l; x < rs[k]->r; x++) {
                int borda = x < rs[k]->l + c || x >= rs[k]->r - c || y < rs[k]->t + c || y >= rs[k]->b - c;
                g_casa.px[y * w + x] = 0xFF000000u | (borda ? CAM_CONTORNO : CAM_MOLDURA);
            }
    if (g_casa.vpx) {
        BitBlt(g_casa.dc, g->foto.l, g->foto.t, g->foto.r - g->foto.l, g->foto.b - g->foto.t, g_casa.vdc, 0, 0, SRCCOPY);
        GdiFlush();
    }
    cam_cortinas(g, g_casa.ev.abertura, &e, &d);
    for (int y = g->vidro.t; y < g->vidro.b; y++)
        for (int i = 0; i < vw; i++) {
            unsigned *p = &g_casa.px[y * w + g->vidro.l + i];
            if (i < e) *p = cam_listra(i, c);
            else if (i >= vw - d) *p = cam_listra(vw - 1 - i, c);
            *p |= 0xFF000000u; /* o GDI deixa o alpha da foto em 0 */
        }
    POINT pos = { g_casa.x, g_casa.y }, zero = { 0, 0 };
    SIZE tam = { w, g->h };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, (BYTE)g_casa.ev.alpha, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_casa.wnd, NULL, &pos, &tam, g_casa.dc, &zero, 0, &bf, ULW_ALPHA);
}

static CamCtx casa_ctx(void) {
    LASTINPUTINFO li = { sizeof li, 0 };
    GetLastInputInfo(&li);
    return (CamCtx){ .ligada = g_usar_janela, .evento = g_casa.estado != CASA_NADA, .livre = 1, .oculto = !g_ligado,
                     .arrasto = g_mouse.ativo, .jogo = g_jogo.ativo || g_solo,
                     .presente = GetTickCount() - li.dwTime < CASA_PRESENTE_MS,
                     .tabua = g_pet.na_tabua, .escada = g_pet.escada.ativa };
}

/* quieto no chão: dá pra mandar ele até a janela */
static int casa_pet_livre(void) {
    const Pet *p = &g_pet;
    return !p->escada.ativa && !p->na_tabua && (p->est == E_PARADO || p->est == E_SENTADO || p->est == E_OUVINDO || p->est == E_TRABALHANDO);
}

/* um passo do evento: o pet chegou ou saiu, as fases andam, e o timer do próximo passo */
static void casa_passo(void) {
    if (g_casa.estado != CASA_ATIVA || g_casa.dentro) return;
    g_casa.dentro = 1;
    long long agora = (long long)(GetTickCount64() - g_casa.desde);
    int chegou = g_casa.mandou && g_pet.est == E_JANELA;
    int saiu = g_casa.mandou ? !chegou && !g_pet.indo_janela : !casa_pet_livre();
    int mudou = cam_ev_passo(&g_casa.ev, agora, chegou, saiu);
    if (!g_casa.mandou && g_casa.ev.fase == CAM_ABERTA) {
        g_casa.mandou = 1;
        if (pet_ir_janela(&g_pet, g_casa.alvo)) {
            render();
            ligar_rapido();
        } else cam_ev_passo(&g_casa.ev, agora, 0, 1);
    }
    if (g_casa.ev.fase >= CAM_FECHANDO) casa_tirar_pet();
    g_casa.dentro = 0;
    if (g_casa.ev.fase == CAM_INATIVO) { casa_fim(0); return; }
    if (mudou) casa_render();
    long long prazo = cam_ev_prazo(&g_casa.ev);
    UINT ms = cam_ev_precisa_timer(&g_casa.ev) ? 33 : prazo > agora ? (UINT)(prazo - agora) : 1;
    SetTimer(g_wnd, ID_CASA, ms, NULL);
}

/* o trecho de chão do pet: o fundo da área útil, ou o topo da janela onde ele está. 0 = nenhum dos dois */
static int casa_chao(int cx, int pes, Ret tela, int *l, int *r) {
    if (pes == tela.b) { *l = tela.l; *r = tela.r; return 1; }
    for (int i = 0; i < g_njanelas; i++) {
        const Ret *j = &g_janelas[i];
        if (j->t != pes || cx < j->l || cx >= j->r) continue;
        *l = j->l > tela.l ? j->l : tela.l;
        *r = j->r < tela.r ? j->r : tela.r;
        return *l < *r;
    }
    return 0;
}

/* a foto está aí: acha lugar e começa. Pet ocupado ou sem espaço, fica pra próxima */
static void casa_comecar(void) {
    Pet *p = &g_pet;
    CamCtx c = casa_ctx();
    c.evento = 0;
    if (g_casa.manual) pet_parar(p);
    if (!(g_casa.manual ? cam_pode_manual(&c) : cam_pode_sortear(&c)) || !casa_pet_livre()) {
        if (!g_casa.manual) casa_fim(0); /* pedida no menu, espera ele desocupar (tick_casa) */
        return;
    }
    /* o vidro na escala do pet, com pelo menos 1,6 pet de altura */
    int fw = CAM_FOTO_W * g_esc / 4, fh = CAM_FOTO_H * g_esc / 4;
    if (fh * 10 < p->h * 16) {
        fw = fw * p->h * 16 / (fh * 10);
        fh = p->h * 16 / 10;
    }
    CamGeo g = cam_janela_geo(fw, fh, g_esc);
    int cx = (int)p->x + p->w / 2, pes = (int)p->y + p->h, l, r, x, alvo;
    Ret tela = tela_do_ponto((POINT){ cx, pes - 1 });
    int topo = pes - p->h / 2 - g.pes_y; /* o parapeito na metade do pet, que fica de pé na frente */
    if (!casa_chao(cx, pes, tela, &l, &r) || topo < tela.t || !cam_posicionar(cx, p->w, &g, l, r, &x, &alvo)) {
        casa_fim(0);
        return;
    }
    g_casa.wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                                 L"pixel-pet-casa", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
    g_casa.px = g_casa.wnd ? dib_nova(&g_casa.dc, &g_casa.dib, &g_casa.orig, g.w, g.h) : NULL;
    if (!g_casa.px) { casa_fim(1); return; }
    g_casa.g = g;
    g_casa.x = x;
    g_casa.y = topo;
    g_casa.alvo = (float)alvo;
    g_casa.mandou = 0;
    g_casa.rod = (g_casa.cam + 1) % N_CAMERAS;
    casa_estado(CASA_ATIVA);
    cam_ev_iniciar(&g_casa.ev, 0);
    casa_vidro();
    casa_render();
    SetWindowPos(g_casa.wnd, g_wnd, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); /* logo atrás do pet */
    ShowWindow(g_casa.wnd, SW_SHOWNOACTIVATE);
    casa_passo();
}

/* a foto da câmera da vez: a fresca serve; senão pede, e casa_foto continua */
static void casa_buscar(void) {
    casa_estado(CASA_PREPARANDO);
    if (foto_fresca(g_casa.cam)) casa_comecar();
    else cam_pedir(g_casa.cam);
}

/* a câmera da vez falhou: a próxima que ainda não falhou neste evento */
static void casa_pular(void) {
    g_casa.tentadas |= 1u << g_casa.cam;
    int prox = cam_rodizio(g_casa.cam, g_casa.tentadas);
    if (prox < 0) { casa_fim(1); return; }
    g_casa.cam = prox;
    casa_buscar();
}

/* chegou foto (ou falha) da câmera k */
static void casa_foto(int k) {
    if (k != g_casa.cam) return;
    if (g_casa.estado == CASA_PREPARANDO) {
        if (g_fotos[k].falhou) casa_pular();
        else casa_comecar();
    } else if (g_casa.estado == CASA_ATIVA) {
        casa_vidro();
        casa_render();
    }
}

/* o pet decidiu ir (pediu_janela), largou o notebook ou veio do menu */
static void casa_pediu(void) {
    if (g_casa.estado != CASA_SORTEADA) return;
    g_pet.janela_pode = 0;
    g_casa.tentadas = 0;
    g_casa.cam = cam_rodizio(g_casa.rod, 0);
    casa_buscar();
}

static int casa_pode_manual(void) { return g_ligado && g_casa.estado == CASA_NADA && !g_pet.na_tabua; }

static void casa_manual(void) {
    if (!casa_pode_manual()) return;
    g_casa.manual = 1;
    casa_estado(CASA_SORTEADA);
    casa_pediu();
}

/* ID_CASA: um timer só, no ritmo do estado */
static void tick_casa(void) {
    ULONGLONG passou = GetTickCount64() - g_casa.desde;
    switch (g_casa.estado) {
    case CASA_NADA: {
        CamCtx c = casa_ctx();
        if (!g_usar_janela) { KillTimer(g_wnd, ID_CASA); return; }
        if (!cam_pode_sortear(&c)) { SetTimer(g_wnd, ID_CASA, CASA_REPETE_MS, NULL); return; }
        casa_estado(CASA_SORTEADA);
        g_pet.janela_pode = 1; /* a próxima decisão dele vira o pedido */
    } /* fallthrough */
    case CASA_SORTEADA:
        if (g_pet.est == E_TRABALHANDO) casa_pediu(); /* trabalhando ele não decide nada: larga o notebook */
        else if (g_casa.estado == CASA_SORTEADA && GetTickCount64() - g_casa.desde >= CASA_SORTEIO_MS) casa_fim(0);
        break;
    case CASA_PREPARANDO:
        if (!foto_fresca(g_casa.cam)) {
            if (passou >= CASA_PREPARO_MS) casa_pular();
        } else if (passou >= CASA_PREPARO_MS) casa_fim(0);
        else casa_comecar();
        break;
    default:
        casa_passo();
    }
}

#include "pet_interno.h"

#include <string.h>

/* ---------- luta com o Tór (ACAO_RAIO: só pelo Lutar agora do menu) ---------- */

int pet_em_luta(const Pet *p) {
    return !p->desligado && p->est == E_ARREMESSO && p->acao == ACAO_RAIO && p->raio.fase == RAIO_LUTA;
}

int pet_luta_visivel(const Pet *p) {
    return pet_em_luta(p) && p->luta.fase < LT_TRIUNFO;
}

/* Rede de segurança do main (vigiar_luta), não o fim normal da cena: sai da luta já, parado (ou no
   notebook), sem recomeçar o arremesso neste tick; digitando, o próximo é o raio. */
void luta_abortar(Pet *p) {
    p->luta_pedida = 0;
    if (!pet_em_luta(p)) return;
    p->raio.fase = RAIO_INICIO;
    p->raio.t = 0;
    p->raio.bordao = -1;
    p->raio.manual = 0;
    p->vx = p->vy = 0;
    mudar(p, p->trabalhando ? E_TRABALHANDO : E_PARADO, 0);
}

static void luta_fase(Luta *l, int fase, int n) {
    l->fase = fase;
    l->t = 0;
    l->n = n;
}

static float limite_f(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static int limite_i(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static float abs_f(float v) { return v < 0 ? -v : v; }

/* o retângulo (com folga em cima e embaixo, pro Tór girando) dentro da união do palco: cada pedaço dele que
   cai na faixa de um monitor cabe na altura desse monitor; o que passa das bordas de fora é fora de cena */
int no_palco(const Ret *palco, int n, float x, float y, int w, int h, int folga) {
    for (int i = 0; i < n; i++) {
        const Ret *r = &palco[i];
        float a = x > r->l ? x : (float)r->l, b = x + w < r->r ? x + w : (float)r->r;
        if (a >= b) continue;
        if (y - folga < r->t || y + h + folga > r->b) return 0;
    }
    return 1;
}

int luta_no_palco(const Luta *l, float x, float y, int w, int h, int folga) {
    return no_palco(l->palco, l->npalco, x, y, w, h, folga);
}

/* x e y do trajeto na fração e: base de ya pra yb (curva suave entre ea e eb) menos o arco (parábola) */
static void trajeto_em(const Trajeto *tr, float e, float *x, float *y) {
    float b = tr->eb > tr->ea ? suave((e - tr->ea) / (tr->eb - tr->ea)) : e >= tr->ea ? 1.0f : 0.0f;
    *x = tr->x0 + (tr->x1 - tr->x0) * e;
    *y = tr->ya + (tr->yb - tr->ya) * b - tr->arco * 4 * e * (1 - e);
}

/* chegada da travessia: velocidade constante até 60% do tempo, depois freia até parar */
static float ease_cruza(float u) {
    const float u0 = 0.6f, v = 1.0f / (u0 + (1 - u0) / 2);
    if (u <= u0) return v * u;
    float s = u - u0;
    return v * (u0 + s - s * s / (2 * (1 - u0)));
}

/* onde o Tór fica congelado: o quadro dele colado no do Domm, a face do martelo na ponta do dedo */
static void luta_contato(const Pet *p, float *x, float *y) {
    const Luta *l = &p->luta;
    *x = (float)(l->lado > 0 ? l->dx + p->w : l->dx - p->w);
    *y = (float)(l->dy - LUTA_PERTO_Y * px_de(p));
}

void luta_pos(const Pet *p, int fase, int t, float *x, float *y) {
    const Luta *l = &p->luta;
    if (fase == LT_CHEGADA) {
        float u = l->n_ida > 0 && t < l->n_ida ? (float)t / (float)l->n_ida : 1.0f;
        /* a travessia freia só no fim; a entrada pela borda (recuo) chega freando o caminho todo */
        trajeto_em(&l->ida, l->travessia ? ease_cruza(u) : 1 - (1 - u) * (1 - u), x, y);
        return;
    }
    /* peteleco: nos primeiros ticks o dedo estala, com o Tór ainda no contato; depois ele voa girando */
    int m = t > 2 ? t - 2 : 0;
    if (l->travessia) {
        float u = l->n_volta > 2 ? (float)m / (float)(l->n_volta - 2) : 1.0f;
        trajeto_em(&l->volta, u > 1 ? 1 : u, x, y);
        return;
    }
    float cx, cy;
    luta_contato(p, &cx, &cy);
    *x = cx + l->vx * (float)m;
    *y = cy + l->vy * (float)m + 0.1f * (float)px_de(p) * (float)(m * (m - 1)); /* vy cresce 0,2 px por tick */
}

/* recuo: um monitor (ou sem caminho até o outro): do lado com mais espaço no monitor do Domm, o Tór entra
   inteiro de fora da borda desse lado e o peteleco o joga de volta pra fora dela */
static int luta_recuo(Pet *p, const Ret *m) {
    Luta *l = &p->luta;
    int px = px_de(p), x = l->dx, y = l->dy;
    int dir = m->r - (x + p->w), esq = x - m->l, lado = dir >= esq ? 1 : -1;
    if ((lado > 0 ? dir : esq) < LUTA_LONGE * px + p->w) return 0;
    if (y - m->t < (LUTA_ACIMA + LUTA_BALAO) * px) return 0;
    l->lado = lado;
    l->travessia = 0;
    l->palco[0] = *m;
    l->npalco = 1;
    l->x1 = (float)(lado > 0 ? x + p->w + LUTA_LONGE * px : x - LUTA_LONGE * px - p->w);
    l->y1 = (float)(y - LUTA_ACIMA * px);
    float x0 = (float)(lado > 0 ? m->r : m->l - p->w); /* inteiro fora da tela: entra pela borda */
    l->ida = (Trajeto){ x0, l->x1, l->y1 - 6 * px, l->y1, 0, 1, 0 }; /* e desce um pouco até parar */
    l->n_ida = limite_i(LUTA_T_CHEGADA_MIN + (int)(abs_f(l->x1 - x0) / px / 12), 0, LUTA_T_CHEGADA_MAX);
    l->n_volta = LUTA_T_PETELECO_MAX;
    /* peteleco: volta pro lado de onde veio, subindo, rápido o bastante pra sumir em ~0,6 s */
    float cx, cy;
    luta_contato(p, &cx, &cy);
    float borda = lado > 0 ? m->r - cx : cx + p->w - m->l, v = borda / 18 + px;
    if (v < 4 * px) v = 4.0f * px;
    l->vx = lado * v;
    l->vy = -2.5f * px;
    return 1;
}

/* o caminho inteiro da travessia (ida, a investida e a volta) dentro da união do palco; os arcos encolhem
   até caber, e sem arco nenhum que caiba é o recuo */
static int travessia_cabe(Pet *p) {
    Luta *l = &p->luta;
    int px = px_de(p), w = p->w, h = p->h, ok = 0;
    float x, y, cx, cy;
    for (int a = 0; a < 3 && !ok; a++) {
        l->ida.arco = (float)(LUTA_ARCO_IDA * px >> a) * (a < 2);
        ok = 1;
        for (int t = 0; t <= l->n_ida && ok; t++) {
            luta_pos(p, LT_CHEGADA, t, &x, &y);
            ok = luta_no_palco(l, x, y, w, h, 0);
        }
    }
    if (!ok) return 0;
    luta_contato(p, &cx, &cy);
    for (int t = 0; t <= LUTA_T_AVANCO; t++) { /* da fala até o dedo, em linha reta */
        float v = (float)t / LUTA_T_AVANCO;
        if (!luta_no_palco(l, l->x1 + (cx - l->x1) * v * v, l->y1 + (cy - l->y1) * v * v, w, h, 0)) return 0;
    }
    ok = 0;
    for (int a = 0; a < 3 && !ok; a++) {
        l->volta.arco = (float)(LUTA_ARCO_VOLTA * px >> a) * (a < 2);
        ok = 1;
        for (int t = 0; t <= l->n_volta && ok; t++) {
            luta_pos(p, LT_PETELECO, t, &x, &y);
            ok = luta_no_palco(l, x, y, w, h, 2 * px); /* girado, o quadro passa 2 pixels em cima e embaixo */
        }
    }
    return ok;
}

/* Travessia com o monitor o, encostado no do Domm (m) do lado lado. O Tór para a LUTA_LONGE do Domm desse
   lado (pode ser em cima da divisa ou já no outro monitor), com o lugar do balão acima dele. Sobre o outro
   monitor ele voa na altura da fala, se der, ou na mais perto dela que cabe nos dois; a altura muda só com
   ele inteiro no monitor do Domm. */
static int travessia_montar(Pet *p, const Ret *m, const Ret *o, int lado) {
    Luta *l = &p->luta;
    int px = px_de(p), w = p->w, h = p->h, x = l->dx, y = l->dy, f = 2 * px;
    float divisa = (float)(lado > 0 ? m->r : m->l);
    l->lado = lado;
    l->travessia = 1;
    l->palco[0] = *m;
    l->palco[1] = *o;
    l->npalco = 2;
    l->x1 = (float)(lado > 0 ? x + w + LUTA_LONGE * px : x - LUTA_LONGE * px - w);
    l->y1 = (float)(y - LUTA_ACIMA * px);
    /* falando: o Tór (com o sobe e desce de 1 pixel) e o balão acima */
    if (!luta_no_palco(l, l->x1, l->y1 - LUTA_BALAO * px, w, h + (LUTA_BALAO + 1) * px, 0)) return 0;
    float lo = (float)(m->t > o->t ? m->t : o->t), hi = (float)((m->b < o->b ? m->b : o->b) - h);
    if (hi - 2 * f < lo) return 0; /* sem faixa em comum onde o Tór (girando) passe de um pro outro */
    /* ida: de inteiro fora da borda mais distante do outro monitor até a fala */
    float x0 = (float)(lado > 0 ? o->r : o->l - w), sai = lado > 0 ? divisa - w : divisa;
    int fala_toca = lado > 0 ? l->x1 + w > divisa : l->x1 < divisa;
    float yc = fala_toca ? l->y1 : limite_f(l->y1, lo, hi);
    l->ida = (Trajeto){ x0, l->x1, yc, l->y1, limite_f((sai - x0) / (l->x1 - x0), 0, 1), 1, 0 };
    l->n_ida = limite_i(LUTA_T_CRUZA_MIN + (int)((abs_f(l->x1 - x0) - 2000) / 100), LUTA_T_CRUZA_MIN, LUTA_T_CRUZA_MAX);
    /* volta: do contato até inteiro fora da mesma borda; antes de tocar o outro monitor, já na altura dele */
    float cx, cy;
    luta_contato(p, &cx, &cy);
    float xe = (float)(lado > 0 ? o->r : o->l - w), toca = lado > 0 ? divisa - w : divisa;
    int contato_toca = lado > 0 ? cx + w > divisa : cx < divisa;
    float ycv = contato_toca ? cy : limite_f(cy, lo + f, hi - f);
    l->volta = (Trajeto){ cx, xe, cy, ycv, 0, limite_f((toca - cx) / (xe - cx), 0, 1), 0 };
    l->n_volta = limite_i(LUTA_T_VOLTA_MIN + (int)((abs_f(xe - cx) - 2000) / 130), LUTA_T_VOLTA_MIN, LUTA_T_VOLTA_MAX);
    return travessia_cabe(p);
}

/* Dois monitores lado a lado, encostados, com o mesmo dpi: o Tór vem do outro. Primeiro o lado com mais
   espaço no monitor do Domm, depois o outro (com três monitores em fila, pode haver vizinho dos dois). */
static int luta_travessia(Pet *p, const Telas *t, int k) {
    const Ret *m = &t->r[k];
    int x = p->luta.dx, pref = m->r - (x + p->w) >= x - m->l ? 1 : -1;
    for (int i = 0; i < 2; i++) {
        int lado = i ? -pref : pref;
        for (int o = 0; o < t->n; o++) {
            const Ret *r = &t->r[o];
            if (o == k || (lado > 0 ? r->l != m->r : r->r != m->l)) continue;
            if (t->dpi[o] && t->dpi[k] && t->dpi[o] != t->dpi[k]) continue; /* escala diferente: recuo */
            if (travessia_montar(p, m, r, lado)) return 1;
        }
    }
    return 0;
}

static Ret ret_bbox(const Ret *r, int n) {
    Ret b = n > 0 ? r[0] : (Ret){ 0 };
    for (int i = 1; i < n; i++) {
        if (r[i].l < b.l) b.l = r[i].l;
        if (r[i].t < b.t) b.t = r[i].t;
        if (r[i].r > b.r) b.r = r[i].r;
        if (r[i].b > b.b) b.b = r[i].b;
    }
    return b;
}

static long long ret_area(Ret r) { return r.r > r.l && r.b > r.t ? (long long)(r.r - r.l) * (r.b - r.t) : 0; }

/* raios do céu: a área de trabalho inteira; grande demais (muitos monitores grandes), só o palco, ou só o
   monitor do Domm, ou nada */
static Ret ceu_de(const Telas *t, const Ret *palco, int npalco, Ret tela) {
    Ret c = ret_bbox(t->r, t->n);
    if (ret_area(c) <= TROVAO_MAX_PX) return c;
    c = ret_bbox(palco, npalco);
    if (ret_area(c) <= TROVAO_MAX_PX) return c;
    return ret_area(tela) <= TROVAO_MAX_PX ? tela : (Ret){ 0 };
}

static Ret luta_ceu(const Luta *l, const Telas *t) { return ceu_de(t, l->palco, l->npalco, l->tela); }

/* Começa se cabe daqui: o Domm inteiro dentro de um monitor; o Tór vem atravessando o outro monitor (se
   houver um lado a lado) ou entra pela borda do lado com mais espaço; acima, o Tór pairando mais o balão. */
int luta_comecar(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
    Luta *l = &p->luta;
    int x = (int)p->x, y = (int)p->y, pes = y + p->h;
    int k = tela_em(t, x, pes - 1);
    if (k < 0 || tela_em(t, x + p->w - 1, pes - 1) != k) return 0;
    *l = (Luta){ .tela = t->r[k], .dx = x, .dy = y, .semente = rnd(), .telas = *t };
    if (!luta_travessia(p, t, k) && !luta_recuo(p, &t->r[k])) return 0;
    l->ceu = luta_ceu(l, t);
    luta_pos(p, LT_CHEGADA, 0, &l->tx, &l->ty);
    luta_fase(l, LT_CHEGADA, l->n_ida);
    p->dir = l->lado; /* vira pro Tór */
    p->raio.fase = RAIO_LUTA;
    p->raio.bordao = -1;
    return 1;
}

/* recuo: o Tór inteiro (e girando) já passou da borda da tela, ou do topo */
static int luta_tor_saiu(const Pet *p) {
    const Luta *l = &p->luta;
    int px = px_de(p);
    return l->tx >= l->tela.r || l->tx + p->w <= l->tela.l || l->ty + p->h + 2 * px <= l->tela.t;
}

/* investida: ainda falta voar, a fração e da distância */
static void luta_voo(Luta *l, float e) {
    l->tx = l->x0 + (l->x1 - l->x0) * e;
    l->ty = l->y0 + (l->y1 - l->y0) * e;
}

/* na investida, quanto tempo ele paira de martelo erguido antes de avançar */
static int luta_paira(const Luta *l) { return l->fase == LT_INVESTIDA && l->t < l->n - LUTA_T_AVANCO; }

void luta_tick(Pet *p) {
    Luta *l = &p->luta;
    int px = px_de(p);
    /* o Domm mudou de lugar (tábua arrastada com ele em cima): acaba. A luta é sempre a pedida no menu
       (manual): não depende da digitação nem da opção dela; sem o pedido (não deveria haver), acaba */
    if ((int)p->x != l->dx || (int)p->y != l->dy || !p->raio.manual) {
        p->raio.manual = 0;
        voltar_ao_normal(p);
        return;
    }
    l->t++;
    switch (l->fase) {
    case LT_CHEGADA:
        luta_pos(p, LT_CHEGADA, l->t, &l->tx, &l->ty);
        if (l->t >= l->n) luta_fase(l, LT_FALA_TOR, LUTA_T_FALA_TOR);
        return;
    case LT_FALA_TOR:
        l->ty = l->y1 + ((l->t / 5) % 2 ? (float)px : 0.0f); /* paira, subindo e descendo 1 pixel */
        if (l->t >= l->n) {
            l->ty = l->y1;
            luta_fase(l, LT_ERGUE, LUTA_T_ERGUE);
        }
        return;
    case LT_ERGUE:
        if (l->t < l->n) return;
        /* avança até a face do martelo encostar na ponta do dedo, com os dois quadros colados */
        l->x0 = l->tx;
        l->y0 = l->ty;
        luta_contato(p, &l->x1, &l->y1);
        luta_fase(l, LT_INVESTIDA, LUTA_T_INVESTIDA);
        return;
    case LT_INVESTIDA: {
        /* os raios caem do céu com ele pairando de martelo erguido; nos últimos ticks, acelera contra o Domm */
        int ini = l->n - LUTA_T_AVANCO;
        float v = l->t <= ini ? 0.0f : l->t >= l->n ? 1.0f : (float)(l->t - ini) / LUTA_T_AVANCO;
        luta_voo(l, v * v);
        if (l->t >= l->n) luta_fase(l, LT_IMPACTO, LUTA_T_IMPACTO);
        return;
    }
    case LT_IMPACTO:
        if (l->t >= l->n) luta_fase(l, LT_FALA_DOMM, LUTA_T_FALA_DOMM);
        return;
    case LT_FALA_DOMM:
        if (l->t < l->n) return;
        luta_fase(l, LT_PETELECO, l->n_volta);
        return;
    case LT_PETELECO:
        luta_pos(p, LT_PETELECO, l->t, &l->tx, &l->ty);
        /* na travessia ele some no último tick, ao passar da borda mais distante do outro monitor */
        if (l->t >= l->n || (!l->travessia && luta_tor_saiu(p))) luta_fase(l, LT_TRIUNFO, LUTA_T_TRIUNFO);
        return;
    case LT_TRIUNFO:
        if (l->t < l->n) return;
        /* acabou: volta ao normal, que retoma o raio da digitação se você estiver digitando */
        p->raio.manual = 0;
        voltar_ao_normal(p);
        return;
    }
}

int luta_quadro_domm(const Pet *p) {
    const Luta *l = &p->luta;
    switch (l->fase) {
    case LT_INVESTIDA: case LT_IMPACTO: case LT_FALA_DOMM: return LQ_DEDO;
    case LT_PETELECO: return l->t < 4 ? LQ_PETELECO : LQ_DEDO;
    case LT_TRIUNFO: return LQ_TRIUNFO;
    default: return LQ_BRACOS; /* braços cruzados enquanto o Tór chega, fala e ergue o martelo */
    }
}

int luta_quadro_tor(const Pet *p, int *giro, int *espelhar) {
    const Luta *l = &p->luta;
    if (giro) *giro = 0;
    if (espelhar) *espelhar = l->lado > 0;
    switch (l->fase) {
    case LT_CHEGADA: return (l->t / 3) % 2 ? TQ_VOO2 : TQ_VOO;
    case LT_ERGUE: return (l->t / 2) % 2 ? TQ_ERGUE2 : TQ_ERGUE;
    case LT_INVESTIDA: return luta_paira(l) ? ((l->t / 2) % 2 ? TQ_ERGUE2 : TQ_ERGUE) : TQ_AVANCO;
    case LT_IMPACTO: case LT_FALA_DOMM: return TQ_CONGELADO;
    case LT_PETELECO:
        if (l->t <= 2) return TQ_CONGELADO;
        if (giro) *giro = (l->t / 2) % 4;
        return (l->t / 4) % 2 ? TQ_ARREMESSADO2 : TQ_ARREMESSADO;
    default: return TQ_FALA;
    }
}

Ret luta_tor(const Pet *p) {
    int x = (int)p->luta.tx, y = (int)p->luta.ty;
    return (Ret){ x, y, x + p->w, y + p->h };
}

Ret luta_grade(const Pet *p) {
    int px = px_de(p), x = (int)p->luta.tx - LUTA_MX * px, y = (int)p->luta.ty - LUTA_MY * px;
    return (Ret){ x, y, x + LUTA_GW * px, y + LUTA_GH * px };
}

int luta_balao(const Pet *p, int *ax, int *ay, int *afasta) {
    if (!pet_em_luta(p)) return BALAO_NENHUM;
    const Luta *l = &p->luta;
    int px = px_de(p);
    if (l->fase == LT_FALA_TOR) { /* em cima do capacete (sem acompanhar o sobe e desce) */
        *ax = (int)l->tx + p->w / 2;
        *ay = (int)l->y1 + px;
        *afasta = l->lado;
        return BALAO_TOR;
    }
    if (l->fase == LT_FALA_DOMM) { /* em cima do capuz: de perfil, ele fica na metade de trás do quadro */
        *ax = l->lado > 0 ? (int)p->x + 6 * px : (int)p->x + p->w - 6 * px;
        *ay = (int)p->y + px;
        *afasta = -l->lado;
        return BALAO_DOMM;
    }
    return BALAO_NENHUM;
}

int luta_tremor(const Pet *p) {
    if (!pet_em_luta(p) || p->luta.fase != LT_IMPACTO || p->luta.t >= 8) return 0;
    return p->luta.t % 2 ? 1 : -1;
}

static void lt_pingo(char g[LUTA_GH][LUTA_GW], int x, int y, char c) {
    if (x >= 0 && x < LUTA_GW && y >= 0 && y < LUTA_GH) g[y][x] = c;
}

/* raio quebrado saindo de (x, y) na direção (dx, dy), n pixels, tremendo pros lados conforme h:
   branco no começo, azul no meio, azul claro na ponta */
static void raio_quebrado(char g[LUTA_GH][LUTA_GW], int x, int y, int dx, int dy, int n, unsigned h) {
    for (int i = 0; i < n; i++) {
        unsigned b = h >> ((i * 2) & 30) & 3;
        int j = b == 0 ? -1 : b == 1 ? 1 : 0;
        if (dy == 0) { x += dx; y += j; }
        else if (dx == 0) { y += dy; x += j; }
        else { x += b == 0 ? 0 : dx; y += b == 1 ? 0 : dy; }
        lt_pingo(g, x, y, i == 0 ? 'W' : i < n - 2 ? 'Z' : 'z');
    }
}

/* risquinhos de vento atrás de quem voa: de x pra trás (sentido -dx), nas linhas ys */
static void vento(char g[LUTA_GH][LUTA_GW], int x, int dx, int t, const int *ys, int n) {
    for (int k = 0; k < n; k++) {
        int ini = (t * 2 + k * 3) % 4, tam = 3 + (k + t) % 3;
        for (int i = 0; i < tam; i++) lt_pingo(g, x - dx * (ini + i), ys[k], 'z');
    }
}

/* arcos do contato, em 8 direções: pros lados (cima e baixo) primeiro */
static const signed char ARCOS[8][2] = { { 0, -1 }, { 0, 1 }, { 1, -1 }, { 1, 1 }, { -1, -1 }, { -1, 1 }, { 1, 0 }, { -1, 0 } };

void luta_desenhar(const Pet *p, char g[LUTA_GH][LUTA_GW]) {
    for (int y = 0; y < LUTA_GH; y++)
        for (int x = 0; x < LUTA_GW; x++) g[y][x] = '.';
    if (!pet_luta_visivel(p)) return;
    const Luta *l = &p->luta;
    int t = l->t, mx = LUTA_MX, my = LUTA_MY;
    /* o contato: logo à frente da face do martelo, que é onde fica a ponta do dedo */
    int cx = mx + TOR_FACE + 1, cy = my + TOR_MARTELO_Y;
    switch (l->fase) {
    case LT_CHEGADA: {
        static const int ys[3] = { LUTA_MY + 5, LUTA_MY + 11, LUTA_MY + 14 };
        vento(g, mx - 2, 1, t, ys, 3);
        for (int k = 0; k < 3; k++) { /* o martelo girando em volta da mão */
            const signed char *d = DIR16[(t * 3 + k * 5) % 16];
            lt_pingo(g, mx + 15 + d[0] / 2, my + 11 + d[1] / 2, 'z');
        }
        return;
    }
    case LT_FALA_TOR:
        if (t % 7 == 3) { /* um estalo de vez em quando no martelo pendurado */
            lt_pingo(g, mx + 16 + (int)(misturar(l->semente + (unsigned)t) % 3), my + 13, 'W');
            lt_pingo(g, mx + 19, my + 15, 'z');
        }
        return;
    case LT_INVESTIDA:
        if (!luta_paira(l)) {
            static const int ys[3] = { LUTA_MY + 4, LUTA_MY + 9, LUTA_MY + 13 };
            vento(g, mx - 1, 1, t, ys, 3);
            for (int k = 0; k < 3; k++) { /* estalando em volta da cabeça do martelo, que vai na frente */
                unsigned h = misturar(l->semente + (unsigned)(t * 29 + k));
                const signed char *a = ARCOS[(h >> 4) % 8];
                raio_quebrado(g, mx + 18, my + 11, a[0], a[1], 3 + (int)(h % 2), h >> 8);
            }
            return;
        }
        /* fall through: pairando, com os raios do céu caindo, o martelo segue erguido e cheio de raios */
    case LT_ERGUE: {
        /* o martelo erguido se enche de raios: quatro galhos pra cima e pro lado, novos a cada tick */
        static const signed char DIRS[4][2] = { { -1, -1 }, { 0, -1 }, { 1, -1 }, { 1, 0 } };
        int hx = mx + 17, hy = my + 1;
        for (int k = 0; k < 4; k++) {
            unsigned h = misturar(l->semente ^ (unsigned)(t * 131 + k * 17));
            raio_quebrado(g, hx, hy, DIRS[k][0], DIRS[k][1], 4 + (int)(h % 4), h >> 3);
        }
        if (t % 2 == 0)
            for (int k = 0; k < 16; k += 2) lt_pingo(g, hx + DIR16[k][0] / 2, hy + 1 + DIR16[k][1] / 2, 'z');
        return;
    }
    case LT_IMPACTO: case LT_FALA_DOMM: {
        /* Os raios não apagam: no impacto, um clarão branco com arcos azuis abrindo pros lados e faíscas
           voando; durante a fala do Domm, três quadros de faísca se revezando no contato, menores nos
           últimos ticks (apagando quando a fala acaba). */
        int impacto = l->fase == LT_IMPACTO, fim = !impacto && t >= l->n - 3;
        unsigned h = impacto ? misturar(l->semente + (unsigned)t * 7) : misturar(l->semente * 3 + (unsigned)((t / 2) % 3));
        int narcos = impacto ? 6 : fim ? 2 : 4;
        int tam = impacto ? (t < 5 ? 3 + t : 6) : fim ? 2 : 3;
        for (int k = 0; k < narcos; k++) {
            unsigned hk = misturar(h + (unsigned)k * 0x9E37u);
            const signed char *a = impacto ? ARCOS[k] : ARCOS[(hk >> 3) % 6];
            raio_quebrado(g, cx, cy, a[0], a[1], tam + (int)(hk % 2), hk >> 5);
        }
        if (impacto && t < 10)
            for (int k = 0; k < 8; k++) { /* faíscas voando pra fora e caindo */
                const signed char *d = DIR16[(k * 2 + 1) % 16];
                lt_pingo(g, cx + d[0] * (t + 2) / 8, cy + d[1] * (t + 2) / 8 + t * t / 30, t < 5 ? 'W' : 'z');
            }
        /* o núcleo branco, por cima: maior no impacto */
        int r = impacto && t < 4 ? 2 : 1;
        for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++)
                if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) <= r) lt_pingo(g, cx + dx, cy + dy, 'W');
        return;
    }
    case LT_PETELECO:
        if (t > 2) { /* raios mortos: só o vento de quem vai embora (pro lado oposto ao Domm) */
            static const int ys[3] = { LUTA_MY + 3, LUTA_MY + 8, LUTA_MY + 12 };
            vento(g, mx + 21, -1, t, ys, 3);
        }
        return;
    }
}

/* ---------- raios do céu na investida ---------- */

/* os raios do céu da cena em andamento: na Wakanda, no impacto do feixe e com o machado erguido (os dois
   desenhos com sementes diferentes, e mais raios que na luta); na Cena do martelo, com o martelo erguido do
   Capitão (como na luta, e mais um na cabeça do Tanus) */
typedef struct { const Telas *telas; unsigned semente; Ret ceu; int faixa; } CeuCena;

static CeuCena ceu_cena(const Pet *p) {
    if (p->tempestade.ticks > 0) return (CeuCena){ &p->tempestade.telas, p->tempestade.semente, p->tempestade.ceu, TROVAO_FAIXA };
    if (pet_em_martelo(p)) return (CeuCena){ &p->mt.telas, p->mt.semente, p->mt.ceu, TROVAO_FAIXA };
    if (pet_em_wakanda(p))
        return (CeuCena){ &p->wk.telas, p->wk.semente + (p->wk.fase == WK_ERGUE ? 0x5BD1E995u : 0u), p->wk.ceu, WK_TROVAO_FAIXA };
    return (CeuCena){ &p->luta.telas, p->luta.semente, p->luta.ceu, TROVAO_FAIXA };
}

int pet_tempestade(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
    if (p->desligado || t->n < 1) return 0;
    Ret c = ceu_de(t, t->r, t->n, t->r[0]);
    if (ret_area(c) <= 0) return 0;
    p->tempestade.ceu = c;
    p->tempestade.telas = *t;
    p->tempestade.semente = rnd();
    p->tempestade.ticks = 90;
    return 1;
}

int pet_trovao_visivel(const Pet *p) {
    if (p->tempestade.ticks > 0 && !p->desligado) return ret_area(p->tempestade.ceu) > 0;
    if (pet_em_martelo(p)) return p->mt.fase == MT_RAIO && ret_area(p->mt.ceu) > 0;
    if (pet_em_wakanda(p)) return (p->wk.fase == WK_CHEGOU || p->wk.fase == WK_ERGUE) && ret_area(p->wk.ceu) > 0;
    return pet_em_luta(p) && p->luta.fase == LT_INVESTIDA && ret_area(p->luta.ceu) > 0;
}

Ret trovao_area(const Pet *p) { return ceu_cena(p).ceu; }

void trovao_grade(const Pet *p, int *gw, int *gh) {
    int px = px_de(p);
    Ret c = trovao_area(p);
    *gw = c.r > c.l ? (c.r - c.l + px - 1) / px : 0;
    *gh = c.b > c.t ? (c.b - c.t + px - 1) / px : 0;
}

/* uma faixa de células (um monitor, cortado na grade): nada sai dela */
typedef struct { char *g; int gw, l, t, r, b; } Ceu;

static void ceu_pingo(const Ceu *c, int x, int y, char k, int brilho) {
    if (x < c->l || x >= c->r || y < c->t || y >= c->b) return;
    c->g[y * c->gw + x] = k;
    if (!brilho) return;
    /* o brilho azul dos lados do miolo, sem cobrir miolo de outro traço */
    if (x - 1 >= c->l && c->g[y * c->gw + x - 1] == '.') c->g[y * c->gw + x - 1] = 'Z';
    if (x + 1 < c->r && c->g[y * c->gw + x + 1] == '.') c->g[y * c->gw + x + 1] = 'Z';
}

/* traço reto de (x0, y0) a (x1, y1), uma célula por passo do eixo maior */
static void ceu_linha(const Ceu *c, int x0, int y0, int x1, int y1, char k, int brilho) {
    int dx = x1 - x0, dy = y1 - y0, n = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
    for (int i = 1; i <= n; i++) ceu_pingo(c, x0 + dx * i / n, y0 + dy * i / n, k, brilho);
}

#define TROVAO_PONTOS 128

/* Um raio na faixa fl..fr do monitor: tronco recortado descendo do topo (40 a 75% da altura), miolo branco
   com brilho azul dos lados; inteiro, 1 a 3 galhos azul-claros abrindo pros lados. Descendo, só o começo do
   tronco; apagando, só o miolo, azul-claro. */
static void trovao_raio(const Ceu *c, int fl, int fr, int estado, unsigned h) {
    int comp = (c->b - c->t) * (40 + (int)(h % 36)) / 100, margem = (fr - fl) / 5, largo = fr - fl - 2 * margem;
    int x = fl + margem + (int)((h >> 6) % (unsigned)(largo > 1 ? largo : 1)), y = c->t;
    int deriva = (int)((h >> 11) % 3) - 1, brilho = estado != TROVAO_APAGA;
    char miolo = estado == TROVAO_APAGA ? 'z' : 'W';
    if (estado == TROVAO_DESCE) comp = comp * 55 / 100;
    int px_[TROVAO_PONTOS], py_[TROVAO_PONTOS], np = 0;
    unsigned s = h;
    ceu_pingo(c, x, y, miolo, brilho);
    while (y < c->t + comp && np < TROVAO_PONTOS) {
        s = misturar(s + 0x6D2B79F5u);
        int dy = 2 + (int)(s % 4), dx = (int)((s >> 4) % 7) - 3 + deriva;
        if (x + dx < fl || x + dx >= fr) dx = -dx; /* fica na faixa dele */
        ceu_linha(c, x, y, x + dx, y + dy, miolo, brilho);
        x += dx;
        y += dy;
        px_[np] = x;
        py_[np++] = y;
    }
    if (estado != TROVAO_INTEIRO || np < 8) return;
    int galhos = 1 + (int)((h >> 20) % 3);
    for (int k = 0; k < galhos; k++) {
        unsigned gh = misturar(h + (unsigned)k * 0x9E3779B9u);
        int i = np / 4 + (int)(gh % (unsigned)(np / 2)), lado = (gh >> 8) & 1 ? 1 : -1; /* entre 25 e 75% do tronco */
        int bx = px_[i], by = py_[i], fim = by + comp * (20 + (int)((gh >> 9) % 30)) / 100;
        while (by < fim) {
            gh = misturar(gh + 0x632BE5ABu);
            int dy = 2 + (int)(gh % 3), dx = lado * (1 + (int)((gh >> 3) % 3)) + (int)((gh >> 6) % 3) - 1;
            ceu_linha(c, bx, by, bx + dx, by + dy, 'z', 0);
            bx += dx;
            by += dy;
        }
    }
}

/* um raio que desce do topo e termina em (ax, ay): o tronco recortado puxado pro alvo, sem galhos */
static void trovao_alvo(const Ceu *c, int ax, int ay, int estado, unsigned h) {
    int brilho = estado != TROVAO_APAGA, x = limite_i(ax + (int)(h % 13) - 6, c->l, c->r - 1), y = c->t;
    int fim = estado == TROVAO_DESCE ? c->t + (ay - c->t) * 55 / 100 : ay;
    char miolo = estado == TROVAO_APAGA ? 'z' : 'W';
    unsigned s = h;
    ceu_pingo(c, x, y, miolo, brilho);
    while (y < fim) {
        s = misturar(s + 0x6D2B79F5u);
        int dy = 2 + (int)(s % 4), resta = ay - y;
        if (dy > fim - y) dy = fim - y;
        int dx = (resta > 6 ? (int)((s >> 4) % 5) - 2 : 0) + (ax - x) * dy / resta;
        ceu_linha(c, x, y, x + dx, y + dy, miolo, brilho);
        x += dx;
        y += dy;
    }
}

/* a faixa de células do monitor r, cortada na área dos raios e na grade */
static Ceu ceu_do_monitor(char *g, int gw, int gh, const Ret *r, Ret ceu, int px) {
    Ceu c = { g, gw, ((r->l > ceu.l ? r->l : ceu.l) - ceu.l + px - 1) / px, ((r->t > ceu.t ? r->t : ceu.t) - ceu.t + px - 1) / px,
              ((r->r < ceu.r ? r->r : ceu.r) - ceu.l) / px, ((r->b < ceu.b ? r->b : ceu.b) - ceu.t) / px };
    if (c.r > gw) c.r = gw;
    if (c.b > gh) c.b = gh;
    return c;
}

/* Cena do martelo: a cada ciclo dos raios (desce, inteiro, apagando, some) um cai na cabeça do Tanus */
static void trovao_no_tanus(const Pet *p, const CeuCena *l, int troca, char *g, int gw, int gh) {
    MarteloAtor m;
    int px = px_de(p), estado = troca % TROVAO_CICLO;
    if (estado == TROVAO_FORA || !martelo_ator(p, MTA_TANUS, &m)) return;
    Ceu c = ceu_do_monitor(g, gw, gh, &p->mt.alvo, l->ceu, px);
    int ax = ((m.r.l + m.r.r) / 2 - l->ceu.l) / px, ay = (m.r.t - l->ceu.t) / px + 1;
    if (c.r - c.l < 16 || ax < c.l || ax >= c.r || ay < c.t + 16 || ay >= c.b) return;
    trovao_alvo(&c, ax, ay, estado, misturar(l->semente ^ 0x7A4E5u ^ ((unsigned)(troca / TROVAO_CICLO) * 0x85EBCA6Bu)));
}

void trovao_desenhar(const Pet *p, int troca, char *g, int gw, int gh) {
    memset(g, '.', (size_t)gw * (size_t)gh);
    if (!pet_trovao_visivel(p) || troca < 0) return;
    CeuCena cc = ceu_cena(p);
    const CeuCena *l = &cc;
    Ret ceu = l->ceu;
    int px = px_de(p), k = 0;
    for (int i = 0; i < l->telas->n && k < TROVAO_MAX_RAIOS; i++) {
        /* o monitor em células inteiras da grade, cortado na área dos raios */
        Ceu c = ceu_do_monitor(g, gw, gh, &l->telas->r[i], ceu, px);
        if (c.r - c.l < 16 || c.b - c.t < 16) continue;
        int faixas = (c.r - c.l) / l->faixa;
        if (faixas < 2) faixas = 2;
        for (int f = 0; f < faixas && k < TROVAO_MAX_RAIOS; f++, k++) {
            /* cada faixa tem um raio por vez, defasado das outras: desce, inteiro, apagando, some; no começo
               só entram os que estão descendo, então os raios aparecem aos poucos */
            int o = (int)(misturar(l->semente + (unsigned)k * 0x51EDu) % TROVAO_CICLO), estado = (troca + o) % TROVAO_CICLO;
            if (estado == TROVAO_FORA || troca - estado < 0) continue;
            unsigned h = misturar(l->semente ^ ((unsigned)k * 0x9E3779B1u) ^ ((unsigned)((troca + o) / TROVAO_CICLO) * 0x85EBCA6Bu));
            trovao_raio(&c, c.l + (c.r - c.l) * f / faixas, c.l + (c.r - c.l) * (f + 1) / faixas, estado, h);
        }
    }
    if (pet_em_martelo(p)) trovao_no_tanus(p, l, troca, g, gw, gh);
}

/* ---------- Chegada em Wakanda (ACAO_RAIO: só pelo item do menu) ---------- */

#define FEIXE_REF_W 20 /* FEIXE_REF no bichos.h: 20x16 */
#define FEIXE_REF_H 16

int pet_em_wakanda(const Pet *p) {
    return !p->desligado && p->est == E_ARREMESSO && p->acao == ACAO_RAIO && p->raio.fase == RAIO_WAKANDA;
}

/* os três aparecem no meio do impacto da chegada e ficam até sumir no alto do feixe da saída */
int pet_wakanda_visivel(const Pet *p) {
    if (!pet_em_wakanda(p)) return 0;
    int f = p->wk.fase;
    return (f == WK_CHEGOU && p->wk.t >= WK_T_CHEGOU / 2) || (f > WK_CHEGOU && f <= WK_SOBE);
}

int pet_feixe_visivel(const Pet *p) {
    if (pet_em_martelo(p)) return p->mt.fase >= MT_DESCE && p->mt.fase <= MT_SOME;
    if (!pet_em_wakanda(p)) return 0;
    int f = p->wk.fase;
    return f <= WK_SOME || f >= WK_DESCE2;
}

/* Rede de segurança do main (vigiar_luta), não o fim normal da cena: como o luta_abortar */
void wakanda_abortar(Pet *p) {
    p->luta_pedida = CENA_NENHUMA;
    if (!pet_em_wakanda(p)) return;
    p->raio.fase = RAIO_INICIO;
    p->raio.t = 0;
    p->raio.bordao = -1;
    p->raio.manual = 0;
    p->raio.cena = CENA_NENHUMA;
    p->wk.capa = 0;
    p->vx = p->vy = 0;
    mudar(p, p->trabalhando ? E_TRABALHANDO : E_PARADO, 0);
}

static void wk_fase(Wakanda *k, int fase, int n) {
    k->fase = fase;
    k->t = 0;
    k->n = n;
}

static float faixa_suave(float e, float a, float b) { return b > a ? suave((e - a) / (b - a)) : e >= a ? 1.0f : 0.0f; }

static void rota_em(const Rota *r, float e, float *x, float *y) {
    *x = r->x0 + (r->x1 - r->x0) * e;
    *y = r->ya + (r->yb - r->ya) * faixa_suave(e, r->a0, r->a1) + (r->yc - r->yb) * faixa_suave(e, r->b0, r->b1)
       - r->arco * 4 * e * (1 - e);
}

/* sai devagar e chega devagar, nos dois voos */
void wakanda_pos(const Pet *p, int fase, int t, float *x, float *y) {
    const Wakanda *k = &p->wk;
    int ida = fase == WK_IDA, n = ida ? k->n_ida : k->n_volta;
    float u = n > 0 && t < n ? (float)(t < 0 ? 0 : t) / (float)n : 1.0f;
    rota_em(ida ? &k->ida : &k->volta, suave(u), x, y);
}

/* o Tór no chão (canto do quadro), no meio do feixe; o Grut colado à frente dele (pro lado do Domm) e o Roque
   colado atrás */
static int wk_gx(const Pet *p) { return p->wk.fx - p->w / 2; }
static int wk_gy(const Pet *p) { return p->wk.chao - p->h; }

int wakanda_pulo(const Pet *p) {
    if (!pet_em_wakanda(p) || p->wk.fase != WK_ERGUE) return 0;
    int t = p->wk.t;
    return t < 1 ? 1 : t < 2 ? 2 : (t / 2) % 2 ? WK_PULO : 2;
}

/* na subida, um depois do outro (o Tór primeiro), acelerando, até o quadro inteiro passar do topo do monitor */
static const int WK_ATRASO[N_WKA] = { 3, 0, 6 };
#define WK_SOBE_ULTIMO 6

static float wk_subida(const Pet *p, int a) {
    const Wakanda *k = &p->wk;
    float u = limite_f((float)(k->t - WK_ATRASO[a]) / (float)(WK_T_SOBE - WK_SOBE_ULTIMO), 0, 1);
    float gy = (float)wk_gy(p), topo = (float)(k->alvo.t - p->h);
    return gy + (topo - gy) * u * u;
}

int wakanda_ator(const Pet *p, int a, Ret *r, int *quadro, int *espelhar) {
    if (!pet_wakanda_visivel(p) || a < 0 || a >= N_WKA) return 0;
    const Wakanda *k = &p->wk;
    int s = -k->lado, t = k->t, f = k->fase, q = 0, esp = s < 0, px = px_de(p);
    float x = (float)(wk_gx(p) + (a == WKA_GRUT ? s * p->w : a == WKA_ROQUE ? -s * p->w : 0)), y = (float)wk_gy(p);
    if (f == WK_SOBE) {
        y = wk_subida(p, a);
        if (y + p->h <= k->alvo.t) return 0; /* sumiu no alto */
    }
    switch (a) {
    case WKA_TOR:
        if (f == WK_ERGUE) {
            q = t < 2 ? TMQ_ERGUE : (t / 2) % 2 ? TMQ_ERGUE2 : TMQ_ERGUE;
            y -= (float)(wakanda_pulo(p) * px);
        } else if (f == WK_IDA || f == WK_VOLTA) {
            wakanda_pos(p, f, t, &x, &y);
            q = (t / 3) % 2 ? TMQ_VOO2 : TMQ_VOO;
            esp = f == WK_IDA ? s < 0 : s > 0; /* virado pra onde voa */
        } else q = TMQ_POUSADO;
        break;
    case WKA_ROQUE:
        q = f == WK_PAUSA && t == 2 ? ROQ_TIRO : f == WK_PAUSA && (t == 3 || t == 4) ? ROQ_TIRO2 : ROQ_PARADO;
        break;
    default: /* o Grut: ergue o braço, o galho cresce além do quadro (wakanda_galho) e volta */
        q = f == WK_PAUSA && (t == 6 || t == 14) ? GRQ_GALHO : f == WK_PAUSA && t >= 7 && t <= 13 ? GRQ_GALHO2 : GRQ_PARADO;
        break;
    }
    if (r) *r = (Ret){ (int)x, (int)y, (int)x + p->w, (int)y + p->h };
    if (quadro) *quadro = q;
    if (espelhar) *espelhar = esp;
    return 1;
}

Ret wakanda_tor(const Pet *p) {
    Ret r = { 0 };
    wakanda_ator(p, WKA_TOR, &r, NULL, NULL);
    return r;
}

Ret wakanda_grade(const Pet *p, int a) {
    Ret r = { 0 };
    int px = px_de(p);
    if (!wakanda_ator(p, a, &r, NULL, NULL)) return (Ret){ 0 };
    return (Ret){ r.l - LUTA_MX * px, r.t - LUTA_MY * px, r.l + (LUTA_GW - LUTA_MX) * px, r.t + (LUTA_GH - LUTA_MY) * px };
}

int wakanda_galho(const Pet *p) {
    static const int EXT[5] = { 0, 2, 4, 4, 2 };
    if (!pet_em_wakanda(p) || p->wk.fase != WK_PAUSA || p->wk.t < 8 || p->wk.t > 12) return -1;
    return EXT[p->wk.t - 8];
}

void wakanda_efeitos(const Pet *p, int a, char g[LUTA_GH][LUTA_GW], const char *const *trecho, const char *const *ponta) {
    for (int y = 0; y < LUTA_GH; y++)
        for (int x = 0; x < LUTA_GW; x++) g[y][x] = '.';
    if (!wakanda_ator(p, a, NULL, NULL, NULL)) return;
    const Wakanda *k = &p->wk;
    int t = k->t, mx = LUTA_MX, my = LUTA_MY;
    if (a == WKA_TOR) {
        if (k->fase == WK_ERGUE && t >= 2) {
            /* o machado carregado: galhos de raio saindo da lâmina, pra cima e pros lados, novos a cada tick */
            static const signed char DIRS[4][2] = { { -1, -1 }, { 0, -1 }, { 1, -1 }, { -1, 0 } };
            for (int i = 0; i < 4; i++) {
                unsigned h = misturar(k->semente ^ (unsigned)(t * 131 + i * 17));
                raio_quebrado(g, mx + 13, my + 1, DIRS[i][0], DIRS[i][1], 3 + (int)(h % 4), h >> 3);
            }
        }
        if (k->fase == WK_IDA || k->fase == WK_VOLTA) { /* risquinhos de vento atrás dele */
            static const int ys[3] = { LUTA_MY + 5, LUTA_MY + 11, LUTA_MY + 14 };
            vento(g, mx - 2, 1, t, ys, 3);
        }
        return;
    }
    if (a == WKA_ROQUE) {
        /* o tiro pra cima: um risco amarelo subindo da boca da arma, 5 pixels por tick */
        if (k->fase != WK_PAUSA || t < 2 || t > 4) return;
        int topo = 6 - (t - 2) * 5;
        for (int i = 0; i < 4; i++) lt_pingo(g, mx + 19, my + topo + i, i == 0 ? 'I' : 'i');
        return;
    }
    /* o Grut: o galho além da coluna 19 (o GALHO_TRECHO repetido) e a ponta com folhas */
    int ext = wakanda_galho(p);
    if (ext < 0 || !trecho || !ponta) return;
    for (int i = 0; i < ext; i++)
        for (int y = 0; y < 3; y++) lt_pingo(g, mx + 20 + i, my + 11 + y, trecho[y][0]);
    for (int y = 0; y < 5; y++)
        for (int x = 0; ponta[y][x]; x++)
            if (ponta[y][x] != '.') lt_pingo(g, mx + 20 + ext + x, my + 9 + y, ponta[y][x]);
}

/* distância de Chebyshev entre o retângulo r e o Domm (0 = encostam ou se cruzam) */
static int wk_gap(const Pet *p, Ret r) {
    int dx = p->wk.dx, dy = p->wk.dy;
    int gx = r.l >= dx + p->w ? r.l - (dx + p->w) : dx >= r.r ? dx - r.r : 0;
    int gy = r.t >= dy + p->h ? r.t - (dy + p->h) : dy >= r.b ? dy - r.b : 0;
    return gx > gy ? gx : gy;
}

int wakanda_quadro_domm(const Pet *p) {
    if (!pet_em_wakanda(p) || !p->wk.capa || (p->wk.fase != WK_IDA && p->wk.fase != WK_VOLTA)) return -1;
    return (p->wk.t / 2) % 2;
}

/* a barra da capa sai em pontas pro lado do vento: pra onde o Tór está voando (o quadro aponta pra direita) */
int wakanda_capa_espelhar(const Pet *p) {
    return p->wk.fase == WK_IDA ? p->wk.lado > 0 : p->wk.lado < 0;
}

/* o feixe da cena em andamento: o da Wakanda, ou o da saída da Cena do martelo (desce, impacto, os dois sobem e
   some, com os desenhos das fases da saída da Wakanda), centrado entre o Capitão e o Tór */
#define MT_FEIXE_U ((MT_U_CAP_FEIXE + MT_U_TOR + MT_TOR_W) / 2)
typedef struct { int fx, chao, topo, fase, t, n; } FeixeCena;

static FeixeCena feixe_cena(const Pet *p) {
    if (pet_em_martelo(p)) {
        static const int WK_DE[4] = { WK_DESCE2, WK_CHEGOU2, WK_SOBE, WK_SOME2 };
        const Martelo *k = &p->mt;
        int px = px_de(p), f = k->fase >= MT_DESCE && k->fase <= MT_SOME ? WK_DE[k->fase - MT_DESCE] : WK_DESCE2;
        return (FeixeCena){ k->lado > 0 ? k->x0 + MT_FEIXE_U * px : k->x0 - MT_FEIXE_U * px, k->chao, k->alvo.t, f, k->t, k->n };
    }
    const Wakanda *k = &p->wk;
    return (FeixeCena){ k->fx, k->chao, k->alvo.t, k->fase, k->t, k->n };
}

Ret feixe_janela(const Pet *p, int *gw, int *gh) {
    FeixeCena k = feixe_cena(p);
    int px = px_de(p), h = (k.chao - k.topo) / px, l = k.fx - WK_FEIXE_W * px / 2;
    if (h < 0) h = 0;
    if (gw) *gw = WK_FEIXE_W;
    if (gh) *gh = h;
    return (Ret){ l, k.chao - h * px, l + WK_FEIXE_W * px, k.chao };
}

void feixe_desenhar(const Pet *p, const char *const *ref, const char *const (*impacto)[WK_IMPACTO_H], char *g, int gw, int gh) {
    if (gw <= 0 || gh <= 0) return;
    memset(g, '.', (size_t)gw * (size_t)gh);
    if (!pet_feixe_visivel(p) || !ref) return;
    FeixeCena k = feixe_cena(p);
    int f = k.fase, t = k.t, n = k.n > 0 ? k.n : 1;
    int estica = f >= WK_DESCE2 ? WK_ESTICA_SAI : WK_ESTICA_CHEGA, x0 = (gw - FEIXE_REF_W * estica) / 2;
    /* descendo, a ponta vai do topo ao chão em linha reta (sem acelerar: a área nova por quadro fica pequena);
       sumindo, afina das bordas pro meio */
    int fundo = f == WK_DESCE || f == WK_DESCE2 ? gh * t / n : gh;
    int meia = f == WK_SOME || f == WK_SOME2 ? FEIXE_REF_W / 2 - FEIXE_REF_W / 2 * t / n : FEIXE_REF_W / 2;
    for (int y = 0; y < fundo; y++) {
        const char *l = ref[((y - t) % FEIXE_REF_H + FEIXE_REF_H) % FEIXE_REF_H]; /* o brilho rola pra baixo */
        for (int c = FEIXE_REF_W / 2 - meia; c < FEIXE_REF_W / 2 + meia; c++) {
            if (l[c] == '.') continue;
            for (int i = 0; i < estica; i++) {
                int x = x0 + c * estica + i;
                if (x >= 0 && x < gw) g[y * gw + x] = l[c];
            }
        }
    }
    int q = -1; /* o impacto no pé do feixe */
    if (f == WK_CHEGOU) q = t < 6 ? 0 : t < 14 ? 1 : t < 24 ? 2 : -1;
    else if (f == WK_CHEGOU2) q = t < 6 ? 0 : t < 12 ? 1 : 2;
    if (q < 0 || !impacto) return;
    int ix = (gw - WK_IMPACTO_W) / 2, iy = gh - WK_IMPACTO_H;
    for (int y = 0; y < WK_IMPACTO_H; y++)
        for (int x = 0; x < WK_IMPACTO_W; x++) {
            char c = impacto[q][y][x];
            if (c != '.' && iy + y >= 0 && ix + x >= 0 && ix + x < gw) g[(iy + y) * gw + ix + x] = c;
        }
}

static int ret_cruza(Ret a, Ret b) { return a.l < b.r && b.l < a.r && a.t < b.b && b.t < a.b; }

/* o caminho inteiro do Tór (ida e volta) dentro da união do palco e sem encostar no Domm; o arco da volta
   encolhe até caber */
static int wk_caminho_ok(Pet *p) {
    Wakanda *k = &p->wk;
    int px = px_de(p);
    Ret domm = { k->dx, k->dy, k->dx + p->w, k->dy + p->h };
    for (int fase = WK_IDA; fase <= WK_VOLTA; fase++) {
        int ok = 0;
        for (int a = 0; a < 4 && !ok; a++) {
            if (fase == WK_VOLTA) k->volta.arco = (float)((WK_ARCO_VOLTA * px) >> a) * (a < 3);
            else if (a) break;
            ok = 1;
            int n = fase == WK_IDA ? k->n_ida : k->n_volta;
            for (int t = 0; t <= n && ok; t++) {
                float x, y;
                wakanda_pos(p, fase, t, &x, &y);
                Ret r = { (int)x, (int)y, (int)x + p->w, (int)y + p->h };
                ok = no_palco(k->palco, k->npalco, (float)r.l, (float)r.t, p->w, p->h, 0) && !ret_cruza(r, domm);
            }
        }
        if (!ok) return 0;
    }
    return 1;
}

/* O feixe cai no monitor o (o outro, encostado no do Domm do lado lado), no meio dele; sem o (recuo), na borda
   do lado lado do monitor do Domm. O grupo inteiro (e o impacto) cabe no monitor do feixe, longe do Domm; o
   Tór sai do grupo, passa rente por cima da cabeça do Domm, para um pouco depois dele (dentro do monitor dele)
   e volta num arco alto. Na travessia, sobre a divisa ele voa numa altura que cabe nos dois monitores. */
static int wk_montar(Pet *p, const Ret *m, const Ret *o, int lado) {
    Wakanda *k = &p->wk;
    int px = px_de(p), w = p->w, h = p->h, x = k->dx, y = k->dy, s = -lado, meia = WK_IMPACTO_W / 2 * px;
    const Ret *a = o ? o : m;
    k->lado = lado;
    k->travessia = o != NULL;
    k->alvo = *a;
    k->palco[0] = *m;
    k->npalco = 1;
    if (o) { k->palco[1] = *o; k->npalco = 2; }
    k->fx = o ? (o->l + o->r) / 2 : lado > 0 ? m->r - meia - WK_MARGEM * px : m->l + meia + WK_MARGEM * px;
    k->chao = a->b;
    if (k->fx - meia < a->l || k->fx + meia > a->r) return 0; /* o impacto e os três cabem no monitor */
    if (k->chao - a->t < 4 * h) return 0;                     /* altura pro feixe, o machado erguido e a subida */
    if ((lado > 0 ? k->fx - meia - (x + w) : x - (k->fx + meia)) < WK_LONGE * px) return 0; /* longe do Domm */
    int gx = wk_gx(p), gy = wk_gy(p);
    float yp = (float)(y - WK_RENTE * px - h), y0 = (float)(gy - WK_PULO * px), yc = yp;
    float divisa = (float)(lado > 0 ? m->r : m->l);
    if (o) {
        float lo = (float)(m->t > o->t ? m->t : o->t), hi = (float)((m->b < o->b ? m->b : o->b) - h);
        if (hi < lo) return 0; /* sem faixa em comum pra passar de um monitor pro outro */
        yc = limite_f(yp, lo, hi);
    }
    for (int i = 0; i < 4; i++) {
        int alem = i < 3 ? WK_ALEM >> i : 0;
        float xe = (float)(lado > 0 ? x - alem * px - w : x + w + alem * px);
        if (xe < m->l || xe + w > m->r) continue;
        /* ida, na direção s: a frente do quadro é a borda do lado s */
        float x0 = (float)gx, d = xe - x0, fr = s > 0 ? (float)w : 0, tr = s > 0 ? 0 : (float)w;
#define EF(tx) limite_f(((tx) - x0) / d, 0, 1)
        float e_domm = EF((float)(lado > 0 ? x + w + 8 * px : x - 8 * px) - fr); /* a frente chega perto do Domm */
        if (o) {
            float a1 = limite_f(EF(divisa - fr), 0.05f, 0.35f), b0 = EF(divisa - tr), b1 = e_domm;
            if (b1 < b0 + 0.05f) b1 = b0 + 0.05f;
            k->ida = (Rota){ x0, xe, y0, yc, yp, 0, a1, b0, b1, 0 };
        } else
            k->ida = (Rota){ x0, xe, y0, yp, yp, 0, limite_f(e_domm, 0.05f, 0.35f), 1, 1, 0 };
#undef EF
        k->n_ida = limite_i(WK_T_IDA_MIN + (int)((abs_f(d) - 1000) / 100), WK_T_IDA_MIN, WK_T_IDA_MAX);
        /* volta, na direção lado: na altura da passagem até a borda de trás sair de cima do Domm, aí desce
           (na travessia, pra altura comum antes da divisa e pro chão depois dela) */
        float dv = (float)gx - xe, fv = lado > 0 ? (float)w : 0, tv = lado > 0 ? 0 : (float)w;
#define EV(tx) limite_f(((tx) - xe) / dv, 0, 1)
        float a0 = EV((float)(lado > 0 ? x + w : x) - tv);
        if (o) {
            float a1 = EV(divisa - fv), b0 = EV(divisa - tv);
            if (a1 < a0 + 0.05f) a1 = a0 + 0.05f;
            k->volta = (Rota){ xe, (float)gx, yp, yc, (float)gy, a0, a1, b0, 1, 0 };
        } else
            k->volta = (Rota){ xe, (float)gx, yp, (float)gy, (float)gy, a0, 1, 1, 1, 0 };
#undef EV
        k->n_volta = WK_T_VOLTA;
        if (wk_caminho_ok(p)) return 1;
    }
    return 0;
}

/* dois monitores lado a lado, encostados, com o mesmo dpi: o feixe cai no outro; o lado com mais espaço primeiro */
static int wk_travessia(Pet *p, const Telas *t, int k) {
    const Ret *m = &t->r[k];
    int x = p->wk.dx, pref = m->r - (x + p->w) >= x - m->l ? 1 : -1;
    for (int i = 0; i < 2; i++) {
        int lado = i ? -pref : pref;
        for (int o = 0; o < t->n; o++) {
            const Ret *r = &t->r[o];
            if (o == k || (lado > 0 ? r->l != m->r : r->r != m->l)) continue;
            if (t->dpi[o] && t->dpi[k] && t->dpi[o] != t->dpi[k]) continue; /* escala diferente: recuo */
            if (wk_montar(p, m, r, lado)) return 1;
        }
    }
    return 0;
}

/* recuo (um monitor, empilhados, dpi diferente, ou sem caminho até o outro): na borda do lado com mais espaço */
static int wk_recuo(Pet *p, const Ret *m) {
    int x = p->wk.dx, pref = m->r - (x + p->w) >= x - m->l ? 1 : -1;
    return wk_montar(p, m, NULL, pref) || wk_montar(p, m, NULL, -pref);
}

/* começa se cabe daqui: o Domm inteiro dentro de um monitor, o feixe no outro ou na borda oposta */
int wakanda_comecar(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
    Wakanda *k = &p->wk;
    int x = (int)p->x, y = (int)p->y, pes = y + p->h;
    int i = tela_em(t, x, pes - 1);
    if (i < 0 || tela_em(t, x + p->w - 1, pes - 1) != i) return 0;
    *k = (Wakanda){ .tela = t->r[i], .dx = x, .dy = y, .semente = rnd(), .telas = *t };
    if (!wk_travessia(p, t, i) && !wk_recuo(p, &t->r[i])) return 0;
    k->ceu = ceu_de(t, k->palco, k->npalco, k->tela);
    wk_fase(k, WK_DESCE, WK_T_DESCE);
    p->dir = k->lado; /* olha pro feixe */
    p->raio.fase = RAIO_WAKANDA;
    p->raio.bordao = -1;
    return 1;
}

static int wk_duracao(const Wakanda *k, int fase) {
    static const int N[N_WK] = { WK_T_DESCE, WK_T_CHEGOU, WK_T_SOME, WK_T_PAUSA, WK_T_ERGUE, 0, 0, WK_T_POUSO, WK_T_DESCE2,
                                 WK_T_CHEGOU2, WK_T_SOBE, WK_T_SOME2 };
    return fase == WK_IDA ? k->n_ida : fase == WK_VOLTA ? k->n_volta : N[fase];
}

void wakanda_tick(Pet *p) {
    Wakanda *k = &p->wk;
    int px = px_de(p);
    /* o Domm mudou de lugar (tábua arrastada com ele em cima) ou o pedido sumiu: acaba */
    if ((int)p->x != k->dx || (int)p->y != k->dy || !p->raio.manual) {
        p->raio.manual = 0;
        k->capa = 0;
        voltar_ao_normal(p);
        return;
    }
    if (++k->t >= k->n) {
        if (k->fase == WK_SOME2) { /* acabou: volta ao normal (digitando, o raio) */
            p->raio.manual = 0;
            k->capa = 0;
            voltar_ao_normal(p);
            return;
        }
        wk_fase(k, k->fase + 1, wk_duracao(k, k->fase + 1));
    }
    /* a capa: sobe com o Tór perto; baixa quando ele já voltou pro lado do grupo e se afastou */
    if (k->fase == WK_IDA || k->fase == WK_VOLTA) {
        float x, y;
        wakanda_pos(p, k->fase, k->t, &x, &y);
        Ret tor = { (int)x, (int)y, (int)x + p->w, (int)y + p->h };
        if (wk_gap(p, tor) < WK_CAPA_PERTO * px) k->capa = 1;
        else if (k->fase == WK_VOLTA && (k->lado > 0 ? tor.l >= k->dx + p->w : tor.r <= k->dx)) k->capa = 0;
    } else k->capa = 0;
}

/* ---------- Cena do martelo (ACAO_RAIO: só pelo item do menu) ---------- */

int pet_em_martelo(const Pet *p) {
    return !p->desligado && p->est == E_ARREMESSO && p->acao == ACAO_RAIO && p->raio.fase == RAIO_MARTELO;
}

/* o portal fica a cena inteira (abre no começo e fecha no fim): enquanto ela dura, as janelas existem */
int pet_martelo_visivel(const Pet *p) { return pet_em_martelo(p); }

/* Rede de segurança do main (vigiar_luta), não o fim normal da cena: como o wakanda_abortar */
void martelo_abortar(Pet *p) {
    p->luta_pedida = CENA_NENHUMA;
    if (!pet_em_martelo(p)) return;
    p->raio.fase = RAIO_INICIO;
    p->raio.t = 0;
    p->raio.bordao = -1;
    p->raio.manual = 0;
    p->raio.cena = CENA_NENHUMA;
    p->vx = p->vy = 0;
    mudar(p, p->trabalhando ? E_TRABALHANDO : E_PARADO, 0);
}

static const int MT_N[N_MT] = { MT_T_ABRE, MT_T_SAEM, MT_T_SOCO, MT_T_ARCO, MT_T_PRENDE, MT_T_EMPURRA, MT_T_TREME, MT_T_VOA,
                                MT_T_VOLTA, MT_T_SABIA, MT_T_AVANCA, MT_T_TROCA, MT_T_RAIO, MT_T_EMPURRAO, MT_T_RECUA,
                                MT_T_DESCE, MT_T_CHEGA, MT_T_SOBE, MT_T_SOME, MT_T_RI, MT_T_ENTRA, MT_T_FECHA };

/* o empurrão, o martelo tremendo, o "Eu sabia!", a troca de golpes, os raios e a risada a 10 fps; o resto a 30 */
int mt_rapida(int fase) {
    return fase != MT_EMPURRA && fase != MT_TREME && fase != MT_SABIA && fase != MT_TROCA && fase != MT_RAIO && fase != MT_RI;
}

static void mt_fase(Martelo *k, int fase) {
    k->fase = fase;
    k->t = 0;
    k->n = MT_N[fase];
}

static int arred(float v) { return (int)(v < 0 ? v - 0.5f : v + 0.5f); }

int martelo_x(const Pet *p, float u, int w) {
    const Martelo *k = &p->mt;
    int px = px_de(p);
    return k->lado > 0 ? k->x0 + arred(u * (float)px) : k->x0 - arred((u + (float)w) * (float)px);
}

static float mt_lerp(float a, float b, float e) { return a + (b - a) * e; }
static float mt_freia(float e) { return 1 - (1 - e) * (1 - e); } /* sai rápido e chega freando */
static float mt_arco(float h, float e) { return h * 4 * e * (1 - e); }

/* onde cada coisa fica: u (borda de perto), altura dos pés acima do chão (pixels do sprite), subida no feixe (pixels
   da tela), folha e quadro, giro, virado pra longe do Domm (f = 1) ou pra ele (f = -1), largura e altura */
typedef struct { float u, lev; int sobe, folha, quadro, giro, f, w, h; } MtPose;

#define MT_MARTELO_U0 (MT_U_SAI_TOR + TOR_FACE + 1 - MARTELO_T) /* o martelo na mão do Tór (TQ_AVANCO), quando o soco o solta */
#define MT_MARTELO_LEV0 1
/* o queixo do Tanus prendendo o Tór (virado pro Domm): o meio do martelo encosta nele */
#define MT_QUEIXO_U (MT_U_TANUS + TANUS_W - 1 - MT_QUEIXO_X - MARTELO_T / 2)
#define MT_QUEIXO_LEV (TANUS_H - 1 - MT_QUEIXO_Y - MARTELO_T / 2)
#define MT_MAO_U (MT_U_CAP + MT_MAO_X)               /* a mão erguida do Capitão (CPQ_PEGA, virado pra longe) */
#define MT_MAO_LEV (SPR_H_MT - MT_MAO_Y - MARTELO_T)
#define SPR_H_MT 16

/* empurrão: os dois quadros do Tanus e do Tór trocam juntos a cada 0,3 s */
static int mt_empurra(int tempo) { return (tempo / 9) % 2; }

/* na subida do feixe, um depois do outro, acelerando: quanto já subiu, em pixels da tela */
static int mt_subida(const Martelo *k, int t, int atraso) {
    float u = limite_f((float)(t - atraso) / (float)(MT_T_SOBE - MT_SOBE_ATRASO - 2), 0, 1);
    return (int)((float)(k->chao - k->alvo.t) * u * u);
}

static int mt_pose(const Pet *p, int a, int f, int t, int tempo, MtPose *o) {
    const Martelo *k = &p->mt;
    int n = MT_N[f];
    float e = (float)(t + 1) / (float)n;
    *o = (MtPose){ 0, 0, 0, 0, 0, 0, 1, 0, 0 };
    switch (a) {
    case MTA_PORTAL:
        *o = (MtPose){ MT_U_PORTAL, 0, 0, MTF_PORTAL, 0, 0, -1, PORTAL_W, PORTAL_H };
        if (f == MT_ABRE) o->quadro = t < 6 ? PTQ_ABRE1 : t < 12 ? PTQ_ABRE2 : PTQ_ABRE3;
        else if (f == MT_FECHA) o->quadro = t < 6 ? PTQ_ABRE3 : t < 12 ? PTQ_ABRE2 : PTQ_ABRE1;
        else o->quadro = (tempo / 6) % 2 ? PTQ_PORTAL2 : PTQ_PORTAL1;
        return 1;
    case MTA_TOR:
        o->w = MT_TOR_W;
        o->h = SPR_H_MT;
        o->u = MT_U_TOR;
        if (f == MT_ABRE || f >= MT_SOME) return 0;
        if (f == MT_SAEM || f == MT_SOCO) { /* de frente pro Tanus, recuando na briga */
            o->folha = MTF_TOR;
            o->quadro = TQ_AVANCO;
            o->u = f == MT_SAEM ? mt_lerp(MT_U_ENTRA_TOR, MT_U_SAI_TOR, e) : MT_U_SAI_TOR;
            return 1;
        }
        if (f == MT_ARCO) { /* o soco o joga num arco, girando */
            o->folha = MTF_TOR;
            o->quadro = TQ_ARREMESSADO;
            o->giro = 3 - (t / 3) % 4;
            o->u = mt_lerp(MT_U_SAI_TOR, MT_U_TOR, e);
            o->lev = mt_arco(MT_ARCO_TOR, e);
            if ((o->giro & 1) && o->lev < (MT_TOR_W - SPR_H_MT) / 2) o->giro = (o->giro + 1) % 4; /* de lado, rente ao chão, passaria dele */
            return 1;
        }
        o->f = -1;
        o->folha = MTF_TORC;
        if (f == MT_PRENDE) o->quadro = TCQ_PRESO1;
        else if (f <= MT_VOA) o->quadro = mt_empurra(tempo) ? TCQ_PRESO2 : TCQ_PRESO1;
        else if (f == MT_VOLTA || (f == MT_SABIA && t < MT_SABIA_FALA)) o->quadro = TCQ_SURPRESO;
        else if (f <= MT_EMPURRAO) o->quadro = TCQ_SABIA;
        else { /* de pé (o quadro pousado da Wakanda), virado pro Tanus, até subir no feixe */
            o->f = 1;
            o->folha = MTF_TORM;
            o->quadro = TMQ_POUSADO;
            if (f == MT_SOBE) o->sobe = mt_subida(k, t, 0);
        }
        return 1;
    case MTA_TANUS:
        o->w = TANUS_W;
        o->h = TANUS_H;
        o->folha = MTF_TANUS;
        o->f = -1;
        o->quadro = TNQ_PARADO;
        o->u = MT_U_GOLPE;
        switch (f) {
        case MT_ABRE: case MT_FECHA: return 0;
        case MT_SAEM: o->u = mt_lerp(MT_U_ENTRA, MT_U_SAI_TANUS, e); break;
        case MT_SOCO: o->u = MT_U_SAI_TANUS; o->quadro = t < 6 ? TNQ_SOCO1 : TNQ_SOCO2; break;
        case MT_ARCO: o->u = MT_U_SAI_TANUS; o->quadro = t < 6 ? TNQ_SOCO2 : TNQ_PARADO; break;
        case MT_PRENDE: /* anda até o Tór, balançando */
            o->u = mt_lerp(MT_U_SAI_TANUS, MT_U_TANUS, e);
            o->lev = (float)((t / 3) % 2);
            break;
        case MT_EMPURRA: case MT_TREME: case MT_VOA:
            o->u = MT_U_TANUS;
            o->quadro = mt_empurra(tempo) ? TNQ_EMPURRA2 : TNQ_EMPURRA1;
            break;
        case MT_VOLTA: { /* atingido, vai pra trás freando */
            float s = limite_f((float)(t + 1) / 15.0f, 0, 1);
            o->u = MT_U_TANUS + MT_RECUO_GOLPE * mt_freia(s);
            o->quadro = t < 15 ? TNQ_ATINGIDO : TNQ_PARADO;
            break;
        }
        case MT_TROCA: { static const int Q[4] = { TNQ_DEFENDE, TNQ_DEFENDE, TNQ_SOCO1, TNQ_SOCO2 }; o->quadro = Q[(t / 2) % 4]; break; }
        case MT_RAIO: o->quadro = TNQ_DEFENDE; break;
        case MT_EMPURRAO: o->quadro = t < 6 ? TNQ_SOCO1 : TNQ_SOCO2; break;
        case MT_RECUA: o->quadro = t < 6 ? TNQ_SOCO2 : TNQ_PARADO; break;
        case MT_RI: o->quadro = TNQ_RI; break;
        case MT_ENTRA: o->f = 1; o->u = mt_lerp(MT_U_GOLPE, MT_U_ENTRA, e); break;
        default: break;
        }
        return 1;
    case MTA_CAP:
        o->w = CAP_W;
        o->h = SPR_H_MT;
        o->folha = MTF_CAP;
        o->quadro = CPQ_PARADO;
        if (f < MT_VOLTA || f > MT_SOBE) return 0;
        switch (f) {
        case MT_VOLTA: /* chega correndo, freando, quando o martelo chega */
            o->u = MT_U_CAP - MT_CORRIDA + MT_CORRIDA * mt_freia(e);
            o->quadro = (tempo / 3) % 2 ? CPQ_CORRE2 : CPQ_CORRE1;
            break;
        case MT_SABIA: o->u = MT_U_CAP; o->quadro = CPQ_PEGA; break;
        case MT_AVANCA:
            o->u = mt_lerp(MT_U_CAP, MT_U_CAP_TROCA, e);
            o->quadro = (tempo / 3) % 2 ? CPQ_CORRE2 : CPQ_CORRE1;
            break;
        case MT_TROCA: { static const int Q[4] = { CPQ_MARTELO1, CPQ_MARTELO2, CPQ_ESCUDO, CPQ_ESCUDO }; o->u = MT_U_CAP_TROCA; o->quadro = Q[(t / 2) % 4]; break; }
        case MT_RAIO: o->u = MT_U_CAP_TROCA; o->quadro = t % 2 ? CPQ_RAIO2 : CPQ_RAIO1; break;
        case MT_EMPURRAO:
            if (t < 6) { o->u = MT_U_CAP_TROCA; o->quadro = CPQ_RAIO1; break; }
            o->u = MT_U_CAP_TROCA - (MT_U_CAP_TROCA - MT_U_CAP_EMPURRADO) * mt_freia((float)(t - 5) / (float)(n - 6));
            o->quadro = CPQ_EMPURRADO;
            break;
        case MT_RECUA: /* recua correndo pra perto do Tór */
            o->f = -1;
            o->u = mt_lerp(MT_U_CAP_EMPURRADO, MT_U_CAP_FEIXE, e);
            o->quadro = (tempo / 3) % 2 ? CPQ_CORRE2 : CPQ_CORRE1;
            break;
        default: /* no feixe, ao lado do Tór */
            o->u = MT_U_CAP_FEIXE;
            if (f == MT_SOBE) o->sobe = mt_subida(k, t, MT_SOBE_ATRASO);
            break;
        }
        return 1;
    default: /* o martelo */
        o->w = o->h = MARTELO_T;
        o->folha = MTF_MARTELO;
        o->quadro = MTQ_CHAO1;
        o->u = MT_U_MARTELO;
        if (f < MT_ARCO || f > MT_VOLTA) return 0;
        if (f == MT_ARCO) { /* sai da mão do Tór e cai mais longe, girando */
            o->f = -1;
            o->u = mt_lerp(MT_MARTELO_U0, MT_U_MARTELO, e);
            o->lev = mt_lerp(MT_MARTELO_LEV0, 0, e) + mt_arco(MT_ARCO_SOLTA, e);
            o->quadro = t == n - 1 ? MTQ_CHAO1 : MTQ_GIRA1 + (t / 2) % 4;
        } else if (f == MT_TREME) o->quadro = t % 2 ? MTQ_CHAO2 : MTQ_CHAO1;
        else if (f == MT_VOA) { /* levanta girando e acerta o queixo do Tanus */
            o->u = mt_lerp(MT_U_MARTELO, MT_QUEIXO_U, e);
            o->lev = mt_lerp(0, MT_QUEIXO_LEV, e) + mt_arco(MT_ARCO_VOA, e);
            o->quadro = MTQ_GIRA1 + (t / 2) % 4;
        } else if (f == MT_VOLTA) { /* volta num arco alto pra mão do Capitão */
            o->u = mt_lerp(MT_QUEIXO_U, MT_MAO_U, e);
            o->lev = mt_lerp(MT_QUEIXO_LEV, MT_MAO_LEV, e) + mt_arco(MT_ARCO_VOLTA, e);
            o->quadro = t == n - 1 ? MTQ_GIRA1 : MTQ_GIRA1 + (t / 2) % 4;
        }
        return 1;
    }
}

static int mt_ator_em(const Pet *p, int a, int f, int t, int tempo, MarteloAtor *m) {
    MtPose o;
    if (a < 0 || a >= N_MTA || !mt_pose(p, a, f, t, tempo, &o)) return 0;
    const Martelo *k = &p->mt;
    int px = px_de(p), l = martelo_x(p, o.u, o.w), b = k->chao - arred(o.lev * (float)px) - o.sobe;
    if (o.sobe && b <= k->alvo.t) return 0; /* sumiu no alto do feixe */
    *m = (MarteloAtor){ { l, b - o.h * px, l + o.w * px, b }, o.folha, o.quadro, o.giro, o.f * k->lado < 0 };
    return 1;
}

int martelo_ator(const Pet *p, int a, MarteloAtor *m) {
    MarteloAtor tmp;
    if (!pet_martelo_visivel(p)) return 0;
    return mt_ator_em(p, a, p->mt.fase, p->mt.t, p->mt.tempo, m ? m : &tmp);
}

int martelo_balao(const Pet *p, int *ax, int *ay, int *afasta) {
    MarteloAtor m;
    if (!pet_em_martelo(p) || p->mt.fase != MT_SABIA || p->mt.t < MT_SABIA_FALA || !martelo_ator(p, MTA_TOR, &m)) return 0;
    int px = px_de(p);
    if (ax) *ax = (m.r.l + m.r.r) / 2;
    if (ay) *ay = m.r.t + 2 * px;
    if (afasta) *afasta = -p->mt.lado; /* pro lado do Capitão, longe do Tanus */
    return 1;
}

/* o caminho inteiro de todos os atores dentro do monitor da cena (na subida do feixe, só os lados e o chão: eles
   saem pelo alto) e sem encostar no Domm */
static int mt_caminho_ok(const Pet *p) {
    const Martelo *k = &p->mt;
    const Ret *a = &k->alvo;
    int px = px_de(p);
    Ret domm = { k->dx, k->dy, k->dx + p->w, k->dy + p->h };
    for (int f = 0; f < N_MT; f++)
        for (int t = 0; t < MT_N[f]; t++)
            for (int i = 0; i < N_MTA; i++) {
                MarteloAtor m;
                if (!mt_ator_em(p, i, f, t, 0, &m)) continue;
                int folga = m.giro & 1 ? (MT_TOR_W - SPR_H_MT) / 2 * px : 0;
                if (m.r.l < a->l || m.r.r > a->r || m.r.b + folga > a->b || (f != MT_SOBE && m.r.t - folga < a->t)) return 0;
                if (ret_cruza(m.r, domm)) return 0;
            }
    return 1;
}

/* A cena no monitor o (o outro, encostado no do Domm do lado lado), centrada nele; sem o (recuo), na borda do lado
   lado do monitor do Domm. Toda ela (da corrida do Capitão ao portal, e o feixe) cabe no monitor da cena, longe do
   Domm, com altura pros arcos e o feixe. */
static int mt_montar(Pet *p, const Ret *m, const Ret *o, int lado) {
    Martelo *k = &p->mt;
    int px = px_de(p), x = k->dx, w = p->w;
    const Ret *a = o ? o : m;
    k->lado = lado;
    k->travessia = o != NULL;
    k->alvo = *a;
    k->palco[0] = *m;
    k->npalco = 1;
    if (o) { k->palco[1] = *o; k->npalco = 2; }
    if (o) k->x0 = (o->l + o->r) / 2 - lado * (MT_U_FIM / 2) * px;
    else k->x0 = lado > 0 ? m->r - (MT_U_FIM + MT_MARGEM) * px : m->l + (MT_U_FIM + MT_MARGEM) * px;
    k->chao = a->b;
    if (k->chao - a->t < 4 * p->h) return 0; /* altura pros arcos, o balão e o feixe */
    int l = martelo_x(p, -MT_CORRIDA, MT_CORRIDA + MT_U_FIM), r = l + (MT_CORRIDA + MT_U_FIM) * px;
    if (l < a->l || r > a->r) return 0;
    int cl = martelo_x(p, MT_U_CAP - MT_CORRIDA, CAP_W); /* de onde o Capitão sai correndo */
    if ((lado > 0 ? cl - (x + w) : x - (cl + CAP_W * px)) < MT_LONGE * px) return 0;
    int fx = lado > 0 ? k->x0 + MT_FEIXE_U * px : k->x0 - MT_FEIXE_U * px, meia = WK_FEIXE_W * px / 2;
    if (fx - meia < a->l || fx + meia > a->r) return 0; /* o feixe e o impacto */
    return mt_caminho_ok(p);
}

/* dois monitores lado a lado, encostados, com o mesmo dpi: a cena no outro; o lado com mais espaço primeiro */
static int mt_travessia(Pet *p, const Telas *t, int k) {
    const Ret *m = &t->r[k];
    int x = p->mt.dx, pref = m->r - (x + p->w) >= x - m->l ? 1 : -1;
    for (int i = 0; i < 2; i++) {
        int lado = i ? -pref : pref;
        for (int o = 0; o < t->n; o++) {
            const Ret *r = &t->r[o];
            if (o == k || (lado > 0 ? r->l != m->r : r->r != m->l)) continue;
            if (t->dpi[o] && t->dpi[k] && t->dpi[o] != t->dpi[k]) continue; /* escala diferente: recuo */
            if (mt_montar(p, m, r, lado)) return 1;
        }
    }
    return 0;
}

/* recuo (um monitor, empilhados, dpi diferente, ou sem lugar no outro): na borda do lado com mais espaço */
static int mt_recuo(Pet *p, const Ret *m) {
    int x = p->mt.dx, pref = m->r - (x + p->w) >= x - m->l ? 1 : -1;
    return mt_montar(p, m, NULL, pref) || mt_montar(p, m, NULL, -pref);
}

/* começa se cabe daqui: o Domm inteiro dentro de um monitor, a cena no outro ou na ponta oposta do dele */
int martelo_comecar(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
    Martelo *k = &p->mt;
    int x = (int)p->x, y = (int)p->y, pes = y + p->h;
    int i = tela_em(t, x, pes - 1);
    if (i < 0 || tela_em(t, x + p->w - 1, pes - 1) != i) return 0;
    *k = (Martelo){ .tela = t->r[i], .dx = x, .dy = y, .semente = rnd(), .telas = *t };
    if (!mt_travessia(p, t, i) && !mt_recuo(p, &t->r[i])) return 0;
    k->ceu = ceu_de(t, k->palco, k->npalco, k->tela);
    mt_fase(k, MT_ABRE);
    p->dir = k->lado; /* assiste virado pra cena */
    p->raio.fase = RAIO_MARTELO;
    p->raio.bordao = -1;
    return 1;
}

void martelo_tick(Pet *p) {
    Martelo *k = &p->mt;
    /* o Domm mudou de lugar (tábua arrastada com ele em cima) ou o pedido sumiu: acaba */
    if ((int)p->x != k->dx || (int)p->y != k->dy || !p->raio.manual) {
        p->raio.manual = 0;
        voltar_ao_normal(p);
        return;
    }
    k->tempo += mt_rapida(k->fase) ? 1 : 3;
    if (++k->t >= k->n) {
        if (k->fase == MT_FECHA) { /* o portal fechou: volta ao normal (digitando, o raio) */
            p->raio.manual = 0;
            voltar_ao_normal(p);
            return;
        }
        mt_fase(k, k->fase + 1);
    }
}

/* ---------- Lutar agora (menu da bandeja) ---------- */

int pet_pode_lutar_agora(const Pet *p) {
    return !p->desligado && p->acao == ACAO_RAIO && p->est != E_ARREMESSO && p->est != E_PEGO && !p->luta_pedida;
}

int pet_lutando_a_mao(const Pet *p) {
    return p->luta_pedida || (p->est == E_ARREMESSO && p->acao == ACAO_RAIO && p->raio.manual && !p->desligado);
}

/* o pedido de uma cena do menu (CENA_*): na hora, no chão; no ar, ao pousar; dormindo, acorda */
static int pedir_cena(Pet *p, int cena, const Telas *t, unsigned (*rnd)(void)) {
    if (!pet_pode_lutar_agora(p)) return 0;
    p->sono_pendente = 0;
    p->luta_pedida = cena;
    if (p->est == E_VOANDO) { voo_descer(p); return 1; } /* desce flutuando e luta ao pousar */
    if (p->est == E_ESCALANDO) { soltar_da_parede(p); return 1; }
    if (p->escada.ativa) { /* as tábuas somem: em cima de uma, ele cai e luta ao pousar */
        int no_chao = p->escada.atual < 0 && p->est != E_SALTO;
        escada_encerrar(p);
        if (!no_chao) {
            if (p->est != E_SALTO) { p->vy = 0; mudar(p, E_CAINDO, 0); }
            return 1;
        }
    }
    if (pet_no_ar(p)) return 1; /* caindo ou pulando: ao pousar */
    voltar_ao_normal(p);        /* no chão (ou dormindo: acorda): consome o pedido e já começa */
    raio_inicio(p, t, rnd);
    return 1;
}

int pet_lutar_agora(Pet *p, const Telas *t, unsigned (*rnd)(void)) { return pedir_cena(p, CENA_LUTA, t, rnd); }

/* as cenas são do mesmo bicho e usam o mesmo E_ARREMESSO: com uma em cena (ou pendente), as outras esperam */
int pet_pode_wakanda(const Pet *p) { return pet_pode_lutar_agora(p); }

int pet_wakanda_agora(Pet *p, const Telas *t, unsigned (*rnd)(void)) { return pedir_cena(p, CENA_WAKANDA, t, rnd); }

/* a terceira cena do mesmo bicho: com qualquer uma em cena (ou pendente), fica esperando como as outras */
int pet_pode_martelo(const Pet *p) { return pet_pode_lutar_agora(p); }

int pet_martelo_agora(Pet *p, const Telas *t, unsigned (*rnd)(void)) { return pedir_cena(p, CENA_MARTELO, t, rnd); }


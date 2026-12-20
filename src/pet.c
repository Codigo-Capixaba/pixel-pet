#include "pet_interno.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

static int cobre_x(const Ret *r, int x) { return x >= r->l && x < r->r; }

int tela_em(const Telas *t, int x, int y) {
    for (int i = 0; i < t->n; i++) {
        const Ret *r = &t->r[i];
        if (x >= r->l && x < r->r && y >= r->t && y < r->b) return i;
    }
    return -1;
}

static int tela_mais_proxima(const Telas *t, int x, int y) {
    int melhor = 0;
    long long dmin = LLONG_MAX;
    for (int i = 0; i < t->n; i++) {
        const Ret *r = &t->r[i];
        long long dx = x < r->l ? r->l - x : x >= r->r ? x - r->r + 1 : 0;
        long long dy = y < r->t ? r->t - y : y >= r->b ? y - r->b + 1 : 0;
        if (dx * dx + dy * dy < dmin) { dmin = dx * dx + dy * dy; melhor = i; }
    }
    return melhor;
}

int superficie_abaixo(int x_centro, int y_pes, const Ret *janelas, int n, const Telas *t) {
    int chao = INT_MAX;
    /* base de uma tela é chão só se não houver outra tela logo abaixo (telas empilhadas) */
    for (int i = 0; i < t->n; i++) {
        const Ret *m = &t->r[i];
        if (cobre_x(m, x_centro) && m->b >= y_pes && m->b < chao && tela_em(t, x_centro, m->b) < 0) chao = m->b;
    }
    if (chao == INT_MAX) chao = t->r[tela_mais_proxima(t, x_centro, y_pes)].b;

    for (int i = 0; i < n; i++) {
        const Ret *w = &janelas[i];
        if (!cobre_x(w, x_centro) || w->t >= chao || w->t < y_pes) continue;
        int k = tela_em(t, x_centro, w->t);
        if (k < 0 || w->t <= t->r[k].t) continue; /* fora das telas ou maximizada */
        /* topo escondido atrás de uma janela mais acima na ordem z não é superfície */
        int coberto = 0;
        for (int j = 0; j < i && !coberto; j++)
            coberto = cobre_x(&janelas[j], x_centro) && janelas[j].t < w->t && janelas[j].b >= w->t;
        if (!coberto) chao = w->t;
    }
    return chao;
}

/* as duas pontas do corpo na altura y precisam estar em alguma tela (pode ser em telas diferentes) */
static int cabe(const Telas *t, float x, int w, int y) {
    return tela_em(t, (int)x, y) >= 0 && tela_em(t, (int)x + w - 1, y) >= 0;
}

/* traz o retângulo pra dentro da tela mais próxima se alguma ponta estiver fora */
static void encaixar(const Telas *t, float *x, float *y, int w, int h) {
    if (cabe(t, *x, w, (int)*y) && cabe(t, *x, w, (int)*y + h - 1)) return;
    const Ret *m = &t->r[tela_mais_proxima(t, (int)*x + w / 2, (int)*y + h / 2)];
    if (*x < m->l) *x = (float)m->l;
    if (*x + w > m->r) *x = (float)(m->r - w);
    if (*y < m->t) *y = (float)m->t;
    if (*y + h > m->b) *y = (float)(m->b - h);
}

void mudar(Pet *p, Estado e, int duracao) {
    p->est = e;
    p->tempo_estado = 0;
    p->duracao = duracao;
    p->seguindo = 0;
    p->indo_janela = 0;
    p->indo_escalar = 0;
    p->cama = 0;
    if (e != E_STANDBY) p->standby_matiz = 0;
}

/* "arremessar" é a ação de digitação ligada no menu, seja a cesta ou o raio */
static int quer_arremessar(const Pet *p) { return p->arremessar && p->digitando && !p->desligado; }

/* voo, rede, batida no aro, queda e quiques da volta; mira e comemoração são no chão. O raio é todo no chão. */
static int arremesso_no_ar(const Pet *p) {
    return p->est == E_ARREMESSO && p->acao == ACAO_CESTA && p->arr.fase != ARR_INICIO && p->arr.fase != ARR_MIRA
        && p->arr.fase != ARR_FESTA;
}

/* o raio saiu da mão e ainda não acabou de explodir: 30 fps e clique não interrompe */
static int raio_voando(const Pet *p) {
    return p->est == E_ARREMESSO && p->acao == ACAO_RAIO && p->raio.fase == RAIO_DISPARO;
}

/* a cesta (ou o lado do raio) é escolhida no primeiro tick: precisa das telas e do chão */
static void comecar_arremesso(Pet *p) {
    p->arr.fase = ARR_INICIO;
    p->arr.t = 0;
    p->raio.fase = RAIO_INICIO;
    p->raio.t = 0;
    p->raio.bordao = -1;
    p->raio.manual = 0;
    p->raio.cena = CENA_NENHUMA;
    p->arroto.fase = ARR_FOGO_INICIO;
    p->arroto.t = 0;
    p->arroto.n = ARROTO_T_INICIO;
    p->arroto.lado = p->dir ? p->dir : 1;
    p->arroto.bordao = -1;
    p->arroto.manual = 0;
    p->vx = p->vy = 0;
    mudar(p, E_ARREMESSO, 0);
}

/* Lutar agora (ou a Chegada em Wakanda) pedido no ar: pousou (ou acordou), a cena começa; digitando, a
   próxima coisa é a cesta (se coube aqui); senão o notebook ou parado */
void voltar_ao_normal(Pet *p) {
    if (p->luta_pedida && p->acao == ACAO_RAIO && !p->escada.ativa && !p->desligado) {
        int cena = p->luta_pedida;
        p->luta_pedida = CENA_NENHUMA;
        comecar_arremesso(p);
        p->raio.manual = 1; /* o primeiro tick do raio tenta a cena, sem olhar a digitação */
        p->raio.cena = cena;
        return;
    }
    if (quer_arremessar(p) && !p->escada.ativa && !p->arr.sem_lugar) {
        comecar_arremesso(p);
        return;
    }
    mudar(p, p->trabalhando ? E_TRABALHANDO : E_PARADO, 0);
}

/* a caminho da janela de casa ou da parede: música, trabalho, digitação e avisos esperam */
static int com_destino(const Pet *p) { return p->indo_janela || p->indo_escalar; }

static int ocioso(const Pet *p) {
    if (p->cama) return 0; /* na cama da rotina só a música acorda */
    if (com_destino(p)) return 0;
    return p->est == E_PARADO || p->est == E_ANDANDO || p->est == E_SENTADO || p->est == E_DORMINDO
        || p->est == E_CORRENDO || p->est == E_CHUTANDO
        || p->est == E_SEGURANDO || p->est == E_LANCANDO || p->est == E_APROXIMANDO || p->est == E_IMPULSO;
}

/* estados em que a física de queda age (o voo e o arremesso têm a deles) */
static int com_gravidade(const Pet *p) { return p->est == E_CAINDO || p->est == E_SALTO || p->est == E_SAQUE; }

int escada_gerar(Escada *e, const Pet *p, const Telas *t, unsigned (*rnd)(void)) {
    int w = p->w, h = p->h, pw = 2 * w, ph = h / 4;
    int pes = (int)p->y + h, cx = (int)p->x + w / 2;
    int k = tela_em(t, cx, pes - 1);
    const Ret *m = &t->r[k >= 0 ? k : tela_mais_proxima(t, cx, pes - 1)];
    int lado = (rnd() & 1) ? 1 : -1, topo = pes;
    e->n = 0;
    e->atual = -1;
    e->ativa = 0;
    e->revelada = 0;
    while (e->n < MAX_PLAT) {
        int subida = 3 * h / 2 + (int)(rnd() % (unsigned)(h + 1));
        int desloc = w + (int)(rnd() % (unsigned)(2 * w + 1));
        int novo = topo - subida;
        /* folga pro ápice do pulo: pés 1 altura acima do alvo, cabeça ainda na tela */
        if (novo < m->t + 5 * h / 2) break;
        int l = cx + lado * desloc - pw / 2;
        if (l < m->l || l + pw > m->r) {
            lado = -lado;
            l = cx + lado * desloc - pw / 2;
        }
        if (l < m->l) l = m->l;
        if (l + pw > m->r) l = m->r - pw;
        e->r[e->n] = (Ret){ l, novo, l + pw, novo + ph };
        e->viva[e->n++] = 1;
        cx = l + pw / 2;
        topo = novo;
        lado = -lado;
    }
    if (e->n < 3) e->n = 0;
    return e->n;
}

int escada_visivel(const Escada *e, int i) {
    return i >= 0 && i < e->n && i <= e->revelada && e->viva[i];
}

int escada_vivas(const Escada *e, Ret *out) {
    int k = 0;
    for (int i = 0; i < e->n; i++)
        if (escada_visivel(e, i)) out[k++] = e->r[i];
    return k;
}

/* mesma ordem do pet_tick: vy += G, teto VY_MAX, y += vy */
static float proximo_vy(float vy) { vy += GRAVIDADE; return vy > VY_MAX ? VY_MAX : vy; }

void pet_saltar_para(Pet *p, const Ret *alvo) {
    float subida = (float)((int)p->y + p->h - alvo->t + p->h), vy0 = 0, alto;
    do {
        vy0 -= 1;
        float v = vy0, y = 0;
        alto = 0;
        while (v < 0) { v = proximo_vy(v); y += v; if (-y > alto) alto = -y; }
    } while (alto < subida);
    float v = vy0, pes = p->y + p->h, atrito = 1;
    int n = 0;
    do { v = proximo_vy(v); pes += v; atrito *= ATRITO_AR; n++; } while ((v < 0 || pes < alvo->t) && n < 500);
    /* o x anda vx, vx·a, vx·a²... por n ticks */
    float dx = (alvo->l + alvo->r) / 2.0f - (p->x + p->w / 2.0f);
    p->vx = dx * (1 - ATRITO_AR) / (1 - atrito);
    p->vy = vy0;
    mudar(p, E_SALTO, 0);
}

/* voando: daqui em diante só desce (flutuando) até pousar */
void voo_descer(Pet *p) {
    Voo *v = &p->voo;
    if (p->est != E_VOANDO || v->fase == VOO_DESCE) return;
    v->fase = VOO_DESCE;
    v->t = 0;
    v->x0 = p->x;
    v->y0 = p->y;
}

/* acaba o evento de subir: as tábuas somem (ele cai do degrau) ou, voando, ele desce e pousa */
void escada_encerrar(Pet *p) {
    Escada *e = &p->escada;
    for (int i = 0; i < e->n; i++) e->viva[i] = 0;
    e->ativa = e->pulou = 0;
    voo_descer(p);
}

void pet_plataforma_clicada(Pet *p, int i) {
    Escada *e = &p->escada;
    if (i < 0 || i >= e->n) return;
    e->viva[i] = 0;
    if (e->ativa && (i == e->atual || i == e->atual + 1)) escada_encerrar(p);
}

static int no_degrau(const Pet *p, const Ret *r) {
    int c = (int)p->x + p->w / 2;
    return (int)p->y + p->h == r->t && c >= r->l && c < r->r;
}

/* na hora do pouso: confere o degrau, some a de duas atrás e revela a próxima */
static void escada_pousou(Pet *p) {
    Escada *e = &p->escada;
    int prox = e->atual + 1;
    if (!escada_visivel(e, prox) || !no_degrau(p, &e->r[prox])) {
        escada_encerrar(p);
        return;
    }
    e->atual = prox;
    if (prox >= 2) e->viva[prox - 2] = 0;
    if (prox + 1 < e->n) e->revelada = prox + 1;
}

/* pet já no chão: avança o evento quando acaba a pose atual. 1 = cuidou do tick */
static int escada_passo(Pet *p, unsigned (*rnd)(void)) {
    Escada *e = &p->escada;
    int topo = e->atual == e->n - 1;
    if (topo && p->est == E_SENTADO) {
        /* já sai caindo: sentado sem chão o main desligaria o timer com ele no ar */
        if (--e->espera <= 0) { escada_encerrar(p); p->vy = 0; mudar(p, E_CAINDO, 0); }
        return 1;
    }
    if (p->tempo_estado < p->duracao) return p->est == E_POUSO || p->est == E_ACENO;
    if (p->est == E_ACENO && topo) {
        e->espera = 30 + (int)(rnd() % 21);
        mudar(p, E_SENTADO, 0);
        return 1;
    }
    if (p->est != E_POUSO) return 0;
    if (topo) {
        mudar(p, E_ACENO, 15);
        return 1;
    }
    if (!escada_visivel(e, e->atual + 1)) {
        escada_encerrar(p);
        voltar_ao_normal(p);
        return 1;
    }
    pet_saltar_para(p, &e->r[e->atual + 1]);
    e->pulou = 1;
    return 1;
}

/* tábua inteira na tela, com espaço pro pet em cima (topo na borda seria ignorado como maximizada) */
static Ret plat_na_tela(int l, int topo, int pw, int ph, int altura_pet, const Telas *t) {
    int k = tela_em(t, l + pw / 2, topo);
    const Ret *m = &t->r[k >= 0 ? k : tela_mais_proxima(t, l + pw / 2, topo)];
    if (l + pw > m->r) l = m->r - pw;
    if (l < m->l) l = m->l;
    if (topo + ph > m->b) topo = m->b - ph;
    if (topo < m->t + altura_pet) topo = m->t + altura_pet;
    return (Ret){ l, topo, l + pw, topo + ph };
}

int plat_criar(PlatUsuario *u, int cx, int cy, const Pet *p, const Telas *t) {
    int i = 0;
    for (int k = 0; k < MAX_PLAT_USUARIO; k++) {
        if (!u->viva[k]) { i = k; break; }
        if (u->idade[k] < u->idade[i]) i = k;
    }
    int pw = 2 * p->w;
    u->r[i] = plat_na_tela(cx - pw / 2, cy, pw, p->h / 4, p->h, t);
    u->viva[i] = 1;
    u->idade[i] = ++u->relogio;
    return i;
}

void plat_remover(PlatUsuario *u, int i) {
    if (i >= 0 && i < MAX_PLAT_USUARIO) u->viva[i] = 0;
}

int pet_em_cima(const Pet *p, const Ret *r) {
    int cx = (int)p->x + p->w / 2;
    return !pet_no_ar(p) && p->est != E_PEGO && (int)p->y + p->h == r->t && cobre_x(r, cx);
}

void pet_ver_tabua(Pet *p, const PlatUsuario *u) {
    p->na_tabua = 0;
    if (p->est == E_STANDBY) { /* quica nas tábuas em vez de pousar nelas */
        p->standby_nobst = 0;
        for (int i = 0; i < MAX_PLAT_USUARIO; i++)
            if (u->viva[i]) p->standby_obst[p->standby_nobst++] = u->r[i];
        return;
    }
    for (int i = 0; i < MAX_PLAT_USUARIO && !p->na_tabua; i++)
        if (u->viva[i] && pet_em_cima(p, &u->r[i])) { p->na_tabua = 1; p->tabua = u->r[i]; }
}

/* andando pra fora da tábua; já pendurado na ponta ainda pode voltar pro meio */
static int sai_da_tabua(const Pet *p, float dx) {
    if (!p->na_tabua) return 0;
    float nx = p->x + dx;
    return (dx < 0 && nx < p->tabua.l) || (dx > 0 && nx + p->w > p->tabua.r);
}

void plat_mover(PlatUsuario *u, int i, int l, int topo, const Telas *t, Pet *p, float vx, float vy) {
    if (i < 0 || i >= MAX_PLAT_USUARIO || !u->viva[i]) return;
    Ret antes = u->r[i];
    int levar = pet_em_cima(p, &antes);
    /* pra cima a tábua empurra ele; de lado ou pra baixo, rápido demais, ela escapa */
    float limite = PUXAO_RAPIDO * p->w;
    if (levar && (vx > limite || vx < -limite || vy > limite)) {
        levar = 0;
        p->sono_pendente = 0;
        p->vx = vx * 0.3f; /* o atrito ainda arrasta um pouco */
        p->vy = 0;
        mudar(p, E_CAINDO, 0);
    }
    u->r[i] = plat_na_tela(l, topo, antes.r - antes.l, antes.b - antes.t, p->h, t);
    if (levar) {
        p->x += (float)(u->r[i].l - antes.l);
        p->y += (float)(u->r[i].t - antes.t);
        /* centro na tábua não basta: meio corpo fora da tela trava o andar e o escalar */
        const Ret *m = &t->r[tela_mais_proxima(t, u->r[i].l + (u->r[i].r - u->r[i].l) / 2, u->r[i].t)];
        if (p->x + p->w > m->r) p->x = (float)(m->r - p->w);
        if (p->x < m->l) p->x = (float)m->l;
    }
}

int plat_vivas(const PlatUsuario *u, Ret *out) {
    int k = 0;
    for (int i = 0; i < MAX_PLAT_USUARIO; i++)
        if (u->viva[i]) out[k++] = u->r[i];
    return k;
}

static Caco *caco_livre(Cacos *k) {
    Caco *velho = &k->c[0];
    for (int i = 0; i < MAX_CACOS; i++) {
        if (!k->c[i].viva) return &k->c[i];
        if (k->c[i].ordem < velho->ordem) velho = &k->c[i];
    }
    return velho;
}

void cacos_quebrar(Cacos *k, const Ret *tabua, int px, unsigned (*rnd)(void)) {
    int colunas = (tabua->r - tabua->l) / px, meio = (tabua->l + tabua->r) / 2, ini = 0;
    for (int i = 0; i < CACOS_POR_TABUA; i++) {
        /* cortes no grid do sprite, com um pouco de variação pra não parecer régua */
        int fim = colunas * (i + 1) / CACOS_POR_TABUA;
        if (i < CACOS_POR_TABUA - 1) fim += (int)(rnd() % 3) - 1;
        if (fim <= ini) fim = ini + 1;
        if (i == CACOS_POR_TABUA - 1 || fim > colunas) fim = colunas;
        if (fim <= ini) break;
        Caco *c = caco_livre(k);
        int l = tabua->l + ini * px, w = (fim - ini) * px, lado = l + w / 2 < meio ? -1 : 1;
        if (l + w / 2 == meio) lado = (rnd() & 1) ? 1 : -1;
        *c = (Caco){ .x = (float)l, .y = (float)tabua->t, .w = w, .h = tabua->b - tabua->t, .sx = l - tabua->l,
                     .vx = (float)lado * (1.0f + (float)(rnd() % 30) / 10.0f), .vy = -4.0f - (float)(rnd() % 5),
                     .viva = 1, .ordem = ++k->relogio };
        ini = fim;
    }
}

void caco_tick(Caco *c, int chao_y, const Telas *t) {
    if (!c->viva) return;
    if (c->pousou) {
        if (c->y + c->h < chao_y - 1) { c->pousou = 0; c->parado = 0; } /* chão sumiu */
        else if (++c->parado >= CACO_PARADO_TICKS + CACO_FADE_TICKS) { c->viva = 0; return; }
        else return;
    }
    c->vy += BOLA_GRAVIDADE;
    if (c->vy > VY_MAX) c->vy = VY_MAX;
    if (cabe(t, c->x + c->vx, c->w, (int)c->y + c->h / 2)) c->x += c->vx;
    else c->vx = -c->vx * BOLA_PAREDE;
    c->y += c->vy;
    if (c->vy < 0 || c->y + c->h < chao_y) { c->vx *= ATRITO_AR; return; }
    c->y = (float)(chao_y - c->h);
    c->vy = c->vy > 6 ? -c->vy * 0.35f : 0; /* um quique baixo e para */
    if (c->vy != 0) return;
    c->vx = 0;
    c->pousou = 1;
}

int caco_alpha(const Caco *c) {
    if (!c->viva) return 0;
    if (!c->pousou || c->parado < CACO_PARADO_TICKS) return 255;
    int resto = CACO_PARADO_TICKS + CACO_FADE_TICKS - c->parado;
    return resto <= 0 ? 0 : 255 * resto / CACO_FADE_TICKS;
}

int cacos_ativos(const Cacos *k) {
    int n = 0;
    for (int i = 0; i < MAX_CACOS; i++) n += k->c[i].viva;
    return n;
}

/* ---------- arremesso na cesta ---------- */

int px_de(const Pet *p) { return p->h / 16 > 0 ? p->h / 16 : 1; } /* o corpo tem 16 pixels de altura */

/* a cesta de um lado do pet, em pé no chão dele */
static Ret cesta_em(const Pet *p, int lado) {
    int px = px_de(p), w = CESTA_SW * px, pes = (int)p->y + p->h;
    int l = lado > 0 ? (int)p->x + p->w + CESTA_DIST * px : (int)p->x - CESTA_DIST * px - w;
    return (Ret){ l, pes - CESTA_SH * px, l + w, pes };
}

static int aro_x(const Ret *c, int lado, int px) {
    return c->l + (lado > 0 ? CESTA_ARO_CX : CESTA_SW - CESTA_ARO_CX) * px;
}

static float folga_arco(const Pet *p) { return p->h * 0.75f; } /* no ápice os pés passam 3/4 de corpo acima do aro */

/* cabe inteira numa tela, com o ápice do arco também, e o chão continua embaixo dela: na beira de
   uma janela ou em cima de uma tábua a cesta ficaria no ar */
static int cesta_cabe(const Pet *p, const Telas *t, int lado, Ret *out) {
    Ret c = cesta_em(p, lado);
    int px = px_de(p), w = c.r - c.l, pes = c.b;
    if (!cabe(t, (float)c.l, w, c.t) || !cabe(t, (float)c.l, w, pes - 1)) return 0;
    int l = lado > 0 ? (int)p->x : c.l, r = lado > 0 ? c.r : (int)p->x + p->w;
    int apice = c.t + CESTA_ARO_Y * px - p->h - (int)folga_arco(p);
    if (!cabe(t, (float)l, r - l, apice)) return 0;
    if (p->chao_em) {
        /* debaixo do aro, da cesta, entre os dois e atrás dele, onde o erro quica (se ali ainda é
           tela; na borda da tela ele bate e volta) */
        int aro = aro_x(&c, lado, px), atras = (int)p->x + p->w / 2 - lado * 18 * px;
        int xs[4] = { aro, (c.l + c.r) / 2, ((int)p->x + p->w / 2 + aro) / 2, atras };
        for (int i = 0; i < 4; i++)
            if ((i < 3 || tela_em(t, atras, pes - 1) >= 0) && p->chao_em(xs[i], pes) != pes) return 0;
    }
    *out = c;
    return 1;
}

/* menor impulso (vy inicial) cujo ápice passa 'altura' px acima do ponto de partida */
static float impulso(float altura) {
    float vy0 = 0, alto;
    do {
        vy0 -= 0.5f;
        float v = vy0, y = 0;
        alto = 0;
        while (v < 0) { v += G_ARREMESSO; y += v; if (-y > alto) alto = -y; }
    } while (alto < altura);
    return vy0;
}

/* arco até (xe, ye) chegando de cima, ápice folga_arco acima dele: n ticks com vx constante */
static void arremesso_mirar(Pet *p) {
    Arremesso *a = &p->arr;
    float subida = p->y - a->ye, v = impulso(subida + folga_arco(p)), y = 0;
    int n = 0;
    do { v += G_ARREMESSO; y += v; n++; } while ((v < 0 || y < -subida) && n < 200);
    /* refaz o impulso pra passar exatamente no ponto no tick n, ainda descendo */
    p->vy = (-subida - G_ARREMESSO * n * (n + 1) / 2.0f) / n;
    p->vx = (a->xe - p->x) / n;
    a->n = n;
}

static void arremesso_mira(Pet *p, unsigned (*rnd)(void)) {
    Arremesso *a = &p->arr;
    a->fase = ARR_MIRA;
    a->t = 0;
    a->n = 4 + (int)(rnd() % 3); /* 0,4 a 0,6 s agachado, de olho no aro */
    p->vx = p->vy = 0;
}

static void arremesso_lancar(Pet *p, unsigned (*rnd)(void)) {
    Arremesso *a = &p->arr;
    int px = px_de(p);
    a->acerta = a->erros >= 2 || (int)(rnd() % 10) < CHANCE_CESTA;
    a->erros = a->acerta ? 0 : a->erros + 1;
    a->curto = !a->acerta && (rnd() & 1);
    /* errando: o curto afunda a ponta do aro da frente (o quadro torto desce 2 pixels ali); o longo
       pega o aro de trás, encostado na tabela. A bola tem 15 pixels e a boca 20: no meio, entraria */
    float desvio = a->acerta ? 0.0f : a->curto ? -9.0f : 5.0f, altura = a->acerta ? 0.0f : a->curto ? -3.0f : -1.0f;
    a->xe = (float)aro_x(&a->r, a->lado, px) + a->lado * desvio * px - p->w / 2.0f;
    a->ye = (float)(a->r.t + CESTA_ARO_Y * px - p->h) - altura * px;
    arremesso_mirar(p);
    a->fase = ARR_VOO;
    a->t = 0;
}

/* fim de uma queda: segue pra comemoração, ou acaba se caiu noutro chão ou você parou de digitar */
static void arremesso_pousou(Pet *p) {
    Arremesso *a = &p->arr;
    p->vx = p->vy = 0;
    if ((int)p->y + p->h != a->chao || !quer_arremessar(p)) {
        mudar(p, E_POUSO, 3);
        return;
    }
    a->fase = ARR_FESTA;
    a->t = 0;
    a->n = a->acerta ? 8 : 6;
}

/* volta quicando pro lugar do arremesso: até 3 quiques baixos, virado pra cesta */
static void arremesso_volta(Pet *p, unsigned (*rnd)(void)) {
    Arremesso *a = &p->arr;
    int px = px_de(p);
    float dist = a->x0 - p->x, d = dist < 0 ? -dist : dist;
    if (d < px) {
        p->x = a->x0;
        arremesso_mira(p, rnd);
        return;
    }
    a->pulos = 1 + (int)(d / (10 * px));
    if (a->pulos > 3) a->pulos = 3;
    a->n = 6 + px / 2; /* uns 4 pixels do sprite de altura, em qualquer tamanho */
    p->vx = dist / (float)(a->pulos * a->n);
    p->vy = -G_ARREMESSO * (a->n + 1) / 2.0f; /* volta à mesma altura em n ticks */
    a->fase = ARR_VOLTA;
    a->t = 0;
}

static void arremesso_tick(Pet *p, int chao_y, const Telas *t, unsigned (*rnd)(void)) {
    Arremesso *a = &p->arr;
    int px = px_de(p);
    a->t++;
    if (!arremesso_no_ar(p)) {
        /* no chão: a janela de baixo sumiu, ele cai e o arremesso acaba */
        if (p->y + p->h < chao_y - 1) {
            p->vx = p->vy = 0;
            mudar(p, E_CAINDO, 0);
            return;
        }
        p->y = (float)(chao_y - p->h);
        if (!quer_arremessar(p)) {
            voltar_ao_normal(p);
            return;
        }
    }
    switch (a->fase) {
    case ARR_INICIO: {
        int lado = p->dir >= 0 ? 1 : -1; /* prefere a cesta pra onde ele está virado */
        if (!cesta_cabe(p, t, lado, &a->r)) {
            lado = -lado;
            if (!cesta_cabe(p, t, lado, &a->r)) {
                a->sem_lugar = 1;
                voltar_ao_normal(p);
                return;
            }
        }
        a->lado = p->dir = lado;
        a->x0 = p->x;
        a->chao = (int)p->y + p->h;
        a->erros = 0;
        arremesso_mira(p, rnd);
        return;
    }
    case ARR_MIRA:
        if (a->t >= a->n) arremesso_lancar(p, rnd);
        return;
    case ARR_FESTA:
        if (a->t >= a->n) arremesso_volta(p, rnd);
        return;
    case ARR_VOO:
        p->vy += G_ARREMESSO;
        p->x += p->vx;
        p->y += p->vy;
        if (a->t < a->n) return;
        p->x = a->xe; /* sem erro acumulado: exatamente na boca do aro (ou no aro) */
        p->y = a->ye;
        a->t = 0;
        a->tocou = -1;
        if (a->acerta) {
            a->fase = ARR_REDE;
            a->n = 7;
            a->y_sai = (float)(a->r.t + CESTA_REDE_Y * px);
            p->vx = p->vy = 0;
        } else {
            /* espirra pra trás e sobe; quando volta à altura do aro já passou da ponta da frente,
               senão cairia por dentro da cesta e pareceria que entrou. Do aro de trás sai mais alto. */
            a->fase = ARR_ARO;
            p->vy = impulso((a->curto ? 5.0f : 12.0f) * px);
            int volta = 0;
            for (float v = p->vy, y = 0; y <= 0 || v < 0; volta++) { v += G_ARREMESSO; y += v; }
            float fora = a->lado > 0 ? a->r.l - p->w / 2.0f - 10.0f * px : a->r.r - p->w / 2.0f + 10.0f * px;
            p->vx = (fora - p->x) / (float)volta;
        }
        return;
    case ARR_REDE:
        /* a rede segura: desce mais devagar do que chegou */
        p->y = a->ye + (a->y_sai - a->ye) * a->t / a->n;
        if (a->t < a->n) return;
        a->fase = ARR_QUEDA;
        a->t = 0;
        p->vy = 2;
        return;
    case ARR_ARO:
    case ARR_QUEDA:
        p->vy += G_ARREMESSO;
        if (cabe(t, p->x + p->vx, p->w, (int)p->y + p->h / 2)) p->x += p->vx;
        else p->vx = -p->vx * QUIQUE;
        p->y += p->vy;
        if (p->vy < 0 || p->y + p->h < chao_y) return;
        p->y = (float)(chao_y - p->h);
        a->tocou = a->t;
        if (p->vy > 8) { p->vy = -p->vy * 0.45f; p->vx *= 0.5f; return; } /* quica e perde força */
        arremesso_pousou(p);
        return;
    case ARR_VOLTA:
        p->vy += G_ARREMESSO;
        p->x += p->vx;
        p->y += p->vy;
        if (a->t < a->n) return;
        p->y = (float)(a->chao - p->h);
        if (chao_y != a->chao) { /* o chão mudou no caminho */
            p->vx = p->vy = 0;
            mudar(p, E_CAINDO, 0);
            return;
        }
        if (--a->pulos > 0) {
            a->t = 0;
            p->vy = -G_ARREMESSO * (a->n + 1) / 2.0f;
            return;
        }
        p->x = a->x0;
        if (!quer_arremessar(p)) {
            p->vx = p->vy = 0;
            mudar(p, E_POUSO, 3);
            return;
        }
        arremesso_mira(p, rnd);
        return;
    }
}

int detector_digitacao(DetectorDigitacao *d, int entrada, int mexeu) {
    if (mexeu >= CURSOR_LONGE) { /* mouse em uso: sai na hora */
        d->seguidas = d->paradas = d->ativo = 0;
        return 0;
    }
    if (entrada && mexeu <= CURSOR_TREMIDA) {
        d->paradas = 0;
        if (++d->seguidas >= DIGITA_LIGA) d->ativo = 1;
    } else {
        /* sem entrada, ou entrada com o mouse andando um pouco: não é digitação */
        d->seguidas = 0;
        if (++d->paradas >= DIGITA_DESLIGA) d->ativo = 0;
    }
    return d->ativo;
}

void pet_set_digitando(Pet *p, int ativo) {
    p->digitando = ativo != 0 && !p->desligado;
    if (!quer_arremessar(p)) return; /* parar: ele termina o arremesso no próximo toque no chão */
    p->arr.sem_lugar = 0;
    escada_encerrar(p); /* como o sinal do Claude: as tábuas somem e ele desce */
    /* no ar, escalando, pego ou numa animação curta: começa quando voltar ao normal; dormindo, quando acordar */
    if ((ocioso(p) && p->est != E_DORMINDO) || p->est == E_OUVINDO || p->est == E_TRABALHANDO) comecar_arremesso(p);
}

int pet_no_ar(const Pet *p) {
    return p->est == E_CAINDO || p->est == E_SALTO || p->est == E_VOANDO || p->est == E_SAQUE || arremesso_no_ar(p);
}

/* na luta, os voos do Tór e o impacto; as falas, o martelo erguido e o triunfo ficam nos 10 fps. Na Chegada
   em Wakanda, o feixe, os voos e a subida; a pausa, o machado erguido e o pouso ficam nos 10 fps. Na Cena do
   martelo, ver mt_rapida */
static int luta_rapida(const Pet *p) {
    if (pet_em_martelo(p)) return mt_rapida(p->mt.fase);
    if (pet_em_wakanda(p)) {
        int f = p->wk.fase;
        return f != WK_PAUSA && f != WK_ERGUE && f != WK_POUSO;
    }
    if (!pet_em_luta(p)) return 0;
    int f = p->luta.fase;
    return f == LT_CHEGADA || f == LT_INVESTIDA || f == LT_IMPACTO || f == LT_PETELECO;
}

int pet_30fps(const Pet *p) {
    return pet_no_ar(p) || raio_voando(p) || luta_rapida(p) || p->est == E_STANDBY;
}

int pet_cesta_visivel(const Pet *p) {
    return !p->desligado && p->est == E_ARREMESSO && p->acao == ACAO_CESTA && p->arr.fase != ARR_INICIO;
}

int cesta_quadro(const Pet *p) {
    const Arremesso *a = &p->arr;
    if (a->fase == ARR_REDE) return CESTA_REDE;
    /* aro da frente tremendo; no de trás quem segura é a tabela */
    if (a->fase == ARR_ARO && a->curto && a->t < 8) return (a->t / 2) % 2 ? CESTA_NORMAL : CESTA_TORTA;
    return CESTA_NORMAL;
}

int arremesso_quadro(const Pet *p) {
    const Arremesso *a = &p->arr;
    switch (a->fase) {
    case ARR_MIRA: return ARQ_MIRA;
    case ARR_VOO: {
        /* sobe de braços pra cima, depois uma cambalhota inteira de trás pra frente (bola com efeito)
           que termina de pé na boca do aro */
        int sobe = a->n / 4, giro = a->n - sobe;
        if (a->t <= sobe || giro <= 0) return ARQ_SOBE;
        return ARQ_GIRO + (a->n - a->t) * 4 / giro % 4;
    }
    case ARR_REDE: return ARQ_GIRO;
    case ARR_ARO: return a->t == a->tocou ? ARQ_POUSO : ARQ_GIRO + (a->t / 3) % 4;
    case ARR_QUEDA: return a->t == a->tocou ? ARQ_POUSO : ARQ_GIRO;
    case ARR_FESTA: return a->acerta ? ARQ_FESTA + (a->t / 2) % 2 : ARQ_ERROU;
    case ARR_VOLTA: return a->t == 0 || a->t >= a->n ? ARQ_POUSO : ARQ_PARADO;
    default: return ARQ_PARADO;
    }
}

/* ---------- voo no lugar da escada (SUBIDA_VOO) ---------- */

/* Decola daqui se cabe: o corpo num monitor e pelo menos VOO_SOBE_MENOS livres acima (com a folga do
   topo). Sobe 4 a 8 alturas, ou o que o monitor deixar. 0 = não cabe (o pet_decidir manda andar). */
static int voo_comecar(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
    int px = px_de(p), y = (int)p->y, pes = y + p->h;
    int k = tela_em(t, (int)p->x + p->w / 2, pes - 1);
    if (k < 0 || !cabe(t, p->x, p->w, pes - 1)) return 0;
    const Ret *m = &t->r[k];
    int livre = y - (m->t + VOO_FOLGA * px);
    if (livre < VOO_SOBE_MENOS * px) return 0;
    int sobe = (VOO_SOBE_MIN + (int)(rnd() % (VOO_SOBE_VAR + 1))) * px;
    if (sobe > livre) sobe = livre;
    Voo *v = &p->voo;
    *v = (Voo){ .fase = VOO_SOBE, .tela = *m, .x0 = p->x, .y0 = p->y, .x1 = p->x, .y1 = p->y - (float)sobe };
    v->n = sobe / (VOO_VEL_SOBE * px);
    if (v->n < 15) v->n = 15;
    p->vx = p->vy = 0;
    mudar(p, E_VOANDO, 0);
    return 1;
}

float suave(float u) { return u <= 0 ? 0 : u >= 1 ? 1 : u * u * (3 - 2 * u); } /* sai devagar, chega devagar */

static void voo_pousar(Pet *p, int chao_y) {
    p->y = (float)(chao_y - p->h);
    p->vx = p->vy = 0;
    p->arr.sem_lugar = 0; /* lugar novo: a ação da digitação pode caber */
    if (p->sono_pendente) { p->sono_pendente = 0; mudar(p, E_DORMINDO, 0); }
    else mudar(p, E_POUSO, 3);
}

/* Começa a pairar onde está: escolhe pra que lado derivar (lado 0 = sorteia; sem monitor desse lado, o
   outro), sem sair do monitor do voo, por n_min + sorteio(n_var) ticks */
static void voo_pairar(Pet *p, int lado, int n_min, int n_var, unsigned (*rnd)(void)) {
    Voo *v = &p->voo;
    int px = px_de(p);
    if (!lado) lado = (rnd() & 1) ? 1 : -1;
    float d = (float)((VOO_DERIVA / 2 + (int)(rnd() % (VOO_DERIVA / 2 + 1))) * px);
    float x1 = p->x + lado * d;
    if (x1 < v->tela.l || x1 + p->w > v->tela.r) x1 = p->x - lado * d;
    if (x1 + p->w > v->tela.r) x1 = (float)(v->tela.r - p->w);
    if (x1 < v->tela.l) x1 = (float)v->tela.l;
    v->x0 = p->x;
    v->x1 = x1;
    v->y0 = v->y1 = p->y;
    v->fase = VOO_PAIRA;
    v->t = 0;
    v->n = n_min + (int)(rnd() % (unsigned)n_var);
    p->dir = x1 >= p->x ? 1 : -1;
}

static float absf(float v) { return v < 0 ? -v : v; }

/* o monitor com o meio do corpo (ou o mais perto dele) */
static const Ret *tela_do_corpo(const Telas *t, const Pet *p) {
    int cx = (int)p->x + p->w / 2, cy = (int)p->y + p->h / 2, k = tela_em(t, cx, cy);
    return &t->r[k >= 0 ? k : tela_mais_proxima(t, cx, cy)];
}

/* solto do arrasto, depois de deslizar (ou sem impulso): paira 3 a 10 s, derivando no monitor onde está;
   lado = pra onde deslizou (0 = sorteia) */
static void voo_solto_pairar(Pet *p, const Telas *t, int lado, unsigned (*rnd)(void)) {
    p->voo.tela = *tela_do_corpo(t, p);
    voo_pairar(p, lado, TICKS_30FPS(VOO_SOLTO_MIN_MS), TICKS_30FPS(VOO_SOLTO_VAR_MS) + 1, rnd);
}

/* Solto do arrasto no ar, já dentro das telas: com impulso desliza (a velocidade é a do arremesso, em
   px/tick), senão paira direto. Quanto mais forte, mais longo o deslize: VOO_DESLIZA_MIN a _MAX ticks. */
static void voo_solto(Pet *p, const Telas *t, float vx, float vy, unsigned (*rnd)(void)) {
    int px = px_de(p);
    float s = (absf(vx) > absf(vy) ? absf(vx) : absf(vy)) / (float)px; /* pixels do sprite por tick */
    Voo *v = &p->voo;
    *v = (Voo){ .solto = 1, .x0 = p->x, .y0 = p->y, .tela = *tela_do_corpo(t, p) };
    p->vx = p->vy = 0;
    mudar(p, E_VOANDO, 0);
    if (s < VOO_DESLIZA_VEL_MIN) { voo_solto_pairar(p, t, 0, rnd); return; }
    v->fase = VOO_DESLIZA;
    v->vx = vx;
    v->vy = vy;
    v->n = VOO_DESLIZA_MIN + (int)(s * (VOO_DESLIZA_MAX - VOO_DESLIZA_MIN) / VOO_DESLIZA_VEL_CHEIA);
    if (v->n > VOO_DESLIZA_MAX) v->n = VOO_DESLIZA_MAX;
    if (absf(vx) >= (float)px) p->dir = vx > 0 ? 1 : -1;
}

/* o corpo inteiro nas áreas de trabalho: as quatro pontas em alguma tela */
static int corpo_cabe(const Telas *t, float x, float y, int w, int h) {
    return cabe(t, x, w, (int)y) && cabe(t, x, w, (int)y + h - 1);
}

/* anda d num eixo sem sair das áreas de trabalho; bateu na borda, para encostado nela e devolve 0 */
static int deslizar_eixo(Pet *p, const Telas *t, float d, int em_y) {
    float *c = em_y ? &p->y : &p->x, ini = *c;
    *c = ini + d;
    if (corpo_cabe(t, p->x, p->y, p->w, p->h)) return 1;
    *c = ini;
    float passo = d > 0 ? 1.0f : -1.0f;
    for (int i = (int)absf(d); i > 0; i--) {
        *c += passo;
        if (!corpo_cabe(t, p->x, p->y, p->w, p->h)) { *c -= passo; break; }
    }
    return 0;
}

static void voo_tick(Pet *p, int chao_y, const Telas *t, unsigned (*rnd)(void)) {
    Voo *v = &p->voo;
    int px = px_de(p);
    /* solto do arrasto encostado no chão (ou numa janela, ou tábua sua): fica ali, sem voar */
    if (v->solto && p->tempo_estado == 1 && chao_y - (p->y + p->h) <= (float)px) { voo_pousar(p, chao_y); return; }
    v->t++;
    switch (v->fase) {
    case VOO_SOBE:
        p->y = v->y0 + (v->y1 - v->y0) * suave((float)v->t / (float)v->n);
        if (v->t < v->n) return;
        voo_pairar(p, 0, VOO_PAIRA_MIN, VOO_PAIRA_VAR, rnd); /* no alto */
        return;
    case VOO_DESLIZA: {
        /* o arrasto apaga o impulso: velocidade v0·(1 − t/n)², zero no fim, sem gravidade; a borda das telas
           para o eixo que bateu */
        float u = (float)(v->t - 1) / (float)v->n, f = (1 - u) * (1 - u);
        if (!deslizar_eixo(p, t, v->vx * f, 0)) v->vx = 0;
        if (!deslizar_eixo(p, t, v->vy * f, 1)) v->vy = 0;
        if (p->y + p->h >= chao_y) { voo_pousar(p, chao_y); return; } /* deslizou até o chão (ou uma janela) */
        if (v->t < v->n) return;
        voo_solto_pairar(p, t, p->x > v->x0 + px ? 1 : p->x < v->x0 - px ? -1 : 0, rnd);
        return;
    }
    case VOO_PAIRA: {
        /* deriva de lado e sobe e desce 1 pixel do sprite, devagar (ida e volta em ~1 s) */
        int f = v->t % 32, tri = f < 16 ? f : 32 - f;
        p->x = v->x0 + (v->x1 - v->x0) * suave((float)v->t / (float)v->n);
        p->y = v->y0 + (float)(tri * px) / 16.0f;
        /* solto com meio corpo num monitor que acaba logo abaixo dos pés dele: sem o sobe e desce até a deriva
           o levar pro monitor do meio do corpo */
        if (v->solto && !corpo_cabe(t, p->x, p->y, p->w, p->h)) p->y = v->y0;
        if (p->y + p->h >= chao_y) { voo_pousar(p, chao_y); return; } /* uma tábua arrastada pra baixo dele */
        if (v->t >= v->n) voo_descer(p);
        return;
    }
    case VOO_DESCE: {
        float y = p->y + (float)(VOO_VEL_DESCE * px);
        if (v->solto && !corpo_cabe(t, p->x, y, p->w, p->h)) {
            /* o mesmo, descendo: primeiro escorrega de lado pro monitor do meio do corpo, no mesmo passo */
            const Ret *m = tela_do_corpo(t, p);
            float alvo = p->x < m->l ? (float)m->l : p->x + p->w > m->r ? (float)(m->r - p->w) : p->x, d = alvo - p->x;
            float passo = (float)(VOO_VEL_DESCE * px);
            if (d != 0) { p->x += d > passo ? passo : d < -passo ? -passo : d; return; }
        }
        p->y = y;
        if (p->y + p->h >= chao_y) voo_pousar(p, chao_y);
        return;
    }
    }
}

void pet_set_subida(Pet *p, int subida) {
    if (p->subida == subida) return;
    p->subida = subida;
    if (subida == SUBIDA_VOO) {
        escada_encerrar(p); /* quem voa não tem tábuas: as do bicho de antes somem (em cima de uma, ele cai) */
    } else if (p->est == E_VOANDO) {
        p->vx = p->vy = 0;
        mudar(p, E_CAINDO, 0);
    }
}

void pet_set_plataformas(Pet *p, int ligadas) {
    p->plataformas = ligadas != 0;
    if (p->plataformas) return;
    if (p->est == E_VOANDO && p->voo.solto) return; /* solto do arrasto: esse voo não é das Plataformas */
    escada_encerrar(p); /* as tábuas somem; no voo da subida sozinho, ele desce */
}

/* ---------- raio de energia (ACAO_RAIO) ---------- */

/* pixels do sprite livres pro raio de um lado, na altura da mão: anda até sair das telas (passa pro
   monitor vizinho se ele continua nessa altura), no máximo RAIO_ALCANCE */
static int raio_espaco(const Pet *p, const Telas *t, int lado) {
    int px = px_de(p), y = (int)p->y + RAIO_MAO_Y * px + px / 2;
    int x = lado > 0 ? (int)p->x + p->w : (int)p->x - px; /* canto esquerdo do primeiro pixel do raio */
    int n = 0;
    while (n < RAIO_ALCANCE && tela_em(t, x + lado * n * px + px / 2, y) >= 0) n++;
    return n;
}

/* o tranco só empurra se atrás dele ainda tem tela e chão (na beira da janela ele cairia) */
static int raio_cabe_recuo(const Pet *p, const Telas *t) {
    int px = px_de(p), pes = (int)p->y + p->h;
    float x = p->x - p->raio.lado * RAIO_RECUO * px;
    if (!cabe(t, x, p->w, pes - 1)) return 0;
    return !p->chao_em || p->chao_em((int)x + p->w / 2, pes) == pes;
}

/* ergue a manopla e carrega; a boca do raio fica onde a mão está agora (depois da luta ele volta a
   olhar pro lado do raio) */
static void raio_carga(Pet *p, const Telas *t) {
    Raio *r = &p->raio;
    int px = px_de(p);
    p->dir = r->lado;
    r->boca_x = r->lado > 0 ? (int)p->x + p->w : (int)p->x - px;
    r->boca_y = (int)p->y + RAIO_MAO_Y * px;
    r->alcance = raio_espaco(p, t, r->lado);
    r->acerto = 0;
    if (p->na_frente) { /* outro pet na linha da mão: o raio para nele */
        int hx = p->na_frente(r->lado, r->boca_x, r->boca_y + px / 2);
        if (hx >= 0) {
            int n = r->lado > 0 ? (hx - r->boca_x) / px : (r->boca_x - hx) / px + 1;
            if (n < 0) n = 0;
            if (n < r->alcance) { r->alcance = n; r->acerto = 1; r->acerto_x = hx; }
        }
    }
    r->voo = (r->alcance + RAIO_VEL - 1) / RAIO_VEL;
    r->bordao = -1;
    r->fase = RAIO_CARGA;
    r->t = 0;
    r->n = RAIO_TICKS_CARGA;
}

int pet_raio_acertou(Pet *p) {
    Raio *r = &p->raio;
    if (r->acerto != 1 || r->fase != RAIO_DISPARO || r->t < r->voo) return 0;
    r->acerto = 2;
    return 1;
}

static void raio_disparar(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
    Raio *r = &p->raio;
    r->semente = rnd();
    r->recuo = raio_cabe_recuo(p, t) ? RAIO_RECUO : 0;
    r->recuado = 0;
    /* o primeiro disparo sempre solta um bordão; depois, um em cada três */
    r->bordao = r->tiros == 0 || rnd() % 3 == 0 ? (int)(rnd() % 1000) : -1;
    r->tiros++;
    r->fase = RAIO_DISPARO;
    r->t = 0;
    r->n = r->voo + RAIO_EXPLOSAO;
}


/* Primeiro tick: pra onde está virado, se o raio vai inteiro; senão pro lado com mais espaço. Digitando,
   é sempre o raio (a luta, a Wakanda e o martelo só vêm pelo menu). Pedida no menu (manual), é a cena pedida na
   hora; sem lugar pra ela, um raio só, e acabou. */
void raio_inicio(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
    Raio *r = &p->raio;
    if (r->manual && r->cena == CENA_WAKANDA && wakanda_comecar(p, t, rnd)) {
        r->lado = p->wk.lado; /* um raio depois dela (digitando) sai desse lado */
        return;
    }
    if (r->manual && r->cena == CENA_MARTELO && martelo_comecar(p, t, rnd)) {
        r->lado = p->mt.lado;
        return;
    }
    if (r->manual && r->cena == CENA_LUTA && luta_comecar(p, t, rnd)) {
        r->lado = p->luta.lado;
        return;
    }
    int lado = p->dir >= 0 ? 1 : -1, aqui = raio_espaco(p, t, lado), la = raio_espaco(p, t, -lado);
    if (aqui < RAIO_ALCANCE && la > aqui) { lado = -lado; aqui = la; }
    if (aqui < RAIO_MIN) {
        if (!r->manual) p->arr.sem_lugar = 1;
        r->manual = 0;
        voltar_ao_normal(p);
        return;
    }
    r->lado = p->dir = lado;
    r->tiros = 0;
    raio_carga(p, t);
}

static void raio_tick(Pet *p, int chao_y, const Telas *t, unsigned (*rnd)(void)) {
    Raio *r = &p->raio;
    int px = px_de(p);
    r->t++;
    /* sempre no chão: a janela de baixo sumiu, ele cai e o raio some junto */
    if (p->y + p->h < chao_y - 1) {
        p->vx = p->vy = 0;
        mudar(p, E_CAINDO, 0);
        return;
    }
    p->y = (float)(chao_y - p->h);
    /* parou de digitar: larga na hora, menos com o raio no ar, que vai até explodir, e na luta, que vai
       até o fim (você para pra assistir); a cena pedida no menu não depende da digitação */
    if (r->fase != RAIO_DISPARO && r->fase != RAIO_LUTA && r->fase != RAIO_WAKANDA && r->fase != RAIO_MARTELO && !quer_arremessar(p)
        && !r->manual) {
        voltar_ao_normal(p);
        return;
    }
    switch (r->fase) {
    case RAIO_INICIO:
        raio_inicio(p, t, rnd);
        return;
    case RAIO_CARGA:
        if (r->t >= r->n) raio_disparar(p, t, rnd);
        return;
    case RAIO_DISPARO:
        /* tranco: logo depois do clarão escorrega pra trás, 1 pixel por tick */
        if (r->t >= 2 && r->recuado < r->recuo) { p->x -= (float)(r->lado * px); r->recuado++; }
        if (r->t < r->n) return;
        if (r->manual || !quer_arremessar(p)) { /* o raio do menu é um só (digitando, segue o ciclo de sempre) */
            r->manual = 0;
            voltar_ao_normal(p);
            return;
        }
        r->fase = RAIO_PAUSA; /* pausa dramática de 1 a 1,7 s, e carrega de novo */
        r->t = 0;
        r->n = 10 + (int)(rnd() % 8);
        return;
    case RAIO_PAUSA:
        /* volta pro lugar de onde atirou */
        if (r->recuado > 0) { p->x += (float)(r->lado * px); r->recuado--; }
        if (r->t >= r->n) raio_carga(p, t);
        return;
    case RAIO_LUTA:
        luta_tick(p);
        return;
    case RAIO_WAKANDA:
        wakanda_tick(p);
        return;
    case RAIO_MARTELO:
        martelo_tick(p);
        return;
    }
}

/* ---------- arroto de fogo (ACAO_ARROTO, ex.: Bender) ---------- */

static void arroto_tick(Pet *p, int chao_y, const Telas *t, unsigned (*rnd)(void)) {
    Arroto *a = &p->arroto;
    if ((int)p->y + p->h < chao_y) {
        a->manual = 0;
        mudar(p, E_CAINDO, 0);
        return;
    }
    switch (a->fase) {
    case ARR_FOGO_INICIO:
        if (a->t == 0) {
            int k = tela_em(t, (int)p->x + p->w / 2, (int)p->y + p->h / 2);
            if (k >= 0) {
                int esp_dir = t->r[k].r - ((int)p->x + p->w);
                int esp_esq = (int)p->x - t->r[k].l;
                if (esp_dir < p->w && esp_esq > esp_dir) a->lado = -1;
                else if (esp_esq < p->w && esp_dir > esp_esq) a->lado = 1;
                else a->lado = p->dir ? p->dir : 1;
            } else {
                a->lado = p->dir ? p->dir : 1;
            }
            p->dir = a->lado;
            a->bordao = (int)(rnd() & 0x7FFFFFFF);
            a->n = ARROTO_T_INICIO;
        }
        if (++a->t >= a->n) {
            a->fase = ARR_FOGO_CHAMA;
            a->t = 0;
            a->n = ARROTO_T_CHAMA;
        }
        return;
    case ARR_FOGO_CHAMA:
        if (++a->t >= a->n) {
            a->fase = ARR_FOGO_PAUSA;
            a->t = 0;
            a->n = a->manual ? ARROTO_T_PAUSA : ARROTO_T_ESPERA;
        }
        return;
    case ARR_FOGO_PAUSA:
        if (!a->manual && !quer_arremessar(p) && a->t >= 16) {
            voltar_ao_normal(p);
            return;
        }
        if (++a->t >= a->n) {
            if (!a->manual && quer_arremessar(p)) {
                a->fase = ARR_FOGO_INICIO;
                a->t = 0;
            } else {
                a->manual = 0;
                voltar_ao_normal(p);
            }
        }
        return;
    }
}

int pet_arroto_chama(const Pet *p) {
    return p->est == E_ARREMESSO && p->acao == ACAO_ARROTO && p->arroto.fase == ARR_FOGO_CHAMA;
}

int pet_pode_arroto_agora(const Pet *p) {
    if (p->desligado || p->acao != ACAO_ARROTO) return 0;
    if (p->est == E_PEGO || p->est == E_ESCALANDO || p->est == E_ARREMESSO || pet_no_ar(p) || p->escada.ativa) return 0;
    return 1;
}

int pet_arroto_agora(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
    (void)t;
    (void)rnd;
    if (!pet_pode_arroto_agora(p)) return 0;
    p->sono_pendente = 0;
    comecar_arremesso(p);
    p->arroto.manual = 1;
    return 1;
}

void pet_set_acao(Pet *p, int acao) {
    if (p->acao == acao) return;
    p->acao = acao;
    p->luta_pedida = 0; /* o Lutar agora era do bicho de antes */
    if (p->est != E_ARREMESSO) return;
    /* trocou de bicho no meio: a cesta ou o raio de antes somem; ele cai (de onde estiver) e recomeça */
    p->vx = p->vy = 0;
    mudar(p, E_CAINDO, 0);
}

int pet_raio_visivel(const Pet *p) {
    if (p->desligado || p->est != E_ARREMESSO || p->acao != ACAO_RAIO) return 0;
    return (p->raio.fase == RAIO_CARGA && p->raio.t >= 2) || p->raio.fase == RAIO_DISPARO;
}

int raio_quadro(const Pet *p) {
    const Raio *r = &p->raio;
    switch (r->fase) {
    case RAIO_CARGA: return r->t < 2 ? RQ_ERGUE : r->t % 2 ? RQ_MIRA_ACESO : RQ_MIRA;
    case RAIO_DISPARO:
        if (r->t < 2) return RQ_DISPARO;
        if (r->t < 6) return RQ_TRANCO;
        return r->t < r->voo ? RQ_MIRA : RQ_PAUSA; /* segura a mira até a explosão, aí cruza os braços */
    case RAIO_PAUSA: case RAIO_LUTA: case RAIO_WAKANDA: case RAIO_MARTELO:
        return RQ_PAUSA; /* na luta e na Wakanda o main usa luta_quadro_domm e wakanda_quadro_domm; no martelo, este */
    default: return RQ_PARADO;
    }
}

int pet_bordao(const Pet *p) {
    if (p->est != E_ARREMESSO) return -1;
    if (p->acao == ACAO_RAIO)
        return p->raio.fase == RAIO_DISPARO || p->raio.fase == RAIO_PAUSA ? p->raio.bordao : -1;
    if (p->acao == ACAO_ARROTO)
        return p->arroto.fase == ARR_FOGO_CHAMA || (p->arroto.fase == ARR_FOGO_PAUSA && p->arroto.t < 16)
            ? p->arroto.bordao : -1;
    return -1;
}

Ret raio_janela(const Pet *p, int *gw) {
    const Raio *r = &p->raio;
    int px = px_de(p), w = RAIO_ATRAS + r->alcance + RAIO_EXPL_R + 1;
    int l = r->lado > 0 ? r->boca_x - RAIO_ATRAS * px : r->boca_x + (RAIO_ATRAS + 1 - w) * px;
    int topo = r->boca_y - RAIO_CIMA * px;
    if (gw) *gw = w;
    return (Ret){ l, topo, l + w * px, topo + RAIO_GH * px };
}

/* faíscas: sorteio fixo por disparo e índice, pra cada quadro sair igual toda vez que é desenhado */
unsigned misturar(unsigned x) {
    x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
    return x;
}

static void pingo(char g[RAIO_GH][RAIO_GW], int x, int y, char c) {
    if (x >= 0 && x < RAIO_GW && y >= 0 && y < RAIO_GH) g[y][x] = c;
}

/* faísca que cai: a última linha da grade é a dos pés dele, e ali ela fica (pousou no chão) */
static void faisca(char g[RAIO_GH][RAIO_GW], int x, int y, char c) {
    pingo(g, x, y < RAIO_GH ? y : RAIO_GH - 1, c);
}

/* bola de energia de raio r: miolo Q, anel E e, com brilho, um halo e onde ainda está vazio */
static void bola_energia(char g[RAIO_GH][RAIO_GW], int cx, int cy, int r, int brilho) {
    for (int dy = -r - 1; dy <= r + 1; dy++)
        for (int dx = -r - 1; dx <= r + 1; dx++) {
            int d2 = dx * dx + dy * dy, x = cx + dx, y = cy + dy;
            if (d2 <= (r - 1) * (r - 1) + (r - 1)) pingo(g, x, y, 'Q');
            else if (d2 <= r * r + r) pingo(g, x, y, 'E');
            else if (brilho && d2 <= (r + 1) * (r + 1) + r && x >= 0 && x < RAIO_GW && y >= 0 && y < RAIO_GH
                     && g[y][x] == '.') g[y][x] = 'e';
        }
}

/* 16 direções (seno e cosseno x8), y pra baixo */
const signed char DIR16[16][2] = {
    { 8, 0 }, { 7, 3 }, { 6, 6 }, { 3, 7 }, { 0, 8 }, { -3, 7 }, { -6, 6 }, { -7, 3 },
    { -8, 0 }, { -7, -3 }, { -6, -6 }, { -3, -7 }, { 0, -8 }, { 3, -7 }, { 6, -6 }, { 7, -3 },
};

void raio_desenhar(const Pet *p, char g[RAIO_GH][RAIO_GW]) {
    const Raio *r = &p->raio;
    for (int y = 0; y < RAIO_GH; y++)
        for (int x = 0; x < RAIO_GW; x++) g[y][x] = '.';
    if (!pet_raio_visivel(p)) return;
    int x0 = RAIO_ATRAS, cy = RAIO_CIMA, fim = RAIO_ATRAS + r->alcance - 1, t = r->t;
    if (r->fase == RAIO_CARGA) {
        /* a bola cresce em três tamanhos e pulsa; faíscas giram em volta */
        int raio = t < 4 ? 1 : t < 6 ? 2 : 3;
        bola_energia(g, x0, cy, raio, t % 2);
        for (int k = 0; k < 3; k++) {
            const signed char *d = DIR16[(t * 3 + k * 5) % 16];
            pingo(g, x0 + d[0] * (raio + 2) / 8, cy + d[1] * (raio + 2) / 8, k ? 'e' : 'E');
        }
        return;
    }
    /* rastro: uma faísca a cada 3 pixels, nasce quando a ponta passa, cai devagar e apaga */
    for (int k = 0; k * 3 < r->alcance; k++) {
        unsigned h = misturar(r->semente + (unsigned)k * 0x9E37u);
        int c = x0 + k * 3 + (int)(h % 3), a = t - (c - x0) / RAIO_VEL;
        if (a < 1 || a >= 12 || c > fim) continue;
        int dx = ((int)(h >> 4 & 3) - 1) * a / 4, dy = (int)(h >> 8 & 1) * 2 - 1;
        faisca(g, c + dx, cy + dy + a * a / 20, a < 3 ? 'E' : a < 7 ? 'e' : 'q');
    }
    /* corpo do raio: miolo claro perto da ponta, verde atrás; depois de chegar, a cauda alcança o fim */
    int ponta = x0 + t * RAIO_VEL, cauda = ponta - RAIO_CORPO;
    if (ponta > fim) ponta = fim;
    if (cauda < x0) cauda = x0;
    for (int c = cauda; c <= ponta && cauda <= fim; c++) {
        int dist = ponta - c;
        pingo(g, c, cy, dist < 10 ? 'Q' : 'E');
        pingo(g, c, cy - 1, dist < 12 ? 'E' : 'e');
        pingo(g, c, cy + 1, dist < 12 ? 'E' : 'e');
        /* energia tremendo em volta, só perto da ponta */
        if (dist < 12 && misturar(r->semente ^ (unsigned)(c * 31 + t)) % 3 == 0)
            pingo(g, c, cy + (c + t) % 2 * 4 - 2, 'e');
    }
    if (t < 3) bola_energia(g, x0, cy, 3 - t, 1);             /* clarão na mão */
    if (t < r->voo) bola_energia(g, ponta, cy, 2, 1);         /* a ponta ainda voando */
    else {
        /* explosão: clarão e uma chuva de faíscas; na borda da tela, as que iam pra frente voltam */
        int a = t - r->voo;
        for (int k = 0; k < 16; k++) {
            unsigned h = misturar(r->semente * 7u + (unsigned)k);
            int dx = DIR16[k][0], dy = DIR16[k][1], vel = 5 + (int)(h % 3);
            if (r->alcance < RAIO_ALCANCE && dx > 0) dx = -dx;
            /* sai rápido de dentro do clarão e vai freando (até ~10 px no fim); a gravidade puxa pra baixo */
            int ida = vel * a * (30 - a);
            int x = fim + dx * ida / 1200, y = cy + dy * ida / 1200 + a * a / 40;
            char c = a < 5 ? 'E' : a < 10 ? 'e' : 'q';
            faisca(g, x, y, a < 2 ? 'Q' : c);
            if (a > 1 && a < 10) faisca(g, x - dx / 4, y - dy / 4, 'e'); /* risquinho atrás da faísca */
        }
        if (a < 4) bola_energia(g, fim, cy, 2 + a, 1); /* o clarão por cima: as faíscas saem de dentro dele */
    }
    /* parou na borda da tela: nada passa dela (senão o clarão vazaria pro monitor do lado) */
    if (r->alcance < RAIO_ALCANCE)
        for (int y = 0; y < RAIO_GH; y++)
            for (int x = fim + 1; x < RAIO_GW; x++) g[y][x] = '.';
}

/* ---------- balão de várias linhas ---------- */

int balao_quebrar(const wchar_t *txt, int max_w, int (*largura)(const wchar_t *s, int n, void *ctx), void *ctx,
                  LinhaBalao *linhas, int max) {
    int n = 0, i = 0;
    while (n < max) {
        while (txt[i] == L' ') i++; /* espaço na quebra some */
        if (!txt[i]) break;
        int ini = i, fim = i, k = i;
        while (txt[k]) {
            int e = k;
            while (txt[e] && txt[e] != L' ') e++;
            /* a primeira palavra da linha entra sempre; as outras, se a linha ainda couber */
            if (fim > ini && n < max - 1 && largura(txt + ini, e - ini, ctx) > max_w) break;
            fim = e;
            k = e;
            while (txt[k] == L' ') k++;
        }
        linhas[n++] = (LinhaBalao){ ini, fim - ini };
        i = fim;
    }
    return n;
}

void pet_init(Pet *p, int w, int h, float x, float y) {
    *p = (Pet){ .x = x, .y = y, .w = w, .h = h, .dir = 1, .est = E_PARADO, .andar = 1, .escalar = 1, .dancar = 1,
                .arremessar = 1 };
}

void soltar_da_parede(Pet *p) {
    p->vx = -p->dir * EMPURRAO_PAREDE;
    p->vy = 0;
    mudar(p, E_CAINDO, 0);
}

static int standby_cruza(const Pet *p, float x, float y, const Ret *o) {
    return x < o->r && x + p->w > o->l && y < o->b && y + p->h > o->t;
}

/* tábua em que o corpo entra neste passo; a que já estava em cima dele (largada por cima) ele atravessa */
static const Ret *standby_obstaculo(const Pet *p, float nx, float ny, float x0, float y0) {
    for (int i = 0; i < p->standby_nobst; i++) {
        const Ret *o = &p->standby_obst[i];
        if (standby_cruza(p, nx, ny, o) && !standby_cruza(p, x0, y0, o)) return o;
    }
    return NULL;
}

/* rebate nas bordas da tela do pet e nas tábuas do usuário; vários toques no mesmo tick contam uma batida só */
static void standby_tick(Pet *p, const Telas *t) {
    const Ret *m = &t->r[tela_mais_proxima(t, (int)p->x + p->w / 2, (int)p->y + p->h / 2)];
    float xmin = (float)m->l, xmax = (float)(m->r - p->w), ymin = (float)m->t, ymax = (float)(m->b - p->h);
    /* pet maior que a área: sem folga naquele eixo, fica parado nele em vez de "bater" a cada tick */
    if (xmax <= xmin) { xmax = xmin; p->standby_vx = 0; }
    if (ymax <= ymin) { ymax = ymin; p->standby_vy = 0; }
    float nx = p->x + p->standby_vx, ny = p->y + p->standby_vy;
    int bateu = 0;
    const Ret *o = standby_obstaculo(p, nx, p->y, p->x, p->y);
    if (o) { nx = p->standby_vx > 0 ? (float)(o->l - p->w) : (float)o->r; p->standby_vx = -p->standby_vx; bateu = 1; }
    o = standby_obstaculo(p, nx, ny, nx, p->y);
    if (o) { ny = p->standby_vy > 0 ? (float)(o->t - p->h) : (float)o->b; p->standby_vy = -p->standby_vy; bateu = 1; }
    if (nx < xmin || nx > xmax) { if (p->standby_vx) { p->standby_vx = -p->standby_vx; bateu = 1; } nx = nx < xmin ? xmin : xmax; }
    if (ny < ymin || ny > ymax) { if (p->standby_vy) { p->standby_vy = -p->standby_vy; bateu = 1; } ny = ny < ymin ? ymin : ymax; }
    p->x = nx;
    p->y = ny;
    if (bateu) p->standby_matiz = (p->standby_matiz + STANDBY_MATIZ_PASSO) % 360;
    if (p->standby_vx) p->dir = p->standby_vx < 0 ? -1 : 1;
}

void pet_tick(Pet *p, int chao_y, const Telas *t, unsigned (*rnd)(void)) {
    if (p->desligado) return;
    p->ticks++;
    p->tempo_estado++;
    if (p->tempestade.ticks > 0) p->tempestade.ticks--;

    if (p->est == E_PEGO) return;
    if (p->est == E_ARREMESSO) {
        if (p->acao == ACAO_RAIO) raio_tick(p, chao_y, t, rnd);
        else if (p->acao == ACAO_ARROTO) arroto_tick(p, chao_y, t, rnd);
        else arremesso_tick(p, chao_y, t, rnd);
        return;
    }
    if (p->est == E_VOANDO) {
        voo_tick(p, chao_y, t, rnd);
        return;
    }
    if (p->est == E_STANDBY) {
        standby_tick(p, t);
        return;
    }
    if (p->est == E_ESCALANDO) {
        float ny = p->y - VEL_ESCALAR;
        if (cabe(t, p->x, p->w, (int)ny)) p->y = ny;
        else {
            int k = tela_em(t, (int)p->x + p->w / 2, (int)p->y);
            if (k >= 0) p->y = (float)t->r[k].t; /* chegou no topo: fica pendurado */
        }
        if (p->tempo_estado >= p->duracao) soltar_da_parede(p);
        return;
    }
    if (com_gravidade(p)) {
        p->vy += GRAVIDADE;
        if (p->vy > VY_MAX) p->vy = VY_MAX;
        if (cabe(t, p->x + p->vx, p->w, (int)p->y + p->h / 2)) p->x += p->vx;
        else p->vx = -p->vx * QUIQUE; /* borda da tela ou vão entre monitores */
        p->vx *= ATRITO_AR;
        if (p->vy < 0 && !cabe(t, p->x, p->w, (int)(p->y + p->vy))) {
            int k = tela_em(t, (int)p->x + p->w / 2, (int)p->y);
            if (k >= 0) p->y = (float)t->r[k].t;
            p->vy = 0;
        }
        p->y += p->vy;
        /* só pousa descendo: subindo ele atravessa topo de janela */
        if (p->vy >= 0 && p->y + p->h >= chao_y) {
            p->y = (float)(chao_y - p->h);
            p->vx = p->vy = 0;
            p->sacou = p->est == E_SAQUE;
            p->arr.sem_lugar = 0; /* lugar novo: a cesta pode caber */
            if (p->escada.ativa && p->escada.pulou) escada_pousou(p);
            if (p->sono_pendente) { p->sono_pendente = 0; p->sacou = 0; mudar(p, E_DORMINDO, 0); }
            else mudar(p, E_POUSO, p->sacou ? 6 : p->escada.ativa ? 5 : 3);
        }
        return;
    }

    if (p->y + p->h < chao_y - 1) {
        p->vy = 0;
        mudar(p, E_CAINDO, 0);
        return;
    }
    p->y = (float)(chao_y - p->h);

    if (p->escada.ativa && escada_passo(p, rnd)) return;

    switch (p->est) {
    case E_ANDANDO:
        if (p->indo_escalar) {
            float dx = p->escalar_x - p->x;
            if ((dx < 0 ? -dx : dx) <= VEL_ANDAR) p->x = p->escalar_x;
            else {
                p->dir = dx > 0 ? 1 : -1;
                if (p->tempo_estado >= p->duracao || sai_da_tabua(p, p->dir * VEL_ANDAR)) { voltar_ao_normal(p); break; }
                if (cabe(t, p->x + p->dir * VEL_ANDAR, p->w, (int)p->y + p->h - 1)) { p->x += p->dir * VEL_ANDAR; break; }
            }
            mudar(p, E_ESCALANDO, 60 + (int)(rnd() % 200)); /* na borda, ou numa parede antes dela */
            break;
        }
        if (p->indo_janela) {
            float dx = p->janela_x - (p->x + p->w / 2.0f), v = VEL_ANDAR;
            if ((dx < 0 ? -dx : dx) <= v) {
                float nx = p->janela_x - p->w / 2.0f;
                if (cabe(t, nx, p->w, (int)p->y + p->h - 1)) p->x = nx;
                mudar(p, E_JANELA, 0);
                break;
            }
            p->dir = dx > 0 ? 1 : -1;
            if (p->tempo_estado >= p->duracao || sai_da_tabua(p, p->dir * v) || !cabe(t, p->x + p->dir * v, p->w, (int)p->y + p->h - 1)) voltar_ao_normal(p);
            else p->x += p->dir * v;
            break;
        }
        if (p->seguindo) {
            float dx = p->amigo_x - (p->x + p->w / 2.0f), dist = dx < 0 ? -dx : dx;
            if (!p->amigo || p->tempo_estado >= p->duracao) { voltar_ao_normal(p); break; }
            if (p->seguindo == 4) { /* fugindo: vai pro lado oposto; escapou longe, ou acuado, desiste */
                p->dir = dx > 0 ? -1 : 1;
                if (dist > 12 * p->w || sai_da_tabua(p, p->dir * VEL_FUGA) || !cabe(t, p->x + p->dir * VEL_FUGA, p->w, (int)p->y + p->h - 1)) voltar_ao_normal(p);
                else p->x += p->dir * VEL_FUGA;
                break;
            }
            if (dist <= p->w) {
                if (p->seguindo == 3) { p->pegou = 1; mudar(p, E_PULO, 10); }
                else mudar(p, E_ACENO, 20);
                break;
            }
            float v = p->seguindo == 3 ? VEL_CACA : VEL_ANDAR;
            p->dir = dx > 0 ? 1 : -1;
            if (sai_da_tabua(p, p->dir * v) || !cabe(t, p->x + p->dir * v, p->w, (int)p->y + p->h - 1)) voltar_ao_normal(p);
            else p->x += p->dir * v;
            break;
        }
        if (sai_da_tabua(p, p->dir * VEL_ANDAR)) p->dir = -p->dir;
        else if (cabe(t, p->x + p->dir * VEL_ANDAR, p->w, (int)p->y + p->h - 1)) p->x += p->dir * VEL_ANDAR;
        /* parede (sem tela ao lado, ou chão de lá mais alto): às vezes escala, senão vira */
        else if (p->escalar && rnd() % 100 < CHANCE_ESCALAR) { mudar(p, E_ESCALANDO, 60 + (int)(rnd() % 200)); break; }
        else p->dir = -p->dir;
        if (p->tempo_estado >= p->duracao) voltar_ao_normal(p);
        break;
    case E_POUSO:
        if (p->tempo_estado < p->duracao) break;
        /* pousou do saque: se ainda não cansou, volta pra bola */
        if (p->sacou) {
            p->sacou = 0;
            if (p->bola && p->volei && p->chutes < p->limite && !p->trabalhando) { mudar(p, E_CORRENDO, TEMPO_CORRIDA); break; }
            p->chutes = 0;
        }
        voltar_ao_normal(p);
        break;
    case E_PENSANDO: case E_PULO: case E_ACENO: case E_OUVINDO: case E_CORRENDO:
        if (p->tempo_estado >= p->duracao) voltar_ao_normal(p);
        break;
    case E_CHUTANDO:
        if (p->tempo_estado < p->duracao) break;
        if (p->bola && p->chutes < p->limite) mudar(p, E_CORRENDO, TEMPO_CORRIDA);
        else { p->chutes = 0; voltar_ao_normal(p); }
        break;
    default:
        break;
    }
}

static void brincar(Pet *p, unsigned (*rnd)(void)) {
    p->chutes = 0;
    p->limite = 3 + (int)(rnd() % 5);
    mudar(p, E_CORRENDO, TEMPO_CORRIDA);
}

void pet_chamar_pra_bola(Pet *p, unsigned (*rnd)(void)) {
    if (!p->bola || p->escada.ativa || p->est == E_TRABALHANDO || p->est == E_PEGO || pet_no_ar(p) || p->est == E_ESCALANDO
        || p->est == E_ARREMESSO) return;
    brincar(p, rnd);
}

/* no chão e sem nada importante em andamento (andando de visita ou de fuga conta) */
static int livre_pra_brincar(const Pet *p) {
    if (p->desligado || p->escada.ativa || p->trabalhando || !p->amigo || !p->andar || com_destino(p) || p->sentar_fixo) return 0;
    return p->est == E_PARADO || p->est == E_SENTADO || p->est == E_ACENO || p->est == E_PULO || p->est == E_ANDANDO;
}

int pet_cacar(Pet *p) {
    if (!livre_pra_brincar(p) || (p->est == E_ANDANDO && p->seguindo == 3)) return 0;
    mudar(p, E_ANDANDO, 150);
    p->seguindo = 3;
    return 1;
}

int pet_fugir(Pet *p) {
    if (!livre_pra_brincar(p) || (p->est == E_ANDANDO && p->seguindo >= 3)) return 0;
    mudar(p, E_ANDANDO, 100);
    p->seguindo = 4;
    return 1;
}

int pet_cacando(const Pet *p) { return p->est == E_ANDANDO && p->seguindo == 3; }

void pet_decidir(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
    if (p->desligado || (p->est != E_PARADO && p->est != E_SENTADO) || p->escada.ativa) return;
    if (p->sentar_fixo) { if (p->est == E_PARADO) mudar(p, E_SENTADO, 0); return; }
    if (p->janela_pode) { p->janela_pode = 0; p->pediu_janela = 1; return; }
    if (quer_arremessar(p)) {
        if (!p->arr.sem_lugar) { comecar_arremesso(p); return; }
        p->arr.sem_lugar = 0; /* não coube: segue a vida (andando acha lugar) e tenta na próxima */
    }
    unsigned r = rnd() % 10, ativo = (unsigned)(p->ritmo > 0 ? p->ritmo : RITMO_PADRAO);
    if (r >= ativo) { mudar(p, (r - ativo) & 1 ? E_PARADO : E_SENTADO, 0); return; }
    /* ativo: pesos bola 2, andar 2, plataformas 1, dançar 1, só entre as ligadas e possíveis */
    enum { BOLA, ANDAR, PLAT, DANCAR, VISITA, N_ACOES };
    unsigned peso[N_ACOES] = {
        [VISITA] = p->amigo && p->andar ? 2 : 0,
        [BOLA] = p->bola ? 2 : 0,
        [ANDAR] = p->andar ? 2 : 0,
        [PLAT] = p->plataformas && !p->trabalhando && !quer_arremessar(p) && !p->na_tabua ? 1 : 0,
        [DANCAR] = p->musica && p->dancar ? 1 : 0,
    };
    unsigned soma = 0;
    for (int i = 0; i < N_ACOES; i++) soma += peso[i];
    if (!soma) { mudar(p, E_PARADO, 0); return; }
    unsigned s = rnd() % soma;
    int acao = 0;
    while (s >= peso[acao]) s -= peso[acao++];
    if (acao == BOLA) { brincar(p, rnd); return; }
    if (acao == VISITA) {
        float dx = p->amigo_x - (p->x + p->w / 2.0f);
        if ((dx < 0 ? -dx : dx) <= p->w) { mudar(p, E_ACENO, 20); return; }
        if (p->pega_pega && (rnd() & 1)) { pet_cacar(p); return; }
        mudar(p, E_ANDANDO, 2 * TEMPO_CORRIDA);
        p->seguindo = 1;
        return;
    }
    if (acao == DANCAR) { mudar(p, E_OUVINDO, DANCA_MIN + (int)(rnd() % DANCA_VAR)); return; }
    if (acao == PLAT) {
        if (p->subida == SUBIDA_VOO) { /* quem voa não gera tábuas: decola daqui */
            if (voo_comecar(p, t, rnd)) return;
        } else if (escada_gerar(&p->escada, p, t, rnd)) {
            p->escada.ativa = 1;
            p->escada.pulou = 0;
            mudar(p, E_POUSO, 3); /* agacha antes do primeiro pulo */
            return;
        }
        if (!p->andar) { mudar(p, E_PARADO, 0); return; } /* não coube: anda, se puder */
    }
    p->dir = (rnd() & 1) ? 1 : -1;
    mudar(p, E_ANDANDO, 20 + (int)(rnd() % 60));
}

void pet_clique(Pet *p, unsigned (*rnd)(void)) {
    p->sentar_fixo = 0;
    if (p->est == E_PEGO || pet_no_ar(p) || raio_voando(p) || p->escada.ativa) return;
    if (p->est == E_ESCALANDO) { soltar_da_parede(p); return; }
    if (p->est == E_JANELA || p->est == E_STANDBY) { voltar_ao_normal(p); return; }
    p->raio.manual = 0; /* corta a luta (ou o raio) pedida no menu, como a da digitação */
    p->arroto.manual = 0;
    switch (rnd() % 3) {
    case 0:  mudar(p, E_PENSANDO, 30); break;
    case 1:  mudar(p, E_PULO, 10); break;
    default: mudar(p, E_ACENO, 15); break;
    }
}

int pet_ir_janela(Pet *p, float alvo_cx) {
    if (p->escada.ativa || p->na_tabua || (p->est != E_PARADO && p->est != E_SENTADO && p->est != E_ANDANDO
                                           && p->est != E_OUVINDO && p->est != E_TRABALHANDO)) return 0;
    mudar(p, E_ANDANDO, JANELA_TICKS);
    p->indo_janela = 1;
    p->janela_x = alvo_cx;
    p->dir = alvo_cx > p->x + p->w / 2.0f ? 1 : -1;
    return 1;
}

void pet_sair_janela(Pet *p) {
    if (p->est == E_JANELA || p->indo_janela) voltar_ao_normal(p);
}

static int livre_pro_menu(const Pet *p) {
    return !p->desligado && !p->escada.ativa && (p->est == E_PARADO || p->est == E_SENTADO || p->est == E_ANDANDO
           || p->est == E_OUVINDO || p->est == E_TRABALHANDO || p->est == E_DORMINDO || p->est == E_ALMOCO || p->est == E_JANELA);
}

int pet_ir_escalar(Pet *p, const Telas *t) {
    if (!livre_pro_menu(p) || p->na_tabua) return 0;
    const Ret *m = &t->r[tela_mais_proxima(t, (int)p->x + p->w / 2, (int)p->y + p->h - 1)];
    float cx = p->x + p->w / 2.0f, alvo = cx - m->l <= m->r - cx ? (float)m->l : (float)(m->r - p->w);
    float dist = alvo > p->x ? alvo - p->x : p->x - alvo;
    p->sentar_fixo = 0;
    mudar(p, E_ANDANDO, (int)(dist / VEL_ANDAR) + 50);
    p->indo_escalar = 1;
    p->escalar_x = alvo;
    p->dir = alvo < p->x ? -1 : 1;
    return 1;
}

void pet_sentar(Pet *p, int ativo) {
    p->sentar_fixo = ativo != 0;
    if (ativo && livre_pro_menu(p) && p->est != E_TRABALHANDO && p->est != E_SENTADO) mudar(p, E_SENTADO, 0);
    else if (!ativo && p->est == E_SENTADO) voltar_ao_normal(p);
}

void pet_standby(Pet *p, int ativo, const Telas *t, unsigned (*rnd)(void)) {
    if (!ativo) {
        if (p->est == E_STANDBY) voltar_ao_normal(p);
        return;
    }
    if (!livre_pro_menu(p) || p->est == E_TRABALHANDO) return;
    float v = (float)(STANDBY_VEL * px_de(p));
    p->sentar_fixo = 0;
    p->na_tabua = 0;
    p->sono_pendente = 0;
    p->standby_vx = rnd() & 1 ? v : -v;
    p->standby_vy = rnd() & 1 ? v : -v;
    encaixar(t, &p->x, &p->y, p->w, p->h);
    p->dir = p->standby_vx < 0 ? -1 : 1;
    mudar(p, E_STANDBY, 0);
}

int pet_em_standby(const Pet *p) { return p->est == E_STANDBY; }

void pet_parar(Pet *p) {
    if (p->est != E_ANDANDO && p->est != E_CORRENDO && p->est != E_CHUTANDO) return;
    p->chutes = 0;
    voltar_ao_normal(p);
}

Rotina rotina_do_horario(int h, int m) {
    if (h < 0 || h > 23 || m < 0 || m > 59) return ROT_LIVRE;
    int t = h * 60 + m;
    if (t >= 22 * 60 || t < 6 * 60) return ROT_NOITE;
    return t >= 11 * 60 + 30 && t < 12 * 60 + 30 ? ROT_ALMOCO : ROT_LIVRE;
}

int pet_rotina(Pet *p, Rotina r, int seg_sem_mexer, int dormiu_manual) {
    if (p->desligado) return 0;
    if (r == ROT_LIVRE) {
        if (p->cama && dormiu_manual) { p->cama = 0; return 1; } /* o Dormir do menu segue, sem a cama */
        if (!p->cama && p->est != E_ALMOCO) return 0;
        voltar_ao_normal(p);
        return 1;
    }
    if (seg_sem_mexer < ROTINA_OCIOSO_S || com_destino(p) || p->escada.ativa) return 0;
    if (r == ROT_NOITE ? p->cama || p->musica : p->est == E_ALMOCO) return 0;
    switch (p->est) {
    case E_PARADO: case E_ANDANDO: case E_SENTADO: case E_TRABALHANDO: case E_OUVINDO: case E_ALMOCO:
    case E_CORRENDO: case E_CHUTANDO:
        break;
    case E_DORMINDO:
        if (r == ROT_ALMOCO && dormiu_manual) return 0;
        break;
    default: return 0; /* no ar, com a bola na mão ou em animação: tenta na próxima */
    }
    p->chutes = 0;
    mudar(p, r == ROT_NOITE ? E_DORMINDO : E_ALMOCO, 0);
    p->cama = r == ROT_NOITE;
    return 1;
}

int pet_pensar(Pet *p, int ticks) {
    if (p->escada.ativa || com_destino(p) || (p->est != E_PARADO && p->est != E_SENTADO && p->est != E_ANDANDO)) return 0;
    mudar(p, E_PENSANDO, ticks);
    return 1;
}

int pet_avisar(Pet *p, int pulo) {
    if (p->escada.ativa || com_destino(p) || (p->est != E_PARADO && p->est != E_SENTADO && p->est != E_ANDANDO)) return 0;
    mudar(p, pulo ? E_PULO : E_ACENO, pulo ? 10 : 20);
    return 1;
}

int pet_forcar(Pet *p, int qual, const Telas *t, unsigned (*rnd)(void)) {
    if (qual == FORCA_TEMPESTADE) return pet_tempestade(p, t, rnd);
    if (p->desligado || p->escada.ativa || com_destino(p) || (p->est != E_PARADO && p->est != E_SENTADO && p->est != E_ANDANDO)) return 0;
    p->sentar_fixo = 0;
    switch (qual) {
    case FORCA_PARADO: mudar(p, E_PARADO, 0); return 1;
    case FORCA_ANDAR:
        p->dir = (rnd() & 1) ? 1 : -1;
        mudar(p, E_ANDANDO, 40);
        return 1;
    case FORCA_PULAR: return pet_avisar(p, 1);
    case FORCA_ACENAR: return pet_avisar(p, 0);
    case FORCA_PENSAR: return pet_pensar(p, 30);
    case FORCA_OUVIR: mudar(p, E_OUVINDO, DANCA_MIN); return 1;
    case FORCA_DANCAR: mudar(p, E_OUVINDO, DANCA_MIN + (int)(rnd() % DANCA_VAR)); return 1;
    case FORCA_CAIR: {
        const Ret *m = &t->r[tela_mais_proxima(t, (int)p->x + p->w / 2, (int)p->y)];
        float y = p->y - 6.0f * p->h;
        p->y = y < (float)m->t ? (float)m->t : y;
        pet_soltar(p, t, 0, 0);
        return 1;
    }
    case FORCA_ESCADA:
        if (p->subida != SUBIDA_ESCADA || !escada_gerar(&p->escada, p, t, rnd)) return 0;
        p->escada.ativa = 1;
        p->escada.pulou = 0;
        mudar(p, E_POUSO, 3);
        return 1;
    case FORCA_VOO: return p->subida == SUBIDA_VOO && voo_comecar(p, t, rnd);
    case FORCA_TRABALHAR: mudar(p, E_TRABALHANDO, 50); return 1; /* só alguns segundos: o de verdade vem do sinal do Claude */
    case FORCA_ALMOCO: return pet_rotina(p, ROT_ALMOCO, ROTINA_OCIOSO_S, 0);
    case FORCA_CAMA: return pet_rotina(p, ROT_NOITE, ROTINA_OCIOSO_S, 0);
    case FORCA_BOLA:
        if (!p->bola) return 0;
        pet_chamar_pra_bola(p, rnd);
        return 1;
    case FORCA_ARREMESSAR:
    case FORCA_RAIO:
        if (p->acao != (qual == FORCA_RAIO ? ACAO_RAIO : ACAO_CESTA)) return 0;
        p->arremessar = 1; /* teste vale mesmo com o arremesso desligado no menu */
        pet_set_digitando(p, 1);
        p->digitando = 0; /* um ciclo só: sem o sensor de teclado ligado, ninguém mais desliga */
        return 1;
    case FORCA_CORRER:
        if (!p->bola) return 0;
        mudar(p, E_CORRENDO, TEMPO_CORRIDA);
        return 1;
    case FORCA_SALTAR: {
        const Ret *m = &t->r[tela_mais_proxima(t, (int)p->x + p->w / 2, (int)p->y + p->h - 1)];
        int cx = (int)p->x + p->w / 2 + ((rnd() & 1) ? 2 : -2) * p->w;
        if (cx < m->l + p->w) cx = m->l + p->w;
        if (cx > m->r - p->w) cx = m->r - p->w;
        Ret alvo = { cx - p->w / 2, (int)p->y + p->h - 2 * p->h, cx + p->w / 2, (int)p->y + p->h };
        pet_saltar_para(p, &alvo);
        return 1;
    }
    }
    return 0;
}

void pet_pegar(Pet *p) {
    p->sentar_fixo = 0;
    p->sono_pendente = 0;
    p->luta_pedida = 0; /* arrastar desfaz o Lutar agora que esperava ele pousar */
    escada_encerrar(p);
    p->vx = 0;
    p->vy = 0;
    mudar(p, E_PEGO, 0);
}

static float limitar(float v) { return v > VY_MAX ? VY_MAX : v < -VY_MAX ? -VY_MAX : v; }

void pet_soltar(Pet *p, const Telas *t, float vx, float vy) {
    p->luta_pedida = 0; /* telas mudaram (ou o soltar do arrasto): sem luta pendente */
    escada_encerrar(p);
    encaixar(t, &p->x, &p->y, p->w, p->h);
    p->vx = limitar(vx);
    p->vy = limitar(vy);
    mudar(p, E_CAINDO, 0);
}

void pet_soltar_arrasto(Pet *p, const Telas *t, float vx, float vy, unsigned (*rnd)(void)) {
    if (p->subida != SUBIDA_VOO) { pet_soltar(p, t, vx, vy); return; }
    p->luta_pedida = 0;
    escada_encerrar(p);
    encaixar(t, &p->x, &p->y, p->w, p->h);
    voo_solto(p, t, limitar(vx), limitar(vy), rnd); /* encostado no chão, o primeiro tick pousa */
}

void pet_dormir(Pet *p) {
    p->luta_pedida = 0; /* mandaram dormir: o Lutar agora pendente fica pra outra vez */
    if (p->est == E_VOANDO) { /* desce flutuando e dorme ao pousar */
        p->sono_pendente = 1;
        voo_descer(p);
        return;
    }
    if (arremesso_no_ar(p)) { /* termina a queda e dorme ao pousar */
        p->sono_pendente = 1;
        mudar(p, E_CAINDO, 0);
        return;
    }
    int na_escada = p->escada.ativa && p->escada.atual >= 0;
    int pulando = p->escada.ativa && p->est == E_SALTO;
    escada_encerrar(p);
    if (na_escada || pulando) {
        p->sono_pendente = 1;
        if (!pulando) { p->vy = 0; mudar(p, E_CAINDO, 0); }
        return;
    }
    if (p->est != E_PEGO && !pet_no_ar(p) && p->est != E_ESCALANDO) mudar(p, E_DORMINDO, 0);
}

void pet_acordar(Pet *p) {
    p->sono_pendente = 0;
    if (p->est == E_DORMINDO) voltar_ao_normal(p);
}

void pet_set_trabalhando(Pet *p, int ativo) {
    if (p->desligado) { p->trabalhando = 0; return; }
    p->trabalhando = ativo != 0;
    if (ativo) {
        escada_encerrar(p);
        if (ocioso(p) || p->est == E_OUVINDO || p->est == E_STANDBY) mudar(p, E_TRABALHANDO, 0);
    } else if (p->est == E_TRABALHANDO) {
        voltar_ao_normal(p);
    }
}

void pet_set_musica(Pet *p, int ativo) {
    if (p->desligado) { p->musica = 0; return; }
    p->musica = ativo != 0;
    if (ativo) {
        if (p->cama) voltar_ao_normal(p);
        if (p->dancar && !p->trabalhando && !p->escada.ativa && ocioso(p)) mudar(p, E_OUVINDO, DANCA_MIN + DANCA_VAR / 2); /* comemora o começo */
    } else if (p->est == E_OUVINDO) {
        mudar(p, E_PARADO, 0);
    }
}

int detector_musica(DetectorMusica *d, float pico) {
    if (pico > LIMIAR_SOM) {
        d->silencio = 0;
        if (++d->com_som >= LEITURAS_LIGA) d->ativo = 1;
    } else {
        d->com_som = 0;
        if (++d->silencio >= LEITURAS_DESLIGA) d->ativo = 0;
    }
    return d->ativo;
}

int pet_precisa_timer(const Pet *p) {
    if (p->desligado) return 0;
    if (p->musica || p->escada.ativa || p->tempestade.ticks > 0) return 1; /* de fone as notinhas estão sempre subindo */
    return !(p->est == E_PARADO || p->est == E_SENTADO || p->est == E_DORMINDO || p->est == E_JANELA || p->est == E_ALMOCO);
}

int pet_com_fone(const Pet *p) {
    return p->musica;
}

void bola_init(Bola *b, int d, float x, float y) {
    *b = (Bola){ .x = x, .y = y, .d = d, .est = BOLA_PARADA };
}

void bola_tick(Bola *b, int chao_y, const Telas *t) {
    if (b->est == BOLA_PEGA || b->est == BOLA_NA_MAO) return;
    if (b->est == BOLA_PARADA) {
        if (b->y + b->d < chao_y - 1) b->est = BOLA_MOVENDO; /* chão sumiu */
        else return;
    }
    b->vy += BOLA_GRAVIDADE;
    if (b->vy > VY_MAX) b->vy = VY_MAX;
    if (cabe(t, b->x + b->vx, b->d, (int)b->y + b->d / 2)) b->x += b->vx;
    else b->vx = -b->vx * BOLA_PAREDE;
    if (b->vy < 0 && !cabe(t, b->x, b->d, (int)(b->y + b->vy))) {
        int k = tela_em(t, (int)b->x + b->d / 2, (int)b->y);
        if (k >= 0) b->y = (float)t->r[k].t;
        b->vy = 0;
    }
    b->y += b->vy;
    if (b->vy < 0 || b->y + b->d < chao_y) { b->vx *= ATRITO_AR; return; }
    b->y = (float)(chao_y - b->d);
    b->vy = b->vy > 4 ? -b->vy * BOLA_QUIQUE : 0;
    if (b->vy != 0) return;
    b->vx *= BOLA_ATRITO;
    if (b->vx < 0.3f && b->vx > -0.3f) { b->vx = 0; b->est = BOLA_PARADA; }
}

void bola_pegar(Bola *b) {
    b->vx = b->vy = 0;
    b->est = BOLA_PEGA;
}

void bola_soltar(Bola *b, const Telas *t, float vx, float vy) {
    encaixar(t, &b->x, &b->y, b->d, b->d);
    b->vx = limitar(vx);
    b->vy = limitar(vy);
    b->est = BOLA_MOVENDO;
}

int bola_precisa_timer(const Bola *b) {
    return b->est != BOLA_PARADA;
}

static void desistir(Pet *p) {
    p->chutes = 0;
    mudar(p, E_PARADO, 0);
}

static int sacando_no_chao(const Pet *p) {
    return p->est == E_SEGURANDO || p->est == E_LANCANDO || p->est == E_APROXIMANDO || p->est == E_IMPULSO;
}

int pet_sacando(const Pet *p) {
    return sacando_no_chao(p) || p->est == E_SAQUE || (p->est == E_POUSO && p->sacou);
}

/* vy (negativo) que sobe pelo menos `altura`, na ordem do tick: v += g, depois y += v */
static float vel_para_subir(float altura, float g) {
    float vy0 = 0, alto;
    do {
        vy0 -= 0.5f;
        float v = vy0;
        alto = 0;
        while (v < 0) { v += g; if (v < 0) alto -= v; }
    } while (alto < altura);
    return vy0;
}

static int ticks_ate_o_pico(float vy0) {
    int n = 0;
    for (float v = vy0; v < 0; n++) v = proximo_vy(v);
    return n;
}

static float centro_x(const Pet *p) { return p->x + p->w / 2.0f; }

/* quanto a pata do golpe fica à frente do centro do corpo: um pouco além da cabeça */
static float alcance_mao(const Pet *p) { return p->cabeca_dx + p->w / 4.0f; }

/* onde a bola fica levantada: em cima da cabeça, entre as duas patas */
static void bola_em_cima(const Pet *p, const Bola *b, float *x, float *y) {
    *x = centro_x(p) + p->dir * (p->cabeca_dx + p->w / 20.0f) - b->d / 2.0f;
    *y = p->y + p->h / 8.0f - b->d;
}

/* agacha e pega do chão, depois levanta até em cima da cabeça; no fim joga pro alto */
static void segurar(Pet *p, Bola *b) {
    int ti = p->tempo_estado;
    if (ti < TEMPO_PEGAR) {
        /* rola até encostar na pata esticada, no chão */
        float frente = p->w * 0.45f > p->cabeca_dx + p->w / 5.0f ? p->w * 0.45f : p->cabeca_dx + p->w / 5.0f;
        float encosta = centro_x(p) + p->dir * frente - (p->dir < 0 ? b->d : 0);
        b->x += (encosta - b->x) / 2;
        b->y = p->y + p->h - b->d;
        return;
    }
    float tx, ty;
    bola_em_cima(p, b, &tx, &ty);
    int falta = TEMPO_PEGAR + 4 - ti; /* sobe em 4 ticks */
    if (falta > 1) { b->x += (tx - b->x) / falta; b->y += (ty - b->y) / falta; }
    else { b->x = tx; b->y = ty; }
    if (ti < p->duracao) return;
    b->vy = vel_para_subir(LANCE_ALTURA * p->h, BOLA_GRAVIDADE);
    b->vx = p->dir * (float)p->w / LANCE_FRENTE;
    b->est = BOLA_MOVENDO;
    mudar(p, E_LANCANDO, TEMPO_LANCAR);
}

/* prevê a bola: em quantos ticks o centro dela desce até a pata no alto do salto, e onde estará */
static int prever(const Pet *p, const Bola *b, float *bx_out) {
    float mao = p->y - SAQUE_ALTURA * p->h - p->h / 8.0f;
    float by = b->y + b->d / 2.0f, bvy = b->vy, bx = b->x + b->d / 2.0f, bvx = b->vx;
    int n = 0;
    while (n < 90) {
        bvy += BOLA_GRAVIDADE;
        by += bvy;
        bx += bvx;
        bvx *= ATRITO_AR;
        n++;
        if (bvy > 0 && by >= mao) break;
    }
    *bx_out = bx;
    return n;
}

/* sai do chão: o salto ainda leva ele pra frente até o ponto do golpe (o "viagem") */
static void saltar(Pet *p, const Bola *b) {
    float bx, vy_pulo = vel_para_subir(SAQUE_ALTURA * p->h, GRAVIDADE);
    int n = prever(p, b, &bx), pico = ticks_ate_o_pico(vy_pulo);
    if (n > pico) n = pico; /* chegou cedo: sobe e espera a bola no alto */
    float a = 1, alvo = bx - p->dir * alcance_mao(p), max = (float)p->w / 6;
    for (int i = 0; i < n; i++) a *= ATRITO_AR;
    float vx = (alvo - centro_x(p)) * (1 - ATRITO_AR) / (1 - a);
    if (vx > max) vx = max;
    if (vx < -max) vx = -max;
    p->vx = p->na_tabua ? 0 : vx;
    p->vy = vy_pulo;
    p->bateu = 0;
    mudar(p, E_SAQUE, 0);
}

/* corre pra debaixo da bola e agacha pro impulso quando o tempo de subir bate com o dela descer */
static void aproximar(Pet *p, Bola *b, const Telas *t) {
    if (p->tempo_estado >= p->duracao || b->est == BOLA_PARADA) { desistir(p); return; }
    float bx;
    int n = prever(p, b, &bx), pico = ticks_ate_o_pico(vel_para_subir(SAQUE_ALTURA * p->h, GRAVIDADE));
    if (n <= pico + TEMPO_IMPULSO) { mudar(p, E_IMPULSO, TEMPO_IMPULSO); return; }
    float cx = centro_x(p), alvo = bx - p->dir * alcance_mao(p); /* a bola na frente, onde a pata alcança */
    if (bx - cx > 2) p->dir = 1;
    else if (bx - cx < -2) p->dir = -1;
    float onde = alvo - p->dir * p->w / 3.0f, dx = onde - cx, passo = (float)p->w / APROX_PASSO;
    if (dx > -passo && dx < passo) return; /* já no lugar: espera a bola */
    float mv = dx > 0 ? passo : -passo;
    if (!sai_da_tabua(p, mv) && cabe(t, p->x + mv, p->w, (int)p->y + p->h - 1)) p->x += mv;
}
/* no ar: a pata alta encontra a bola e manda ela forte pra frente */
static void golpear(Pet *p, Bola *b, unsigned (*rnd)(void)) {
    if (p->bateu || b->est != BOLA_MOVENDO) return;
    float hx = centro_x(p) + p->dir * alcance_mao(p), hy = p->y - p->h / 8.0f;
    float dx = b->x + b->d / 2.0f - hx, dy = b->y + b->d / 2.0f - hy;
    float rx = b->d / 2.0f + p->w / 5.0f, ry = b->d / 2.0f + p->h / 5.0f;
    if (dx < -rx || dx > rx || dy < -ry || dy > ry) return;
    b->vx = p->dir * ((float)p->w / SAQUE_FORCA + (float)(rnd() % (unsigned)(p->w / 10 + 1)));
    b->vy = -(float)p->h / 8.0f;
    p->bateu = p->tempo_estado + 1;
    p->chutes++;
}

static void soltar_da_mao(Bola *b) {
    if (b->est != BOLA_NA_MAO) return;
    b->vx = b->vy = 0;
    b->est = BOLA_MOVENDO;
}

void pet_com_bola(Pet *p, Bola *b, const Telas *t, unsigned (*rnd)(void)) {
    /* largou no meio (pego, trabalho, sono, clique...): a bola cai de onde estava */
    if (p->est != E_SEGURANDO) soltar_da_mao(b);
    if (sacando_no_chao(p) || p->est == E_SAQUE) {
        if (!p->bola || !p->volei || b->est == BOLA_PEGA) {
            soltar_da_mao(b);
            if (p->est != E_SAQUE) desistir(p); /* no ar ele só termina o salto */
            return;
        }
        if (p->est == E_SEGURANDO) segurar(p, b);
        else if (p->est == E_LANCANDO) { if (p->tempo_estado >= p->duracao) mudar(p, E_APROXIMANDO, TEMPO_APROX_MAX); }
        else if (p->est == E_APROXIMANDO) aproximar(p, b, t);
        else if (p->est == E_IMPULSO) { if (p->tempo_estado >= p->duracao) saltar(p, b); }
        else golpear(p, b, rnd);
        return;
    }
    if (p->est != E_CORRENDO) return;
    int pes = (int)p->y + p->h, fundo = (int)b->y + b->d;
    /* parada em cima de outra janela fica fora de alcance */
    if (!p->bola || b->est == BOLA_PEGA || (b->est == BOLA_PARADA && (fundo - pes > 6 || pes - fundo > 6))) {
        desistir(p);
        return;
    }
    float dx = (b->x + b->d / 2.0f) - (p->x + p->w / 2.0f);
    if (dx > 2) p->dir = 1;
    else if (dx < -2) p->dir = -1;
    float alcance = (p->w + b->d) / 2.0f - 2;
    if ((dx < 0 ? -dx : dx) <= alcance && fundo >= (int)p->y + p->h / 2 && fundo <= pes + 2) {
        if (p->volei) {
            /* vôlei: pega com as mãos em vez de chutar */
            b->vx = b->vy = 0;
            b->est = BOLA_NA_MAO;
            mudar(p, E_SEGURANDO, TEMPO_PEGAR + TEMPO_LEVANTAR);
            segurar(p, b);
            return;
        }
        b->vx = p->dir * (10.0f + (float)(rnd() % 8));
        b->vy = -(6.0f + (float)(rnd() % 8));
        b->est = BOLA_MOVENDO;
        p->chutes++;
        mudar(p, E_CHUTANDO, TEMPO_CHUTE);
        return;
    }
    if (dx > -2 && dx < 2) return; /* bola no ar bem em cima: espera cair */
    if (!sai_da_tabua(p, p->dir * VEL_CORRER) && cabe(t, p->x + p->dir * VEL_CORRER, p->w, pes - 1)) p->x += p->dir * VEL_CORRER;
    else desistir(p);
}

void pet_desligar(Pet *p) {
    p->luta_pedida = 0;
    escada_encerrar(p);
    p->trabalhando = p->musica = p->digitando = 0;
    p->sono_pendente = p->chutes = 0;
    p->vx = p->vy = 0;
    p->desligado = 1;
    mudar(p, E_PARADO, 0);
}

void pet_ligar(Pet *p, const Telas *t) {
    p->desligado = 0;
    p->arr.sem_lugar = 0;
    pet_soltar(p, t, 0, 0); /* volta de onde estava e cai até o chão de agora */
}

/* valor logo depois de `"chave":`; NULL se a chave não existe (o aspas fecha a chave, então "pidDomain" não casa com "pid") */
static const char *valor_json(const char *json, const char *chave) {
    char padrao[32];
    size_t n = strlen(chave);
    if (n + 4 > sizeof padrao) return NULL;
    padrao[0] = '"';
    memcpy(padrao + 1, chave, n);
    memcpy(padrao + 1 + n, "\":", 3);
    const char *p = strstr(json, padrao);
    return p ? p + n + 3 : NULL;
}

int sessao_claude_ler(const char *json, SessaoClaude *s) {
    const char *pid = valor_json(json, "pid"), *status = valor_json(json, "status");
    if (!pid || !status || *pid < '0' || *pid > '9' || *status != '"') return 0;
    s->pid = strtoul(pid, NULL, 10);
    s->ocupado = strncmp(status, "\"busy\"", 6) == 0;
    const char *ini = valor_json(json, "procStart");
    s->inicio = ini && *ini == '"' ? strtoull(ini + 1, NULL, 10) : 0;
    return s->pid != 0;
}

Ret posicao_balao(Ret corpo, int bw, int bh, int folga, Ret tela) {
    int x = corpo.r + folga;
    if (x + bw > tela.r) x = corpo.l - folga - bw;
    if (x > tela.r - bw) x = tela.r - bw;
    if (x < tela.l) x = tela.l;
    int y = corpo.t + (corpo.b - corpo.t) * 3 / 8 - bh;
    if (y > tela.b - bh) y = tela.b - bh;
    if (y < tela.t) y = tela.t;
    return (Ret){ x, y, x + bw, y + bh };
}

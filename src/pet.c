#include "pet.h"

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

static void mudar(Pet *p, Estado e, int duracao) {
    p->est = e;
    p->tempo_estado = 0;
    p->duracao = duracao;
    p->seguindo = 0;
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
    p->vx = p->vy = 0;
    mudar(p, E_ARREMESSO, 0);
}

/* Lutar agora (ou a Chegada em Wakanda) pedido no ar: pousou (ou acordou), a cena começa; digitando, a
   próxima coisa é a cesta (se coube aqui); senão o notebook ou parado */
static void voltar_ao_normal(Pet *p) {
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

static int ocioso(const Pet *p) {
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
static void voo_descer(Pet *p) {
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

static int px_de(const Pet *p) { return p->h / 16 > 0 ? p->h / 16 : 1; } /* o corpo tem 16 pixels de altura */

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
static int mt_rapida(int fase);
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
    return pet_no_ar(p) || raio_voando(p) || luta_rapida(p);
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

static float suave(float u) { return u <= 0 ? 0 : u >= 1 ? 1 : u * u * (3 - 2 * u); } /* sai devagar, chega devagar */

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
    r->voo = (r->alcance + RAIO_VEL - 1) / RAIO_VEL;
    r->bordao = -1;
    r->fase = RAIO_CARGA;
    r->t = 0;
    r->n = RAIO_TICKS_CARGA;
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

static int luta_comecar(Pet *p, const Telas *t, unsigned (*rnd)(void));
static void luta_tick(Pet *p);
static int wakanda_comecar(Pet *p, const Telas *t, unsigned (*rnd)(void));
static void wakanda_tick(Pet *p);
static int martelo_comecar(Pet *p, const Telas *t, unsigned (*rnd)(void));
static void martelo_tick(Pet *p);

/* Primeiro tick: pra onde está virado, se o raio vai inteiro; senão pro lado com mais espaço. Digitando,
   é sempre o raio (a luta, a Wakanda e o martelo só vêm pelo menu). Pedida no menu (manual), é a cena pedida na
   hora; sem lugar pra ela, um raio só, e acabou. */
static void raio_inicio(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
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
    if (p->est != E_ARREMESSO || p->acao != ACAO_RAIO) return -1;
    return p->raio.fase == RAIO_DISPARO || p->raio.fase == RAIO_PAUSA ? p->raio.bordao : -1;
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
static unsigned misturar(unsigned x) {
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
static const signed char DIR16[16][2] = {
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
static int luta_comecar(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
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

static void luta_tick(Pet *p) {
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
    if (pet_em_martelo(p)) return (CeuCena){ &p->mt.telas, p->mt.semente, p->mt.ceu, TROVAO_FAIXA };
    if (pet_em_wakanda(p))
        return (CeuCena){ &p->wk.telas, p->wk.semente + (p->wk.fase == WK_ERGUE ? 0x5BD1E995u : 0u), p->wk.ceu, WK_TROVAO_FAIXA };
    return (CeuCena){ &p->luta.telas, p->luta.semente, p->luta.ceu, TROVAO_FAIXA };
}

int pet_trovao_visivel(const Pet *p) {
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
static int wakanda_comecar(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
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

static void wakanda_tick(Pet *p) {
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
static int mt_rapida(int fase) {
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
static int martelo_comecar(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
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

static void martelo_tick(Pet *p) {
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

static void soltar_da_parede(Pet *p);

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

static void soltar_da_parede(Pet *p) {
    p->vx = -p->dir * EMPURRAO_PAREDE;
    p->vy = 0;
    mudar(p, E_CAINDO, 0);
}

void pet_tick(Pet *p, int chao_y, const Telas *t, unsigned (*rnd)(void)) {
    if (p->desligado) return;
    p->ticks++;
    p->tempo_estado++;

    if (p->est == E_PEGO) return;
    if (p->est == E_ARREMESSO) {
        if (p->acao == ACAO_RAIO) raio_tick(p, chao_y, t, rnd);
        else arremesso_tick(p, chao_y, t, rnd);
        return;
    }
    if (p->est == E_VOANDO) {
        voo_tick(p, chao_y, t, rnd);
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
        if (p->seguindo) {
            float dx = p->amigo_x - (p->x + p->w / 2.0f);
            if (!p->amigo || p->tempo_estado >= p->duracao) { voltar_ao_normal(p); break; }
            if ((dx < 0 ? -dx : dx) <= p->w) { mudar(p, E_ACENO, 20); break; }
            p->dir = dx > 0 ? 1 : -1;
            if (sai_da_tabua(p, p->dir * VEL_ANDAR) || !cabe(t, p->x + p->dir * VEL_ANDAR, p->w, (int)p->y + p->h - 1)) voltar_ao_normal(p);
            else p->x += p->dir * VEL_ANDAR;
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

void pet_decidir(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
    if (p->desligado || (p->est != E_PARADO && p->est != E_SENTADO) || p->escada.ativa) return;
    if (quer_arremessar(p)) {
        if (!p->arr.sem_lugar) { comecar_arremesso(p); return; }
        p->arr.sem_lugar = 0; /* não coube: segue a vida (andando acha lugar) e tenta na próxima */
    }
    unsigned r = rnd() % 10;
    if (r == 8) { mudar(p, E_SENTADO, 0); return; }
    if (r == 9) { mudar(p, E_PARADO, 0); return; }
    /* 80% ativo: pesos bola 2, andar 2, plataformas 1, dançar 1, só entre as ligadas e possíveis */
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
    if (p->est == E_PEGO || pet_no_ar(p) || raio_voando(p) || p->escada.ativa) return;
    if (p->est == E_ESCALANDO) { soltar_da_parede(p); return; }
    p->raio.manual = 0; /* corta a luta (ou o raio) pedida no menu, como a da digitação */
    switch (rnd() % 3) {
    case 0:  mudar(p, E_PENSANDO, 30); break;
    case 1:  mudar(p, E_PULO, 10); break;
    default: mudar(p, E_ACENO, 15); break;
    }
}

int pet_pensar(Pet *p, int ticks) {
    if (p->escada.ativa || (p->est != E_PARADO && p->est != E_SENTADO && p->est != E_ANDANDO)) return 0;
    mudar(p, E_PENSANDO, ticks);
    return 1;
}

void pet_pegar(Pet *p) {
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
        if (ocioso(p) || p->est == E_OUVINDO) mudar(p, E_TRABALHANDO, 0);
    } else if (p->est == E_TRABALHANDO) {
        voltar_ao_normal(p);
    }
}

void pet_set_musica(Pet *p, int ativo) {
    if (p->desligado) { p->musica = 0; return; }
    p->musica = ativo != 0;
    if (ativo) {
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
    if (p->musica || p->escada.ativa) return 1; /* de fone as notinhas estão sempre subindo */
    return !(p->est == E_PARADO || p->est == E_SENTADO || p->est == E_DORMINDO);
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

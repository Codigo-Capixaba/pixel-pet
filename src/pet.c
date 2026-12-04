#include "pet.h"

#include <limits.h>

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
}

static int quer_arremessar(const Pet *p) { return p->arremessar && p->digitando && !p->desligado; }

/* voo, rede, batida no aro, queda e quiques da volta; mira e comemoração são no chão */
static int arremesso_no_ar(const Pet *p) {
    return p->est == E_ARREMESSO && p->arr.fase != ARR_INICIO && p->arr.fase != ARR_MIRA && p->arr.fase != ARR_FESTA;
}

/* a cesta é posta no primeiro tick (precisa das telas e do chão) */
static void comecar_arremesso(Pet *p) {
    p->arr.fase = ARR_INICIO;
    p->arr.t = 0;
    p->vx = p->vy = 0;
    mudar(p, E_ARREMESSO, 0);
}

/* digitando, a próxima coisa é a cesta (se coube aqui); senão o notebook ou parado */
static void voltar_ao_normal(Pet *p) {
    if (quer_arremessar(p) && !p->escada.ativa && !p->arr.sem_lugar) {
        comecar_arremesso(p);
        return;
    }
    mudar(p, p->trabalhando ? E_TRABALHANDO : E_PARADO, 0);
}

static int ocioso(const Pet *p) {
    return p->est == E_PARADO || p->est == E_ANDANDO || p->est == E_SENTADO || p->est == E_DORMINDO
        || p->est == E_CORRENDO || p->est == E_CHUTANDO;
}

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

void escada_encerrar(Pet *p) {
    Escada *e = &p->escada;
    for (int i = 0; i < e->n; i++) e->viva[i] = 0;
    e->ativa = e->pulou = 0;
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

void plat_mover(PlatUsuario *u, int i, int l, int topo, const Telas *t, Pet *p) {
    if (i < 0 || i >= MAX_PLAT_USUARIO || !u->viva[i]) return;
    Ret antes = u->r[i];
    int levar = pet_em_cima(p, &antes);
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
    return p->est == E_CAINDO || p->est == E_SALTO || arremesso_no_ar(p);
}

int pet_cesta_visivel(const Pet *p) {
    return !p->desligado && p->est == E_ARREMESSO && p->arr.fase != ARR_INICIO;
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
        arremesso_tick(p, chao_y, t, rnd);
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
    if (p->est == E_CAINDO || p->est == E_SALTO) {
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
            p->arr.sem_lugar = 0; /* lugar novo: a cesta pode caber */
            if (p->escada.ativa && p->escada.pulou) escada_pousou(p);
            if (p->sono_pendente) { p->sono_pendente = 0; mudar(p, E_DORMINDO, 0); }
            else mudar(p, E_POUSO, p->escada.ativa ? 5 : 3);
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
        if (cabe(t, p->x + p->dir * VEL_ANDAR, p->w, (int)p->y + p->h - 1)) p->x += p->dir * VEL_ANDAR;
        /* parede (sem tela ao lado, ou chão de lá mais alto): às vezes escala, senão vira */
        else if (p->escalar && rnd() % 100 < CHANCE_ESCALAR) { mudar(p, E_ESCALANDO, 60 + (int)(rnd() % 200)); break; }
        else p->dir = -p->dir;
        if (p->tempo_estado >= p->duracao) voltar_ao_normal(p);
        break;
    case E_POUSO: case E_PENSANDO: case E_PULO: case E_ACENO: case E_OUVINDO: case E_CORRENDO:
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
    enum { BOLA, ANDAR, PLAT, DANCAR, N_ACOES };
    unsigned peso[N_ACOES] = {
        [BOLA] = p->bola ? 2 : 0,
        [ANDAR] = p->andar ? 2 : 0,
        [PLAT] = p->plataformas && !p->trabalhando && !quer_arremessar(p) ? 1 : 0,
        [DANCAR] = p->musica && p->dancar ? 1 : 0,
    };
    unsigned soma = 0;
    for (int i = 0; i < N_ACOES; i++) soma += peso[i];
    if (!soma) { mudar(p, E_PARADO, 0); return; }
    unsigned s = rnd() % soma;
    int acao = 0;
    while (s >= peso[acao]) s -= peso[acao++];
    if (acao == BOLA) { brincar(p, rnd); return; }
    if (acao == DANCAR) { mudar(p, E_OUVINDO, DANCA_MIN + (int)(rnd() % DANCA_VAR)); return; }
    if (acao == PLAT) {
        if (escada_gerar(&p->escada, p, t, rnd)) {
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
    if (p->est == E_PEGO || pet_no_ar(p) || p->escada.ativa) return;
    if (p->est == E_ESCALANDO) { soltar_da_parede(p); return; }
    switch (rnd() % 3) {
    case 0:  mudar(p, E_PENSANDO, 30); break;
    case 1:  mudar(p, E_PULO, 10); break;
    default: mudar(p, E_ACENO, 15); break;
    }
}

void pet_pegar(Pet *p) {
    p->sono_pendente = 0;
    escada_encerrar(p);
    p->vx = 0;
    p->vy = 0;
    mudar(p, E_PEGO, 0);
}

static float limitar(float v) { return v > VY_MAX ? VY_MAX : v < -VY_MAX ? -VY_MAX : v; }

void pet_soltar(Pet *p, const Telas *t, float vx, float vy) {
    escada_encerrar(p);
    encaixar(t, &p->x, &p->y, p->w, p->h);
    p->vx = limitar(vx);
    p->vy = limitar(vy);
    mudar(p, E_CAINDO, 0);
}

void pet_dormir(Pet *p) {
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
    if (p->est != E_PEGO && p->est != E_CAINDO && p->est != E_SALTO && p->est != E_ESCALANDO) mudar(p, E_DORMINDO, 0);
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
    if (b->est == BOLA_PEGA) return;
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

void pet_com_bola(Pet *p, Bola *b, const Telas *t, unsigned (*rnd)(void)) {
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
        b->vx = p->dir * (10.0f + (float)(rnd() % 8));
        b->vy = -(6.0f + (float)(rnd() % 8));
        b->est = BOLA_MOVENDO;
        p->chutes++;
        mudar(p, E_CHUTANDO, TEMPO_CHUTE);
        return;
    }
    if (dx > -2 && dx < 2) return; /* bola no ar bem em cima: espera cair */
    if (cabe(t, p->x + p->dir * VEL_CORRER, p->w, pes - 1)) p->x += p->dir * VEL_CORRER;
    else desistir(p);
}

void pet_desligar(Pet *p) {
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

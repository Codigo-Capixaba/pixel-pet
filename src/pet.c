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

static void voltar_ao_normal(Pet *p) {
    mudar(p, p->trabalhando ? E_TRABALHANDO : E_PARADO, 0);
}

static int ocioso(const Pet *p) {
    return p->est == E_PARADO || p->est == E_ANDANDO || p->est == E_SENTADO || p->est == E_DORMINDO
        || p->est == E_CORRENDO || p->est == E_CHUTANDO
        || p->est == E_SEGURANDO || p->est == E_LANCANDO || p->est == E_APROXIMANDO || p->est == E_IMPULSO;
}

static int no_ar(const Pet *p) { return p->est == E_CAINDO || p->est == E_SALTO || p->est == E_SAQUE; }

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
    return !no_ar(p) && p->est != E_PEGO && (int)p->y + p->h == r->t && cobre_x(r, cx);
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

void pet_init(Pet *p, int w, int h, float x, float y) {
    *p = (Pet){ .x = x, .y = y, .w = w, .h = h, .dir = 1, .est = E_PARADO, .andar = 1, .escalar = 1, .dancar = 1 };
}

static void soltar_da_parede(Pet *p) {
    p->vx = -p->dir * EMPURRAO_PAREDE;
    p->vy = 0;
    mudar(p, E_CAINDO, 0);
}

void pet_tick(Pet *p, int chao_y, const Telas *t, unsigned (*rnd)(void)) {
    p->ticks++;
    p->tempo_estado++;

    if (p->est == E_PEGO) return;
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
    if (no_ar(p)) {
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
    if (!p->bola || p->escada.ativa || p->est == E_TRABALHANDO || p->est == E_PEGO || no_ar(p) || p->est == E_ESCALANDO) return;
    brincar(p, rnd);
}

void pet_decidir(Pet *p, const Telas *t, unsigned (*rnd)(void)) {
    if ((p->est != E_PARADO && p->est != E_SENTADO) || p->escada.ativa) return;
    unsigned r = rnd() % 10;
    if (r == 8) { mudar(p, E_SENTADO, 0); return; }
    if (r == 9) { mudar(p, E_PARADO, 0); return; }
    /* 80% ativo: pesos bola 2, andar 2, plataformas 1, dançar 1, só entre as ligadas e possíveis */
    enum { BOLA, ANDAR, PLAT, DANCAR, VISITA, N_ACOES };
    unsigned peso[N_ACOES] = {
        [VISITA] = p->amigo && p->andar ? 2 : 0,
        [BOLA] = p->bola ? 2 : 0,
        [ANDAR] = p->andar ? 2 : 0,
        [PLAT] = p->plataformas && !p->trabalhando && !p->na_tabua ? 1 : 0,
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
    if (p->est == E_PEGO || no_ar(p) || p->escada.ativa) return;
    if (p->est == E_ESCALANDO) { soltar_da_parede(p); return; }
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
    int na_escada = p->escada.ativa && p->escada.atual >= 0;
    int pulando = p->escada.ativa && p->est == E_SALTO;
    escada_encerrar(p);
    if (na_escada || pulando) {
        p->sono_pendente = 1;
        if (!pulando) { p->vy = 0; mudar(p, E_CAINDO, 0); }
        return;
    }
    if (p->est != E_PEGO && !no_ar(p) && p->est != E_ESCALANDO) mudar(p, E_DORMINDO, 0);
}

void pet_acordar(Pet *p) {
    p->sono_pendente = 0;
    if (p->est == E_DORMINDO) voltar_ao_normal(p);
}

void pet_set_trabalhando(Pet *p, int ativo) {
    p->trabalhando = ativo != 0;
    if (ativo) {
        escada_encerrar(p);
        if (ocioso(p) || p->est == E_OUVINDO) mudar(p, E_TRABALHANDO, 0);
    } else if (p->est == E_TRABALHANDO) {
        voltar_ao_normal(p);
    }
}

void pet_set_musica(Pet *p, int ativo) {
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

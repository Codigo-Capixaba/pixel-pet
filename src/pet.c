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

static void voltar_ao_normal(Pet *p) {
    mudar(p, p->trabalhando ? E_TRABALHANDO : E_PARADO, 0);
}

static int ocioso(const Pet *p) {
    return p->est == E_PARADO || p->est == E_ANDANDO || p->est == E_SENTADO || p->est == E_DORMINDO
        || p->est == E_CORRENDO || p->est == E_CHUTANDO;
}

void pet_init(Pet *p, int w, int h, float x, float y) {
    *p = (Pet){ .x = x, .y = y, .w = w, .h = h, .dir = 1, .est = E_PARADO };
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
    if (p->est == E_CAINDO) {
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
            mudar(p, E_POUSO, 3);
        }
        return;
    }

    if (p->y + p->h < chao_y - 1) {
        p->vy = 0;
        mudar(p, E_CAINDO, 0);
        return;
    }
    p->y = (float)(chao_y - p->h);

    switch (p->est) {
    case E_ANDANDO:
        if (cabe(t, p->x + p->dir * VEL_ANDAR, p->w, (int)p->y + p->h - 1)) p->x += p->dir * VEL_ANDAR;
        /* parede (sem tela ao lado, ou chão de lá mais alto): às vezes escala, senão vira */
        else if (rnd() % 100 < CHANCE_ESCALAR) { mudar(p, E_ESCALANDO, 60 + (int)(rnd() % 200)); break; }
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
    if (!p->bola || p->est == E_TRABALHANDO || p->est == E_PEGO || p->est == E_CAINDO || p->est == E_ESCALANDO) return;
    brincar(p, rnd);
}

void pet_decidir(Pet *p, unsigned (*rnd)(void)) {
    if (p->est != E_PARADO && p->est != E_SENTADO) return;
    if (p->bola && rnd() % 10 < CHANCE_BOLA) { brincar(p, rnd); return; }
    unsigned r = rnd() % 10;
    if (r < 5) {
        p->dir = (rnd() & 1) ? 1 : -1;
        mudar(p, E_ANDANDO, 20 + (int)(rnd() % 60));
    } else if (r < 7) {
        mudar(p, E_SENTADO, 0);
    } else if (p->musica) {
        mudar(p, E_OUVINDO, DANCA_MIN + (int)(rnd() % DANCA_VAR));
    } else {
        mudar(p, E_PARADO, 0);
    }
}

void pet_clique(Pet *p, unsigned (*rnd)(void)) {
    if (p->est == E_PEGO || p->est == E_CAINDO) return;
    if (p->est == E_ESCALANDO) { soltar_da_parede(p); return; }
    switch (rnd() % 3) {
    case 0:  mudar(p, E_PENSANDO, 30); break;
    case 1:  mudar(p, E_PULO, 10); break;
    default: mudar(p, E_ACENO, 15); break;
    }
}

void pet_pegar(Pet *p) {
    p->vx = 0;
    p->vy = 0;
    mudar(p, E_PEGO, 0);
}

static float limitar(float v) { return v > VY_MAX ? VY_MAX : v < -VY_MAX ? -VY_MAX : v; }

void pet_soltar(Pet *p, const Telas *t, float vx, float vy) {
    encaixar(t, &p->x, &p->y, p->w, p->h);
    p->vx = limitar(vx);
    p->vy = limitar(vy);
    mudar(p, E_CAINDO, 0);
}

void pet_dormir(Pet *p) {
    if (p->est != E_PEGO && p->est != E_CAINDO && p->est != E_ESCALANDO) mudar(p, E_DORMINDO, 0);
}

void pet_acordar(Pet *p) {
    if (p->est == E_DORMINDO) voltar_ao_normal(p);
}

void pet_set_trabalhando(Pet *p, int ativo) {
    p->trabalhando = ativo != 0;
    if (ativo) {
        if (ocioso(p) || p->est == E_OUVINDO) mudar(p, E_TRABALHANDO, 0);
    } else if (p->est == E_TRABALHANDO) {
        voltar_ao_normal(p);
    }
}

void pet_set_musica(Pet *p, int ativo) {
    p->musica = ativo != 0;
    if (ativo) {
        if (!p->trabalhando && ocioso(p)) mudar(p, E_OUVINDO, DANCA_MIN + DANCA_VAR / 2); /* comemora o começo */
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
    if (p->musica) return 1; /* de fone as notinhas estão sempre subindo */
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

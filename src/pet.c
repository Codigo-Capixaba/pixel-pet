#include "pet.h"

static int cobre_x(const Ret *r, int x) { return x >= r->l && x < r->r; }

int superficie_abaixo(int x_centro, int y_pes, const Ret *janelas, int n, Ret area) {
    int chao = area.b;
    for (int i = 0; i < n; i++) {
        const Ret *w = &janelas[i];
        if (!cobre_x(w, x_centro) || w->t <= area.t || w->t >= chao || w->t < y_pes) continue;
        /* topo escondido atrás de uma janela mais acima na ordem z não é superfície */
        int coberto = 0;
        for (int j = 0; j < i && !coberto; j++)
            coberto = cobre_x(&janelas[j], x_centro) && janelas[j].t < w->t && janelas[j].b >= w->t;
        if (!coberto) chao = w->t;
    }
    return chao;
}

static void mudar(Pet *p, Estado e, int duracao) {
    p->est = e;
    p->tempo_estado = 0;
    p->duracao = duracao;
}

static void voltar_ao_normal(Pet *p) { mudar(p, p->trabalhando ? E_TRABALHANDO : E_PARADO, 0); }

void pet_init(Pet *p, int w, int h, float x, float y) {
    *p = (Pet){ .x = x, .y = y, .w = w, .h = h, .dir = 1, .est = E_PARADO };
}

void pet_tick(Pet *p, int chao_y, Ret area, unsigned (*rnd)(void)) {
    (void)rnd;
    p->ticks++;
    p->tempo_estado++;

    if (p->est == E_PEGO) return;
    if (p->est == E_CAINDO) {
        p->vy += GRAVIDADE;
        if (p->vy > VY_MAX) p->vy = VY_MAX;
        p->x += p->vx;
        p->vx *= ATRITO_AR;
        if (p->x < area.l) { p->x = (float)area.l; p->vx = -p->vx * QUIQUE; }
        if (p->x + p->w > area.r) { p->x = (float)(area.r - p->w); p->vx = -p->vx * QUIQUE; }
        p->y += p->vy;
        if (p->y < area.t) { p->y = (float)area.t; if (p->vy < 0) p->vy = 0; }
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
        p->x += p->dir * VEL_ANDAR;
        if (p->x < area.l) { p->x = (float)area.l; p->dir = 1; }
        if (p->x + p->w > area.r) { p->x = (float)(area.r - p->w); p->dir = -1; }
        if (p->tempo_estado >= p->duracao) voltar_ao_normal(p);
        break;
    case E_POUSO: case E_PENSANDO: case E_PULO: case E_ACENO:
        if (p->tempo_estado >= p->duracao) voltar_ao_normal(p);
        break;
    default:
        break;
    }
}

void pet_decidir(Pet *p, unsigned (*rnd)(void)) {
    if (p->est != E_PARADO && p->est != E_SENTADO) return;
    unsigned r = rnd() % 10;
    if (r < 5) {
        p->dir = (rnd() & 1) ? 1 : -1;
        mudar(p, E_ANDANDO, 20 + (int)(rnd() % 60));
    } else if (r < 7) {
        mudar(p, E_SENTADO, 0);
    } else {
        mudar(p, E_PARADO, 0);
    }
}

void pet_clique(Pet *p, unsigned (*rnd)(void)) {
    if (p->est == E_PEGO || p->est == E_CAINDO) return;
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

void pet_soltar(Pet *p, Ret area, float vx, float vy) {
    if (p->x < area.l) p->x = (float)area.l;
    if (p->x + p->w > area.r) p->x = (float)(area.r - p->w);
    if (p->y < area.t) p->y = (float)area.t;
    if (p->y + p->h > area.b) p->y = (float)(area.b - p->h);
    p->vx = limitar(vx);
    p->vy = limitar(vy);
    mudar(p, E_CAINDO, 0);
}

void pet_dormir(Pet *p) {
    if (p->est != E_PEGO && p->est != E_CAINDO) mudar(p, E_DORMINDO, 0);
}

void pet_acordar(Pet *p) {
    if (p->est == E_DORMINDO) voltar_ao_normal(p);
}

void pet_set_trabalhando(Pet *p, int ativo) {
    p->trabalhando = ativo != 0;
    if (ativo) {
        if (p->est == E_PARADO || p->est == E_ANDANDO || p->est == E_SENTADO || p->est == E_DORMINDO)
            mudar(p, E_TRABALHANDO, 0);
    } else if (p->est == E_TRABALHANDO) {
        mudar(p, E_PARADO, 0);
    }
}

int pet_precisa_timer(const Pet *p) {
    return !(p->est == E_PARADO || p->est == E_SENTADO || p->est == E_DORMINDO);
}

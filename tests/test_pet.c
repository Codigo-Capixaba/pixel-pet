#include <stdio.h>
#include "../src/pet.h"

static int falhas, total;
#define CHECK(cond) do { total++; if (!(cond)) { falhas++; \
    printf("FALHOU %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

static unsigned seq[16], seq_i;
static unsigned rnd_seq(void) { return seq[seq_i++ % 16]; }
static void rnd_fixo(unsigned v) { for (int i = 0; i < 16; i++) seq[i] = v; seq_i = 0; }

static const Ret AREA = { 0, 0, 1920, 1040 };

static Pet novo(float x, float y) { Pet p; pet_init(&p, 80, 64, x, y); return p; }

static void test_superficie(void) {
    Ret j[3] = { { 100, 500, 900, 800 }, { 0, 0, 1920, 1040 }, { 1000, 300, 1500, 700 } };
    /* sem janela embaixo: chão */
    CHECK(superficie_abaixo(50, 200, NULL, 0, AREA) == 1040);
    /* topo de janela abaixo dos pés */
    CHECK(superficie_abaixo(400, 200, j, 1, AREA) == 500);
    /* janela que não cobre x_centro é ignorada */
    CHECK(superficie_abaixo(950, 200, j, 1, AREA) == 1040);
    /* maximizada (topo <= area.t) é ignorada */
    CHECK(superficie_abaixo(1200, 200, j + 1, 1, AREA) == 1040);
    /* escolhe o topo mais alto entre as que estão abaixo */
    Ret k[2] = { { 0, 700, 800, 900 }, { 0, 400, 800, 600 } };
    CHECK(superficie_abaixo(300, 100, k, 2, AREA) == 400);
    /* janela cujo topo está acima dos pés não serve */
    CHECK(superficie_abaixo(300, 450, k, 2, AREA) == 700);
    /* em pé exatamente no topo conta como em cima */
    CHECK(superficie_abaixo(300, 400, k, 2, AREA) == 400);
    /* topo coberto por janela acima na ordem z não serve */
    Ret z[2] = { { 0, 300, 600, 800 }, { 0, 500, 800, 900 } };
    CHECK(superficie_abaixo(300, 100, z, 2, AREA) == 300);
    CHECK(superficie_abaixo(300, 350, z, 2, AREA) == 1040);
    CHECK(superficie_abaixo(700, 350, z, 2, AREA) == 500);
}

static void test_queda(void) {
    Pet p = novo(500, 100);
    pet_pegar(&p);
    CHECK(p.est == E_PEGO);
    pet_soltar(&p, AREA, 0, 0);
    CHECK(p.est == E_CAINDO);
    float y0 = p.y;
    pet_tick(&p, 1040, AREA, rnd_seq);
    CHECK(p.y > y0);
    int n = 0;
    while (p.est == E_CAINDO && n++ < 500) {
        CHECK(p.vy <= VY_MAX);
        pet_tick(&p, 1040, AREA, rnd_seq);
    }
    CHECK(p.est == E_POUSO);
    CHECK((int)p.y + p.h == 1040);
    n = 0;
    while (p.est == E_POUSO && n++ < 100) pet_tick(&p, 1040, AREA, rnd_seq);
    CHECK(p.est == E_PARADO);
}

/* queda roda a 30 fps: ~900 px precisam caber em menos de 1 s */
static void test_queda_rapida(void) {
    Pet p = novo(500, 76);
    pet_pegar(&p);
    pet_soltar(&p, AREA, 0, 0);
    int n = 0;
    while (p.est == E_CAINDO && n < 1000) { pet_tick(&p, 1040, AREA, rnd_seq); n++; }
    CHECK(n <= 30);
}

static void test_arremesso_lateral(void) {
    Pet p = novo(500, 300);
    pet_pegar(&p);
    pet_soltar(&p, AREA, 25, 0);
    pet_tick(&p, 1040, AREA, rnd_seq);
    CHECK(p.x > 500);
    int n = 0;
    while (p.est == E_CAINDO && n++ < 500) pet_tick(&p, 1040, AREA, rnd_seq);
    CHECK(p.est == E_POUSO);
    CHECK(p.x > 600);
    CHECK(p.vx == 0);
}

static void test_arremesso_pra_cima(void) {
    Pet p = novo(500, 600);
    pet_pegar(&p);
    pet_soltar(&p, AREA, 0, -30);
    pet_tick(&p, 1040, AREA, rnd_seq);
    CHECK(p.y < 600);
    CHECK(p.est == E_CAINDO);
    /* subindo não pousa num topo de janela que ele atravessa */
    pet_tick(&p, (int)p.y + p.h - 5, AREA, rnd_seq);
    CHECK(p.est == E_CAINDO);
}

static void test_arremesso_quica_na_parede(void) {
    Pet p = novo(AREA.r - 100, 300);
    pet_pegar(&p);
    pet_soltar(&p, AREA, 40, 0);
    int quicou = 0;
    for (int i = 0; i < 500 && p.est == E_CAINDO; i++) {
        pet_tick(&p, 1040, AREA, rnd_seq);
        CHECK(p.x >= AREA.l && p.x + p.w <= AREA.r);
        if (p.vx < 0) quicou = 1;
    }
    CHECK(quicou);
}

static void test_arremesso_teto(void) {
    Pet p = novo(500, 30);
    pet_pegar(&p);
    pet_soltar(&p, AREA, 0, -60);
    for (int i = 0; i < 500 && p.est == E_CAINDO; i++) {
        pet_tick(&p, 1040, AREA, rnd_seq);
        CHECK(p.y >= AREA.t);
    }
}

static void test_soltar_fora(void) {
    Pet p = novo(3000, 2000);
    pet_pegar(&p);
    pet_soltar(&p, AREA, 0, 0);
    CHECK(p.x >= AREA.l && p.x + p.w <= AREA.r);
    CHECK(p.y >= AREA.t && p.y + p.h <= AREA.b);
    p = novo(-500, -300);
    pet_pegar(&p);
    pet_soltar(&p, AREA, 0, 0);
    CHECK(p.x >= AREA.l && p.y >= AREA.t);
}

static void test_cai_se_chao_some(void) {
    Pet p = novo(500, 500 - 64);
    pet_tick(&p, 500, AREA, rnd_seq);
    CHECK(p.est == E_PARADO);
    pet_tick(&p, 1040, AREA, rnd_seq);
    CHECK(p.est == E_CAINDO);
}

static void test_andar_borda(void) {
    Pet p = novo(AREA.r - 81, 1040 - 64);
    rnd_fixo(0);
    pet_decidir(&p, rnd_seq);
    CHECK(p.est == E_ANDANDO);
    p.dir = 1;
    int inverteu = 0;
    for (int i = 0; i < 200 && p.est == E_ANDANDO; i++) {
        pet_tick(&p, 1040, AREA, rnd_seq);
        CHECK(p.x >= AREA.l && p.x + p.w <= AREA.r);
        if (p.dir < 0) inverteu = 1;
    }
    CHECK(inverteu);
}

static void test_timer(void) {
    Pet p = novo(500, 976);
    CHECK(pet_precisa_timer(&p) == 0);
    pet_dormir(&p);
    CHECK(p.est == E_DORMINDO);
    CHECK(pet_precisa_timer(&p) == 0);
    pet_acordar(&p);
    CHECK(p.est == E_PARADO);
    pet_pegar(&p);
    CHECK(pet_precisa_timer(&p) == 1);
}

static void test_clique(void) {
    Pet p = novo(500, 976);
    rnd_fixo(0);
    pet_clique(&p, rnd_seq);
    CHECK(p.est == E_PENSANDO || p.est == E_PULO || p.est == E_ACENO);
    CHECK(pet_precisa_timer(&p) == 1);
    int n = 0;
    while (p.est != E_PARADO && n++ < 1000) pet_tick(&p, 1040, AREA, rnd_seq);
    CHECK(p.est == E_PARADO);
    /* todas as três aparecem */
    int visto[16] = { 0 };
    for (unsigned v = 0; v < 30; v++) {
        p = novo(500, 976); rnd_fixo(v);
        pet_clique(&p, rnd_seq);
        visto[p.est] = 1;
    }
    CHECK(visto[E_PENSANDO] && visto[E_PULO] && visto[E_ACENO]);
    /* clique acorda */
    p = novo(500, 976);
    pet_dormir(&p);
    pet_clique(&p, rnd_seq);
    CHECK(p.est != E_DORMINDO);
}

static void test_trabalhando(void) {
    Pet p = novo(500, 976);
    pet_set_trabalhando(&p, 1);
    CHECK(p.est == E_TRABALHANDO);
    CHECK(pet_precisa_timer(&p) == 1);
    float x0 = p.x;
    for (int i = 0; i < 50; i++) pet_tick(&p, 1040, AREA, rnd_seq);
    CHECK(p.x == x0 && p.est == E_TRABALHANDO);
    rnd_fixo(0);
    pet_decidir(&p, rnd_seq);
    CHECK(p.est == E_TRABALHANDO);
    pet_set_trabalhando(&p, 0);
    CHECK(p.est == E_PARADO);

    /* andando também para */
    rnd_fixo(0);
    pet_decidir(&p, rnd_seq);
    CHECK(p.est == E_ANDANDO);
    pet_set_trabalhando(&p, 1);
    CHECK(p.est == E_TRABALHANDO);

    /* pego/caindo não é interrompido; ao pousar volta a trabalhar */
    pet_pegar(&p);
    pet_set_trabalhando(&p, 1);
    CHECK(p.est == E_PEGO);
    p.y = 100;
    pet_soltar(&p, AREA, 0, 0);
    int n = 0;
    while (p.est != E_TRABALHANDO && n++ < 500) pet_tick(&p, 1040, AREA, rnd_seq);
    CHECK(p.est == E_TRABALHANDO);
    CHECK((int)p.y + p.h == 1040);

    /* clique no meio do trabalho: anima e volta a trabalhar */
    pet_clique(&p, rnd_seq);
    CHECK(p.est != E_TRABALHANDO);
    n = 0;
    while (p.est != E_TRABALHANDO && n++ < 1000) pet_tick(&p, 1040, AREA, rnd_seq);
    CHECK(p.est == E_TRABALHANDO);

    /* dormindo + sinal: acorda para trabalhar */
    pet_set_trabalhando(&p, 0);
    pet_dormir(&p);
    pet_set_trabalhando(&p, 1);
    CHECK(p.est == E_TRABALHANDO);
}

int main(void) {
    test_superficie();
    test_queda();
    test_queda_rapida();
    test_arremesso_lateral();
    test_arremesso_pra_cima();
    test_arremesso_quica_na_parede();
    test_arremesso_teto();
    test_soltar_fora();
    test_cai_se_chao_some();
    test_andar_borda();
    test_timer();
    test_clique();
    test_trabalhando();
    printf("%d/%d checks ok\n", total - falhas, total);
    return falhas ? 1 : 0;
}

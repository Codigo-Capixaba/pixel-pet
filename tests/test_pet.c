#include <stdio.h>
#include <string.h>
#include "../src/pet.h"
#include "../src/sprites.h"
#include "../src/bichos.h"

static int falhas, total;
#define CHECK(cond) do { total++; if (!(cond)) { falhas++; \
    printf("FALHOU %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

static unsigned seq[16], seq_i;
static unsigned rnd_seq(void) { return seq[seq_i++ % 16]; }
static void rnd_fixo(unsigned v) { for (int i = 0; i < 16; i++) seq[i] = v; seq_i = 0; }
/* a, b nos dois primeiros sorteios e resto no restante */
static void rnd_vals(unsigned a, unsigned b, unsigned resto) { rnd_fixo(resto); seq[0] = a; seq[1] = b; }

static const Telas UMA = { { { 0, 0, 1920, 1040 } }, 1 };
#define AREA (UMA.r[0])

static Pet novo(float x, float y) { Pet p; pet_init(&p, 80, 64, x, y); return p; }

static void test_superficie(void) {
    Ret j[3] = { { 100, 500, 900, 800 }, { 0, 0, 1920, 1040 }, { 1000, 300, 1500, 700 } };
    /* sem janela embaixo: chão */
    CHECK(superficie_abaixo(50, 200, NULL, 0, &UMA) == 1040);
    /* topo de janela abaixo dos pés */
    CHECK(superficie_abaixo(400, 200, j, 1, &UMA) == 500);
    /* janela que não cobre x_centro é ignorada */
    CHECK(superficie_abaixo(950, 200, j, 1, &UMA) == 1040);
    /* maximizada (topo <= area.t) é ignorada */
    CHECK(superficie_abaixo(1200, 200, j + 1, 1, &UMA) == 1040);
    /* escolhe o topo mais alto entre as que estão abaixo */
    Ret k[2] = { { 0, 700, 800, 900 }, { 0, 400, 800, 600 } };
    CHECK(superficie_abaixo(300, 100, k, 2, &UMA) == 400);
    /* janela cujo topo está acima dos pés não serve */
    CHECK(superficie_abaixo(300, 450, k, 2, &UMA) == 700);
    /* em pé exatamente no topo conta como em cima */
    CHECK(superficie_abaixo(300, 400, k, 2, &UMA) == 400);
    /* topo coberto por janela acima na ordem z não serve */
    Ret z[2] = { { 0, 300, 600, 800 }, { 0, 500, 800, 900 } };
    CHECK(superficie_abaixo(300, 100, z, 2, &UMA) == 300);
    CHECK(superficie_abaixo(300, 350, z, 2, &UMA) == 1040);
    CHECK(superficie_abaixo(700, 350, z, 2, &UMA) == 500);
}

static void test_queda(void) {
    Pet p = novo(500, 100);
    pet_pegar(&p);
    CHECK(p.est == E_PEGO);
    pet_soltar(&p, &UMA, 0, 0);
    CHECK(p.est == E_CAINDO);
    float y0 = p.y;
    pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.y > y0);
    int n = 0;
    while (p.est == E_CAINDO && n++ < 500) {
        CHECK(p.vy <= VY_MAX);
        pet_tick(&p, 1040, &UMA, rnd_seq);
    }
    CHECK(p.est == E_POUSO);
    CHECK((int)p.y + p.h == 1040);
    n = 0;
    while (p.est == E_POUSO && n++ < 100) pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO);
}

/* queda roda a 30 fps: ~900 px precisam caber em menos de 1 s */
static void test_queda_rapida(void) {
    Pet p = novo(500, 76);
    pet_pegar(&p);
    pet_soltar(&p, &UMA, 0, 0);
    int n = 0;
    while (p.est == E_CAINDO && n < 1000) { pet_tick(&p, 1040, &UMA, rnd_seq); n++; }
    CHECK(n <= 30);
}

static void test_arremesso_lateral(void) {
    Pet p = novo(500, 300);
    pet_pegar(&p);
    pet_soltar(&p, &UMA, 25, 0);
    pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.x > 500);
    int n = 0;
    while (p.est == E_CAINDO && n++ < 500) pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.est == E_POUSO);
    CHECK(p.x > 600);
    CHECK(p.vx == 0);
}

static void test_arremesso_pra_cima(void) {
    Pet p = novo(500, 600);
    pet_pegar(&p);
    pet_soltar(&p, &UMA, 0, -30);
    pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.y < 600);
    CHECK(p.est == E_CAINDO);
    /* subindo não pousa num topo de janela que ele atravessa */
    pet_tick(&p, (int)p.y + p.h - 5, &UMA, rnd_seq);
    CHECK(p.est == E_CAINDO);
}

static void test_arremesso_quica_na_parede(void) {
    Pet p = novo(AREA.r - 100, 300);
    pet_pegar(&p);
    pet_soltar(&p, &UMA, 40, 0);
    int quicou = 0;
    for (int i = 0; i < 500 && p.est == E_CAINDO; i++) {
        pet_tick(&p, 1040, &UMA, rnd_seq);
        CHECK(p.x >= AREA.l && p.x + p.w <= AREA.r);
        if (p.vx < 0) quicou = 1;
    }
    CHECK(quicou);
}

static void test_arremesso_teto(void) {
    Pet p = novo(500, 30);
    pet_pegar(&p);
    pet_soltar(&p, &UMA, 0, -60);
    for (int i = 0; i < 500 && p.est == E_CAINDO; i++) {
        pet_tick(&p, 1040, &UMA, rnd_seq);
        CHECK(p.y >= AREA.t);
    }
}

static void test_soltar_fora(void) {
    Pet p = novo(3000, 2000);
    pet_pegar(&p);
    pet_soltar(&p, &UMA, 0, 0);
    CHECK(p.x >= AREA.l && p.x + p.w <= AREA.r);
    CHECK(p.y >= AREA.t && p.y + p.h <= AREA.b);
    p = novo(-500, -300);
    pet_pegar(&p);
    pet_soltar(&p, &UMA, 0, 0);
    CHECK(p.x >= AREA.l && p.y >= AREA.t);
}

static void test_cai_se_chao_some(void) {
    Pet p = novo(500, 500 - 64);
    pet_tick(&p, 500, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO);
    pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.est == E_CAINDO);
}

static void test_andar_borda(void) {
    Pet p = novo(AREA.r - 81, 1040 - 64);
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_ANDANDO);
    p.dir = 1;
    rnd_fixo(99); /* sorteio de não escalar */
    int inverteu = 0;
    for (int i = 0; i < 200 && p.est == E_ANDANDO; i++) {
        pet_tick(&p, 1040, &UMA, rnd_seq);
        CHECK(p.x >= AREA.l && p.x + p.w <= AREA.r);
        if (p.dir < 0) inverteu = 1;
    }
    CHECK(inverteu);
}

/* ---------- várias telas ----------
   A: principal com barra embaixo; B: à direita, mais alta e sem barra; C: em cima de A. */
static const Telas AB = { { { 0, 0, 1920, 1040 }, { 1920, -200, 3200, 824 } }, 2 };
static const Telas AC = { { { 0, 0, 1920, 1040 }, { 0, -1080, 1920, 0 } }, 2 };

static int passo(Pet *p, const Telas *t) {
    pet_tick(p, superficie_abaixo((int)p->x + p->w / 2, (int)p->y + p->h, NULL, 0, t), t, rnd_seq);
    return p->est;
}

static int dentro_de_alguma(const Telas *t, int x, int y) { return tela_em(t, x, y) >= 0; }

static void test_superficie_varias_telas(void) {
    CHECK(superficie_abaixo(500, 100, NULL, 0, &AB) == 1040);
    CHECK(superficie_abaixo(2500, 100, NULL, 0, &AB) == 824);
    /* base de C não é chão: A continua logo abaixo */
    CHECK(superficie_abaixo(500, -800, NULL, 0, &AC) == 1040);
    /* maximizada em B é ignorada; janela comum em B vale */
    Ret maxB = { 1920, -200, 3200, 824 }, comumB = { 2000, -100, 2800, 600 };
    CHECK(superficie_abaixo(2500, -150, &maxB, 1, &AB) == 824);
    CHECK(superficie_abaixo(2500, -150, &comumB, 1, &AB) == -100);
}

static void test_andar_ate_tela_mais_alta_vira_parede(void) {
    Pet p = novo(1920 - 90, 1040 - 64);
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    p.dir = 1;
    p.duracao = 1000;
    rnd_fixo(99);
    int inverteu = 0;
    for (int i = 0; i < 100; i++) {
        passo(&p, &AB);
        CHECK(p.x + p.w <= 1920);
        if (p.dir < 0) inverteu = 1;
    }
    CHECK(inverteu);
}

static void test_andar_pra_tela_mais_baixa_cai(void) {
    Pet p = novo(1925, 824 - 64);
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    p.dir = -1;
    p.duracao = 1000;
    int caiu = 0;
    for (int i = 0; i < 300 && !caiu; i++) caiu = passo(&p, &AB) == E_CAINDO;
    CHECK(caiu);
    for (int i = 0; i < 300 && p.est == E_CAINDO; i++) passo(&p, &AB);
    CHECK((int)p.y + p.h == 1040);
}

static void test_cai_da_tela_de_cima(void) {
    Pet p = novo(500, -700);
    pet_pegar(&p);
    pet_soltar(&p, &AC, 0, 0);
    CHECK(p.y < 0);
    for (int i = 0; i < 300 && p.est == E_CAINDO; i++) passo(&p, &AC);
    CHECK((int)p.y + p.h == 1040);
}

static void test_arremesso_pra_outra_tela(void) {
    Pet p = novo(1700, 300);
    pet_pegar(&p);
    pet_soltar(&p, &AB, 40, 0);
    for (int i = 0; i < 300 && p.est == E_CAINDO; i++) passo(&p, &AB);
    CHECK(p.x > 1920);
    CHECK((int)p.y + p.h == 824);
}

static void test_arremesso_nao_entra_no_vao(void) {
    /* x > 1920 e y > 824 não é tela nenhuma */
    Pet p = novo(1700, 900);
    pet_pegar(&p);
    pet_soltar(&p, &AB, 30, 0);
    for (int i = 0; i < 300 && p.est == E_CAINDO; i++) {
        passo(&p, &AB);
        CHECK(dentro_de_alguma(&AB, (int)p.x, (int)p.y + p.h / 2));
        CHECK(dentro_de_alguma(&AB, (int)p.x + p.w - 1, (int)p.y + p.h / 2));
    }
    CHECK(p.x + p.w <= 1920);
}

static void test_soltar_no_vao_puxa_pra_tela(void) {
    Pet p = novo(2500, 950);
    pet_pegar(&p);
    pet_soltar(&p, &AB, 0, 0);
    int k = tela_em(&AB, (int)p.x, (int)p.y);
    CHECK(k >= 0);
    CHECK(k == tela_em(&AB, (int)p.x + p.w - 1, (int)p.y + p.h - 1));
    /* atravessando a divisa entre telas não mexe */
    p = novo(1900, 300);
    pet_pegar(&p);
    pet_soltar(&p, &AB, 0, 0);
    CHECK(p.x == 1900 && p.y == 300);
}

/* ---------- escalar parede ---------- */

static Pet andando_ate_a_parede(void) {
    Pet p = novo(AREA.r - 90, 1040 - 64);
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    p.dir = 1;
    p.duracao = 1000;
    for (int i = 0; i < 50 && p.est == E_ANDANDO; i++) passo(&p, &UMA);
    return p;
}

static void test_escala_parede(void) {
    Pet p = andando_ate_a_parede();
    CHECK(p.est == E_ESCALANDO);
    CHECK(pet_precisa_timer(&p) == 1);
    float x0 = p.x, y0 = p.y;
    for (int i = 0; i < 10; i++) passo(&p, &UMA);
    CHECK(p.est == E_ESCALANDO);
    CHECK(p.y < y0);
    CHECK(p.x == x0);
}

static void test_escalar_para_no_topo(void) {
    Pet p = andando_ate_a_parede();
    p.duracao = 100000;
    for (int i = 0; i < 2000; i++) {
        passo(&p, &UMA);
        CHECK(p.y >= AREA.t);
    }
    CHECK(p.est == E_ESCALANDO);
    CHECK((int)p.y == AREA.t);
}

static void test_escalar_cansa_e_cai_pra_longe(void) {
    Pet p = andando_ate_a_parede();
    int n = 0;
    while (p.est == E_ESCALANDO && n++ < 5000) passo(&p, &UMA);
    CHECK(p.est == E_CAINDO);
    CHECK(p.vx < 0); /* parede à direita: empurra pra esquerda */
    for (int i = 0; i < 300 && p.est == E_CAINDO; i++) passo(&p, &UMA);
    CHECK((int)p.y + p.h == 1040);
}

static void test_clique_escalando_solta(void) {
    Pet p = andando_ate_a_parede();
    pet_clique(&p, rnd_seq);
    CHECK(p.est == E_CAINDO);
}

static void test_nao_dorme_na_parede(void) {
    Pet p = andando_ate_a_parede();
    pet_dormir(&p);
    CHECK(p.est == E_ESCALANDO);
}

/* ---------- música ---------- */

static void test_detector_ignora_som_curto(void) {
    DetectorMusica d = { 0 };
    CHECK(detector_musica(&d, 0.5f) == 0);
    CHECK(detector_musica(&d, 0.0f) == 0); /* plim de notificação */
    CHECK(detector_musica(&d, 0.5f) == 0);
    CHECK(detector_musica(&d, 0.5f) == 0);
    CHECK(detector_musica(&d, 0.5f) == 1); /* 3 leituras seguidas com som */
}

static void test_detector_aguenta_pausa_curta(void) {
    DetectorMusica d = { 0 };
    for (int i = 0; i < 3; i++) detector_musica(&d, 0.3f);
    for (int i = 0; i < 4; i++) CHECK(detector_musica(&d, 0.0f) == 1); /* troca de faixa */
    CHECK(detector_musica(&d, 0.3f) == 1);
    for (int i = 0; i < 4; i++) detector_musica(&d, 0.0f);
    CHECK(detector_musica(&d, 0.0f) == 0); /* 5 de silêncio */
}

static void test_detector_limiar(void) {
    DetectorMusica d = { 0 };
    for (int i = 0; i < 10; i++) CHECK(detector_musica(&d, 0.005f) == 0); /* chiado não é música */
}

static void test_musica_comeca_com_dancinha_e_passa(void) {
    Pet p = novo(500, 976);
    pet_set_musica(&p, 1);
    CHECK(p.est == E_OUVINDO);
    CHECK(pet_precisa_timer(&p) == 1);
    float x0 = p.x;
    int n = 0;
    while (p.est == E_OUVINDO && n++ < 1000) pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO); /* a dancinha acaba: música não prende ele */
    CHECK(p.x == x0);
    CHECK(pet_com_fone(&p) == 1);
}

static void test_com_musica_continua_andando_e_escalando(void) {
    Pet p = novo(AREA.r - 90, 1040 - 64);
    pet_set_musica(&p, 1);
    p.est = E_PARADO;
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_ANDANDO);
    p.dir = 1;
    p.duracao = 1000;
    for (int i = 0; i < 50 && p.est == E_ANDANDO; i++) passo(&p, &UMA);
    CHECK(p.est == E_ESCALANDO);
    CHECK(pet_com_fone(&p) == 1);
}

static void test_com_musica_as_vezes_dança(void) {
    Pet p = novo(500, 976);
    rnd_fixo(9);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO); /* sem música: fica parado */
    pet_set_musica(&p, 1);
    p.est = E_PARADO;
    rnd_vals(0, 2, 0); /* ativo; peso de dançar (andar 2, dançar 1) */
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_OUVINDO);
    /* dançando não decide outra coisa por cima */
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_OUVINDO);
}

/* de fone as notinhas estão sempre subindo: o timer não pode parar */
static void test_com_musica_timer_nao_para(void) {
    Pet p = novo(500, 976);
    pet_set_musica(&p, 1);
    p.est = E_PARADO;
    CHECK(pet_precisa_timer(&p) == 1);
    p.est = E_SENTADO;
    CHECK(pet_precisa_timer(&p) == 1);
    p.est = E_DORMINDO;
    CHECK(pet_precisa_timer(&p) == 1);
    pet_set_musica(&p, 0);
    CHECK(pet_precisa_timer(&p) == 0);
}

static void test_musica_para_no_meio_da_dancinha(void) {
    Pet p = novo(500, 976);
    pet_set_musica(&p, 1);
    pet_set_musica(&p, 0);
    CHECK(p.est == E_PARADO);
    CHECK(pet_com_fone(&p) == 0);
}

static void test_trabalho_tem_prioridade_sobre_musica(void) {
    Pet p = novo(500, 976);
    pet_set_musica(&p, 1);
    pet_set_trabalhando(&p, 1);
    CHECK(p.est == E_TRABALHANDO);
    pet_set_musica(&p, 1);
    CHECK(p.est == E_TRABALHANDO);
    pet_set_trabalhando(&p, 0);
    CHECK(p.est == E_PARADO);
    CHECK(pet_com_fone(&p) == 1);
}

static void test_fone_em_tudo_com_musica(void) {
    Pet p = novo(500, 976);
    CHECK(pet_com_fone(&p) == 0);
    pet_set_musica(&p, 1);
    CHECK(pet_com_fone(&p) == 1);
    pet_set_trabalhando(&p, 1);
    CHECK(pet_com_fone(&p) == 1);
    pet_set_trabalhando(&p, 0);
    rnd_fixo(0);
    pet_clique(&p, rnd_seq);
    CHECK(pet_com_fone(&p) == 1); /* animação de clique também */
    pet_pegar(&p);
    CHECK(pet_com_fone(&p) == 1);
    pet_dormir(&p);
    pet_set_musica(&p, 0);
    CHECK(pet_com_fone(&p) == 0);
}

static void test_musica_nao_prende_depois_de_clique_e_queda(void) {
    Pet p = novo(500, 976);
    pet_set_musica(&p, 1);
    rnd_fixo(0);
    pet_clique(&p, rnd_seq);
    int n = 0;
    while (p.est != E_PARADO && n++ < 1000) pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO);
    pet_pegar(&p);
    p.y = 100;
    pet_soltar(&p, &UMA, 0, 0);
    n = 0;
    while (p.est != E_PARADO && n++ < 500) pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO);
}

/* ---------- bola ---------- */

static Bola nova_bola(float x, float y) { Bola b; bola_init(&b, 32, x, y); return b; }

static int passo_bola(Bola *b, const Telas *t) {
    bola_tick(b, superficie_abaixo((int)b->x + b->d / 2, (int)b->y + b->d, NULL, 0, t), t);
    return b->est;
}

static void test_bola_cai_quica_e_para(void) {
    Bola b = nova_bola(500, 100);
    bola_soltar(&b, &UMA, 0, 0);
    CHECK(b.est == BOLA_MOVENDO);
    CHECK(bola_precisa_timer(&b) == 1);
    int quicou = 0, n = 0;
    while (b.est == BOLA_MOVENDO && n++ < 2000) {
        passo_bola(&b, &UMA);
        if (b.vy < 0) quicou = 1;
    }
    CHECK(quicou);
    CHECK(b.est == BOLA_PARADA);
    CHECK((int)b.y + b.d == 1040);
    CHECK(bola_precisa_timer(&b) == 0);
}

static void test_bola_rola_e_para_por_atrito(void) {
    Bola b = nova_bola(300, 1040 - 32);
    bola_soltar(&b, &UMA, 20, 0);
    int n = 0;
    while (b.est == BOLA_MOVENDO && n++ < 2000) passo_bola(&b, &UMA);
    CHECK(b.est == BOLA_PARADA);
    CHECK(b.x > 350);
    CHECK(b.vx == 0);
}

static void test_bola_quica_na_parede(void) {
    Bola b = nova_bola(AREA.r - 60, 500);
    bola_soltar(&b, &UMA, 40, 0);
    int voltou = 0;
    for (int i = 0; i < 2000 && b.est == BOLA_MOVENDO; i++) {
        passo_bola(&b, &UMA);
        CHECK(b.x >= AREA.l && b.x + b.d <= AREA.r);
        if (b.vx < 0) voltou = 1;
    }
    CHECK(voltou);
}

static void test_bola_cai_se_chao_some(void) {
    Bola b = nova_bola(500, 500 - 32);
    bola_soltar(&b, &UMA, 0, 0);
    for (int i = 0; i < 50; i++) bola_tick(&b, 500, &UMA);
    CHECK(b.est == BOLA_PARADA);
    bola_tick(&b, 1040, &UMA);
    CHECK(b.est == BOLA_MOVENDO);
}

static void test_bola_pega_nao_se_mexe(void) {
    Bola b = nova_bola(500, 300);
    bola_pegar(&b);
    CHECK(b.est == BOLA_PEGA);
    bola_tick(&b, 1040, &UMA);
    CHECK(b.y == 300);
    bola_soltar(&b, &UMA, 0, 0);
    CHECK(b.est == BOLA_MOVENDO);
}

/* um tick do mundo como o main faz: pet, bola e a perseguição */
static void mundo(Pet *p, Bola *b, const Telas *t) {
    passo(p, t);
    passo_bola(b, t);
    pet_com_bola(p, b, t, rnd_seq);
}

static void test_com_bola_decide_correr_atras(void) {
    Pet p = novo(300, 976);
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_ANDANDO); /* sem bola: comportamento de sempre */
    p = novo(300, 976);
    p.bola = 1;
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_CORRENDO);
    CHECK(pet_precisa_timer(&p) == 1);
}

static void test_corre_ate_a_bola_e_chuta(void) {
    Pet p = novo(300, 976);
    Bola b = nova_bola(900, 1040 - 32);
    p.bola = 1;
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    float x0 = p.x;
    int chutou = 0;
    for (int i = 0; i < 500 && !chutou; i++) {
        mundo(&p, &b, &UMA);
        chutou = p.est == E_CHUTANDO;
    }
    CHECK(chutou);
    CHECK(p.x > x0);
    CHECK(p.dir == 1);
    CHECK(b.est == BOLA_MOVENDO);
    CHECK(b.vx > 0 && b.vy < 0); /* pra frente e pra cima */
}

static void test_cansa_depois_de_alguns_chutes(void) {
    Pet p = novo(300, 976);
    Bola b = nova_bola(700, 1040 - 32);
    p.bola = 1;
    rnd_fixo(0); /* limite = 3 chutes */
    pet_decidir(&p, &UMA, rnd_seq);
    int chutes = 0, antes = p.est;
    for (int i = 0; i < 20000 && p.est != E_PARADO; i++) {
        mundo(&p, &b, &UMA);
        if (p.est == E_CHUTANDO && antes != E_CHUTANDO) chutes++;
        antes = p.est;
    }
    CHECK(p.est == E_PARADO);
    CHECK(chutes == 3);
}

static void test_desiste_se_bola_em_outro_nivel(void) {
    Pet p = novo(300, 976);
    Bola b = nova_bola(900, 500 - 32); /* parada em cima de uma janela */
    p.bola = 1;
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    pet_com_bola(&p, &b, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO);
}

static void test_bola_na_mao_ou_sumiu_para_de_correr(void) {
    Pet p = novo(300, 976);
    Bola b = nova_bola(900, 1040 - 32);
    p.bola = 1;
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    bola_pegar(&b);
    pet_com_bola(&p, &b, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO);
    bola_soltar(&b, &UMA, 0, 0);
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_CORRENDO);
    p.bola = 0; /* bola desligada no menu */
    pet_com_bola(&p, &b, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO);
}

static void test_mexer_na_bola_chama_pra_brincar(void) {
    Pet p = novo(300, 976);
    rnd_fixo(9);
    pet_chamar_pra_bola(&p, rnd_seq);
    CHECK(p.est == E_PARADO); /* bola desligada: nada */
    p.bola = 1;
    Estado de[] = { E_PARADO, E_ANDANDO, E_SENTADO, E_DORMINDO, E_OUVINDO, E_PENSANDO };
    for (int i = 0; i < (int)(sizeof de / sizeof de[0]); i++) {
        p.est = de[i];
        pet_chamar_pra_bola(&p, rnd_seq);
        CHECK(p.est == E_CORRENDO);
    }
    /* já brincando: recomeça a contagem de chutes */
    p.chutes = 5;
    pet_chamar_pra_bola(&p, rnd_seq);
    CHECK(p.est == E_CORRENDO && p.chutes == 0);
    Estado nao[] = { E_TRABALHANDO, E_PEGO, E_CAINDO, E_ESCALANDO };
    for (int i = 0; i < (int)(sizeof nao / sizeof nao[0]); i++) {
        p.est = nao[i];
        pet_chamar_pra_bola(&p, rnd_seq);
        CHECK(p.est == nao[i]);
    }
}

static void test_claude_interrompe_a_bola(void) {
    Pet p = novo(300, 976);
    p.bola = 1;
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    pet_set_trabalhando(&p, 1);
    CHECK(p.est == E_TRABALHANDO);
}

/* ---------- plataformas ---------- */

static int dentro(const Ret *r, const Ret *a) { return r->l >= a->l && r->r <= a->r && r->t >= a->t && r->b <= a->b; }

static void checar_escada(const Escada *e, float pes) {
    CHECK(e->n >= 3 && e->n <= MAX_PLAT);
    CHECK(e->atual == -1);
    CHECK(e->r[0].t < (int)pes);
    int lado_ant = 0;
    for (int i = 0; i < e->n; i++) {
        const Ret *r = &e->r[i];
        CHECK(dentro(r, &AREA));
        CHECK(r->r - r->l == 160 && r->b - r->t == 16);
        CHECK(e->viva[i]);
        if (i == 0) continue;
        int subida = e->r[i - 1].t - r->t;
        CHECK(subida >= 96 && subida <= 160);
        int dx = (r->l + r->r) / 2 - (e->r[i - 1].l + e->r[i - 1].r) / 2;
        int encostou = r->l == AREA.l || r->r == AREA.r || e->r[i - 1].l == AREA.l || e->r[i - 1].r == AREA.r;
        if (!encostou) {
            int adx = dx < 0 ? -dx : dx;
            CHECK(adx >= 80 && adx <= 240);
            int lado = dx < 0 ? -1 : 1;
            if (lado_ant) CHECK(lado == -lado_ant);
            lado_ant = lado;
        } else {
            lado_ant = 0;
        }
    }
    CHECK(e->r[e->n - 1].t >= 160);
}

static void test_escada_gerar_dentro_da_tela(void) {
    unsigned vals[] = { 0, 7, 1, 64 };
    for (int k = 0; k < 4; k++) {
        Pet p = novo(900, 976);
        rnd_fixo(vals[k]);
        int n = escada_gerar(&p.escada, &p, &UMA, rnd_seq);
        CHECK(n == p.escada.n);
        checar_escada(&p.escada, 1040);
    }
}

static void test_escada_perto_da_borda_inverte(void) {
    float xs[] = { 0, (float)(AREA.r - 80) };
    for (int k = 0; k < 2; k++) {
        Pet p = novo(xs[k], 976);
        rnd_fixo(3);
        escada_gerar(&p.escada, &p, &UMA, rnd_seq);
        CHECK(p.escada.n >= 3);
        for (int i = 0; i < p.escada.n; i++) CHECK(dentro(&p.escada.r[i], &AREA));
    }
}

static void test_escada_nao_cabe(void) {
    Pet p = novo(900, 300 - 64);
    rnd_fixo(0);
    CHECK(escada_gerar(&p.escada, &p, &UMA, rnd_seq) == 0);
    CHECK(p.escada.n == 0);
}

static void test_superficie_com_plataformas(void) {
    Pet p = novo(900, 976);
    rnd_fixo(0);
    escada_gerar(&p.escada, &p, &UMA, rnd_seq);
    p.escada.revelada = p.escada.n - 1;
    p.escada.viva[1] = 0;
    Ret vivas[MAX_PLAT];
    int k = escada_vivas(&p.escada, vivas);
    CHECK(k == p.escada.n - 1);
    CHECK(vivas[0].t == p.escada.r[0].t && vivas[1].t == p.escada.r[2].t);
    const Ret *r0 = &p.escada.r[0];
    CHECK(superficie_abaixo((r0->l + r0->r) / 2, 1040 - 200, vivas, k, &UMA) == r0->t);
}

static int pes(const Pet *p) { return (int)p->y + p->h; }
static int centro(const Pet *p) { return (int)p->x + p->w / 2; }

/* um tick com o chão vindo das plataformas vivas, como o main faz */
static void tick_escada(Pet *p) {
    Ret v[MAX_PLAT];
    int k = escada_vivas(&p->escada, v);
    pet_tick(p, superficie_abaixo(centro(p), pes(p), v, k, &UMA), &UMA, rnd_seq);
}

static int nenhuma_viva(const Pet *p) {
    for (int i = 0; i < p->escada.n; i++) if (p->escada.viva[i]) return 0;
    return 1;
}

static void test_salto_acerta_a_plataforma(void) {
    int subidas[] = { 96, 160 }, deslocs[] = { -240, 80, 240 };
    for (int a = 0; a < 2; a++)
        for (int b = 0; b < 3; b++) {
            Pet p = novo(900, 976);
            int cx = centro(&p) + deslocs[b];
            Ret alvo = { cx - 80, 1040 - subidas[a], cx + 80, 1040 - subidas[a] + 16 };
            pet_saltar_para(&p, &alvo);
            CHECK(p.est == E_SALTO);
            int subiu = 0;
            for (int i = 0; i < 200 && p.est == E_SALTO; i++) {
                if (p.vy < 0) subiu = 1;
                pet_tick(&p, superficie_abaixo(centro(&p), pes(&p), &alvo, 1, &UMA), &UMA, rnd_seq);
            }
            CHECK(subiu);
            CHECK(p.est == E_POUSO);
            CHECK(pes(&p) == alvo.t);
            CHECK(centro(&p) >= alvo.l && centro(&p) < alvo.r);
        }
}

static void test_sorteio_80_20(void) {
    Pet p = novo(900, 976);
    rnd_fixo(8);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_SENTADO);
    p.est = E_PARADO;
    rnd_fixo(9);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO);
    for (unsigned v = 0; v <= 7; v++) {
        p = novo(900, 976);
        rnd_vals(v, 0, 0);
        pet_decidir(&p, &UMA, rnd_seq);
        CHECK(p.est != E_PARADO && p.est != E_SENTADO);
    }
}

static void test_sorteio_so_o_que_esta_disponivel(void) {
    for (unsigned v = 0; v <= 7; v++)
        for (unsigned w = 0; w < 4; w++) {
            Pet p = novo(900, 976);
            rnd_vals(v, w, 0);
            pet_decidir(&p, &UMA, rnd_seq);
            CHECK(p.est == E_ANDANDO);
        }
    Pet p = novo(900, 976);
    pet_set_musica(&p, 1);
    p.est = E_PARADO;
    rnd_vals(0, 2, 0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_OUVINDO);
}

/* pet no chão sorteando plataformas (andar 2, plataformas 1: o 2 cai nas plataformas) */
static Pet com_escada(void) {
    Pet p = novo(900, 976);
    p.plataformas = 1;
    rnd_vals(0, 2, 0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.escada.ativa && p.escada.n >= 3);
    return p;
}

static int visiveis(const Pet *p) {
    int n = 0;
    for (int i = 0; i < p->escada.n; i++) n += escada_visivel(&p->escada, i);
    return n;
}

/* só a próxima aparece, quando ele pousa; com a de duas atrás sumindo, no máximo 3 na tela */
static void test_tabuas_aparecem_aos_poucos(void) {
    Pet p = com_escada();
    CHECK(visiveis(&p) == 1 && escada_visivel(&p.escada, 0));
    for (int i = 0; i < 1000 && p.escada.atual < 0; i++) tick_escada(&p);
    CHECK(p.escada.atual == 0);
    CHECK(escada_visivel(&p.escada, 1) && !escada_visivel(&p.escada, 2));
    int maximo = 0;
    for (int i = 0; i < 3000 && p.escada.ativa; i++) {
        tick_escada(&p);
        if (visiveis(&p) > maximo) maximo = visiveis(&p);
        if (p.escada.ativa) CHECK(!escada_visivel(&p.escada, p.escada.atual + 2));
    }
    CHECK(maximo == 3);
}

static void test_escada_sobe_e_some_atras(void) {
    Pet p = com_escada();
    for (int i = 0; i < 1000 && p.escada.atual < 2; i++) tick_escada(&p);
    CHECK(p.escada.atual == 2);
    CHECK(p.escada.viva[0] == 0);
    CHECK(p.escada.viva[1] == 1 && p.escada.viva[2] == 1);
    CHECK(pes(&p) == p.escada.r[2].t);
}

static void test_escada_topo_espera_e_some(void) {
    Pet p = com_escada();
    int acenou = 0, sentou = 0, i;
    for (i = 0; i < 3000 && p.escada.ativa; i++) {
        tick_escada(&p);
        if (p.escada.atual == p.escada.n - 1 && p.est == E_ACENO) acenou = 1;
        if (p.escada.atual == p.escada.n - 1 && p.est == E_SENTADO) sentou = 1;
    }
    CHECK(acenou && sentou);
    CHECK(!p.escada.ativa && nenhuma_viva(&p));
    for (i = 0; i < 500 && p.est != E_PARADO; i++) tick_escada(&p);
    CHECK(p.est == E_PARADO && pes(&p) == 1040);
}

static void test_clique_no_alvo_em_voo(void) {
    Pet p = com_escada();
    for (int i = 0; i < 100 && p.est != E_SALTO; i++) tick_escada(&p);
    CHECK(p.est == E_SALTO);
    pet_plataforma_clicada(&p, p.escada.atual + 1);
    CHECK(!p.escada.ativa && nenhuma_viva(&p));
    for (int i = 0; i < 500 && p.est != E_PARADO; i++) tick_escada(&p);
    CHECK(p.est == E_PARADO && pes(&p) == 1040);
}

static void test_clique_na_plataforma_dele_derruba(void) {
    Pet p = com_escada();
    for (int i = 0; i < 1000 && p.escada.atual < 1; i++) tick_escada(&p);
    pet_plataforma_clicada(&p, p.escada.atual);
    CHECK(!p.escada.ativa && nenhuma_viva(&p));
    for (int i = 0; i < 500 && p.est != E_PARADO; i++) tick_escada(&p);
    CHECK(p.est == E_PARADO && pes(&p) == 1040);
}

static void test_escada_interrompida(void) {
    for (int caso = 0; caso < 4; caso++) {
        Pet p = com_escada();
        for (int i = 0; i < 1000 && p.escada.atual < 0; i++) tick_escada(&p);
        if (caso == 0) pet_pegar(&p);
        else if (caso == 1) pet_set_trabalhando(&p, 1);
        else if (caso == 2) pet_dormir(&p);
        else pet_soltar(&p, &UMA, 0, 0); /* tela ou tamanho mudou */
        CHECK(!p.escada.ativa && nenhuma_viva(&p));
    }
    Pet p = com_escada();
    for (int i = 0; i < 1000 && p.escada.atual < 0; i++) tick_escada(&p);
    pet_set_trabalhando(&p, 1);
    for (int i = 0; i < 500 && p.est != E_TRABALHANDO; i++) tick_escada(&p);
    CHECK(p.est == E_TRABALHANDO && pes(&p) == 1040);
}

/* review: no fim da espera ele já sai caindo, senão o main desliga o timer com ele sentado no ar */
static void test_escada_fim_ja_cai(void) {
    Pet p = com_escada();
    for (int i = 0; i < 3000 && p.escada.ativa; i++) tick_escada(&p);
    CHECK(!p.escada.ativa);
    CHECK(p.est == E_CAINDO);
    CHECK(pet_precisa_timer(&p) == 1);
}

/* review: dormir no meio da escada cai primeiro e dorme ao pousar, sem perder o sono */
static void test_dormir_na_escada_dorme_no_chao(void) {
    Pet p = com_escada();
    for (int i = 0; i < 1000 && p.escada.atual < 0; i++) tick_escada(&p);
    pet_dormir(&p);
    CHECK(!p.escada.ativa);
    CHECK((p.est == E_CAINDO || p.est == E_SALTO) && pet_precisa_timer(&p) == 1);
    for (int i = 0; i < 500 && (p.est == E_CAINDO || p.est == E_SALTO); i++) tick_escada(&p);
    CHECK(p.est == E_DORMINDO && pes(&p) == 1040);
    /* parado em cima da plataforma: sai caindo */
    p = com_escada();
    for (int i = 0; i < 1000 && p.escada.atual < 0; i++) tick_escada(&p);
    p.x = (float)((p.escada.r[0].l + p.escada.r[0].r) / 2 - p.w / 2);
    p.y = (float)(p.escada.r[0].t - p.h);
    p.vx = p.vy = 0;
    p.est = E_POUSO;
    p.escada.ativa = 1;
    pet_dormir(&p);
    CHECK(p.est == E_CAINDO && p.sono_pendente);
    for (int i = 0; i < 500 && p.est == E_CAINDO; i++) tick_escada(&p);
    CHECK(p.est == E_DORMINDO && pes(&p) == 1040);
    /* no chão, dormir continua imediato */
    Pet q = novo(900, 976);
    pet_dormir(&q);
    CHECK(q.est == E_DORMINDO);
}

static void test_escada_segura_o_timer(void) {
    Pet p = com_escada();
    p.est = E_SENTADO;
    CHECK(pet_precisa_timer(&p) == 1);
}

static void test_bola_nao_tira_da_escada(void) {
    Pet p = com_escada();
    p.bola = 1;
    Estado antes = p.est;
    pet_chamar_pra_bola(&p, rnd_seq);
    CHECK(p.est == antes && p.escada.ativa);
}

static void test_escalar_80(void) {
    unsigned vals[] = { 79, 80 };
    for (int k = 0; k < 2; k++) {
        Pet p = novo(AREA.r - 81, 1040 - 64);
        p.est = E_ANDANDO;
        p.duracao = 100;
        p.dir = 1;
        rnd_fixo(vals[k]);
        for (int i = 0; i < 10 && p.est == E_ANDANDO && p.dir == 1; i++) pet_tick(&p, 1040, &UMA, rnd_seq);
        CHECK(k == 0 ? p.est == E_ESCALANDO : (p.est == E_ANDANDO && p.dir == -1));
    }
}

/* ---------- ações desligadas no menu ---------- */

static void test_acoes_ligadas_por_padrao(void) {
    Pet p = novo(900, 976);
    CHECK(p.andar && p.escalar && p.dancar);
}

static void test_sem_andar_fica_parado(void) {
    for (unsigned v = 0; v <= 7; v++)
        for (unsigned w = 0; w < 4; w++) {
            Pet p = novo(900, 976);
            p.andar = 0;
            rnd_vals(v, w, 0);
            pet_decidir(&p, &UMA, rnd_seq);
            CHECK(p.est == E_PARADO);
        }
    /* sem andar, só plataformas ligada: sempre plataformas */
    Pet p = novo(900, 976);
    p.andar = 0;
    p.plataformas = 1;
    rnd_vals(0, 0, 0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.escada.ativa);
    /* plataformas sem espaço e andar desligado: fica parado */
    p = novo(900, 300 - 64);
    p.andar = 0;
    p.plataformas = 1;
    rnd_vals(0, 0, 0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO && !p.escada.ativa);
}

static void test_sem_escalar_vira_na_borda(void) {
    Pet p = novo(AREA.r - 81, 1040 - 64);
    p.escalar = 0;
    p.est = E_ANDANDO;
    p.duracao = 100;
    p.dir = 1;
    rnd_fixo(0);
    for (int i = 0; i < 10 && p.dir == 1; i++) pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.est != E_ESCALANDO && p.dir == -1);
}

static void test_sem_dancar(void) {
    Pet p = novo(900, 976);
    p.dancar = 0;
    pet_set_musica(&p, 1);
    CHECK(p.est != E_OUVINDO && pet_com_fone(&p));
    for (unsigned w = 0; w < 3; w++) {
        p.est = E_PARADO;
        rnd_vals(0, w, 0);
        pet_decidir(&p, &UMA, rnd_seq);
        CHECK(p.est == E_ANDANDO);
    }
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
    while (p.est != E_PARADO && n++ < 1000) pet_tick(&p, 1040, &UMA, rnd_seq);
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
    for (int i = 0; i < 50; i++) pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.x == x0 && p.est == E_TRABALHANDO);
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_TRABALHANDO);
    pet_set_trabalhando(&p, 0);
    CHECK(p.est == E_PARADO);

    /* andando também para */
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_ANDANDO);
    pet_set_trabalhando(&p, 1);
    CHECK(p.est == E_TRABALHANDO);

    /* pego/caindo não é interrompido; ao pousar volta a trabalhar */
    pet_pegar(&p);
    pet_set_trabalhando(&p, 1);
    CHECK(p.est == E_PEGO);
    p.y = 100;
    pet_soltar(&p, &UMA, 0, 0);
    int n = 0;
    while (p.est != E_TRABALHANDO && n++ < 500) pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.est == E_TRABALHANDO);
    CHECK((int)p.y + p.h == 1040);

    /* clique no meio do trabalho: anima e volta a trabalhar */
    pet_clique(&p, rnd_seq);
    CHECK(p.est != E_TRABALHANDO);
    n = 0;
    while (p.est != E_TRABALHANDO && n++ < 1000) pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.est == E_TRABALHANDO);

    /* dormindo + sinal: acorda para trabalhar */
    pet_set_trabalhando(&p, 0);
    pet_dormir(&p);
    pet_set_trabalhando(&p, 1);
    CHECK(p.est == E_TRABALHANDO);
}

static void test_plat_usuario(void) {
    Pet p = novo(500, 976);
    PlatUsuario u = { 0 };
    Ret v[MAX_PLAT_USUARIO];

    int i = plat_criar(&u, 960, 500, &p, &UMA);
    CHECK(u.viva[i]);
    CHECK(u.r[i].l == 880 && u.r[i].t == 500 && u.r[i].r == 1040 && u.r[i].b == 516);

    /* presa na tela, e o topo deixa espaço pro pet acima */
    i = plat_criar(&u, 5, 0, &p, &UMA);
    CHECK(u.r[i].l == 0 && u.r[i].t == 64);
    i = plat_criar(&u, 1915, 1040, &p, &UMA);
    CHECK(u.r[i].r == 1920 && u.r[i].b == 1040);

    /* a quinta ocupa o lugar da mais antiga */
    int primeira = 0;
    plat_criar(&u, 300, 300, &p, &UMA);
    CHECK(plat_vivas(&u, v) == 4);
    i = plat_criar(&u, 700, 700, &p, &UMA);
    CHECK(i == primeira && u.r[i].t == 700);
    CHECK(plat_vivas(&u, v) == 4);

    plat_remover(&u, i);
    CHECK(!u.viva[i]);
    CHECK(plat_vivas(&u, v) == 3);
}

static void test_plat_usuario_vira_chao(void) {
    Pet p = novo(500, 100);
    PlatUsuario u = { 0 };
    Ret v[MAX_PLAT_USUARIO];
    plat_criar(&u, 540, 500, &p, &UMA);
    int n = plat_vivas(&u, v);
    CHECK(superficie_abaixo(540, 164, v, n, &UMA) == 500);
}

static void test_plat_usuario_leva_o_pet(void) {
    Pet p = novo(500, 100);
    PlatUsuario u = { 0 };
    int i = plat_criar(&u, 540, 500, &p, &UMA);
    p.y = 500 - 64;
    p.est = E_ANDANDO;
    CHECK(pet_em_cima(&p, &u.r[i]));

    plat_mover(&u, i, 1000, 300, &UMA, &p);
    CHECK(u.r[i].l == 1000 && u.r[i].t == 300);
    CHECK((int)p.y + p.h == 300);
    CHECK((int)p.x == 500 + (1000 - 460));

    /* sem o pet em cima, só a tábua anda */
    p.x = 100;
    float y0 = p.y;
    plat_mover(&u, i, 1200, 400, &UMA, &p);
    CHECK((int)p.x == 100 && p.y == y0);

    /* destino fora da tela é preso */
    plat_mover(&u, i, -50, -50, &UMA, &p);
    CHECK(u.r[i].l == 0 && u.r[i].t == 64);

    /* elevador até a borda: tábua presa na tela, pet inteiro dentro dela e ainda em cima */
    plat_mover(&u, i, 1000, 500, &UMA, &p);
    p.x = 1110;
    p.y = 500 - 64;
    plat_mover(&u, i, 1900, 500, &UMA, &p);
    CHECK(u.r[i].l == 1760);
    CHECK(p.x + p.w <= 1920);
    CHECK(pet_em_cima(&p, &u.r[i]));

    /* centro fora da tábua ou no ar não conta */
    Ret r = { 0, 500, 160, 516 };
    Pet q = novo(400, 436);
    CHECK(!pet_em_cima(&q, &r));
    q.x = 40;
    CHECK(pet_em_cima(&q, &r));
    q.est = E_CAINDO;
    CHECK(!pet_em_cima(&q, &r));
}

static void test_cacos_quebrar(void) {
    Cacos k = { 0 };
    Ret tabua = { 800, 500, 960, 516 }; /* 40x4 do sprite com esc 4 */
    rnd_fixo(7);
    cacos_quebrar(&k, &tabua, 4, rnd_seq);
    CHECK(cacos_ativos(&k) == CACOS_POR_TABUA);
    int soma = 0, x_esperado = 800;
    for (int i = 0; i < MAX_CACOS; i++) {
        const Caco *c = &k.c[i];
        if (!c->viva) continue;
        CHECK((int)c->x == x_esperado); /* fatias lado a lado, da esquerda pra direita */
        CHECK(c->sx == x_esperado - 800);
        CHECK(c->w > 0 && c->w % 4 == 0);
        CHECK(c->h == 16 && (int)c->y == 500);
        CHECK(c->vy < 0);
        int meio = (int)c->x + c->w / 2;
        if (meio < 870) CHECK(c->vx < 0);
        if (meio > 890) CHECK(c->vx > 0);
        x_esperado += c->w;
        soma += c->w;
    }
    CHECK(soma == 160);
}

static void test_caco_cai_pousa_e_some(void) {
    Cacos k = { 0 };
    Ret tabua = { 800, 500, 960, 516 };
    rnd_fixo(7);
    cacos_quebrar(&k, &tabua, 4, rnd_seq);
    Caco *c = &k.c[0];
    int n = 0;
    while (!c->pousou && n++ < 300) caco_tick(c, 1040, &UMA);
    CHECK(c->pousou);
    CHECK((int)c->y + c->h == 1040);
    CHECK(caco_alpha(c) == 255);
    n = 0;
    while (c->viva && caco_alpha(c) == 255 && n++ < 300) caco_tick(c, 1040, &UMA);
    CHECK(c->viva && caco_alpha(c) < 255); /* começou o fade */
    n = 0;
    while (c->viva && n++ < 300) caco_tick(c, 1040, &UMA);
    CHECK(!c->viva);
    CHECK(n <= CACO_PARADO_TICKS + CACO_FADE_TICKS);
}

static void test_caco_chao_sumiu_e_parede(void) {
    Caco c = { .x = 500, .y = 484, .w = 32, .h = 16, .viva = 1 };
    caco_tick(&c, 500, &UMA);
    CHECK(c.pousou && (int)c.y == 484);
    caco_tick(&c, 1040, &UMA); /* janela de baixo sumiu */
    int n = 0;
    while ((int)c.y + c.h < 1040 && n++ < 300) caco_tick(&c, 1040, &UMA);
    CHECK((int)c.y + c.h == 1040);

    Caco d = { .x = 1880, .y = 300, .w = 32, .h = 16, .vx = 20, .viva = 1 };
    for (n = 0; n < 100; n++) {
        caco_tick(&d, 1040, &UMA);
        CHECK(d.x >= 0 && d.x + d.w <= 1920);
    }
}

static void test_cacos_pool_troca_os_mais_antigos(void) {
    Cacos k = { 0 };
    Ret a = { 0, 500, 160, 516 }, b = { 1000, 500, 1160, 516 };
    rnd_fixo(7);
    cacos_quebrar(&k, &a, 4, rnd_seq);
    for (int i = 0; i < MAX_CACOS / CACOS_POR_TABUA; i++) cacos_quebrar(&k, &b, 4, rnd_seq);
    CHECK(cacos_ativos(&k) == MAX_CACOS);
    int da_a = 0;
    for (int i = 0; i < MAX_CACOS; i++)
        if (k.c[i].viva && k.c[i].x < 500) da_a++;
    CHECK(da_a == 0);
}

static int tem_cor(const Bicho *b, char c) {
    for (int i = 0; i < b->ncores; i++) if (b->paleta[i].c == c) return 1;
    for (int i = 0; i < NQ(PALETA); i++) if (PALETA[i].c == c) return 1;
    return 0;
}

/* todo bicho tem todas as poses, com quadros 20x16 e letras com cor; o arremesso é opcional (quem
   não tem usa as poses de sempre), mas o Basquete desenha os seus N_ARQ quadros, com e sem fone */
#define BASQUETE 8
static void test_bichos(void) {
    CHECK(N_BICHOS == 9);
    CHECK(BICHOS[BASQUETE].pose[P_ARREMESSO].n == N_ARQ && BICHOS[BASQUETE].fone[P_ARREMESSO].n == N_ARQ);
    CHECK(BICHOS[0].pose[P_ARREMESSO].q == NULL && BICHOS[0].pose[P_ARREMESSO].n == 0);
    for (int b = 0; b < N_BICHOS; b++)
        for (int f = 0; f < 2; f++)
            for (int p = 0; p < N_POSES; p++) {
                const Pose *s = f ? &BICHOS[b].fone[p] : &BICHOS[b].pose[p];
                if (p == P_ARREMESSO && !s->q) { CHECK(b != BASQUETE && s->n == 0); continue; }
                CHECK(s->q && s->n >= 1);
                if (!s->q) continue;
                for (int i = 0; i < s->n; i++)
                    for (int y = 0; y < SPR_H; y++) {
                        const char *l = s->q[i][y];
                        CHECK(strlen(l) == SPR_W);
                        for (const char *c = l; *c; c++)
                            if (*c != '.' && !tem_cor(&BICHOS[b], *c)) {
                                CHECK(!"letra sem cor");
                                printf("  bicho %d pose %d quadro %d linha %d: '%c'\n", b, p, i, y, *c);
                            }
                    }
            }
}

/* ---------- arremesso na cesta enquanto você digita ---------- */

static unsigned lcg_s;
static unsigned rnd_lcg(void) { lcg_s = lcg_s * 1103515245u + 12345u; return lcg_s >> 16; }
static void tick(Pet *p) { pet_tick(p, 1040, &UMA, rnd_lcg); }
#define PX 4 /* novo(): corpo de 64 px de altura = 16 pixels do sprite de 4 px */

/* roda até a condição, com limite; devolve se chegou */
#define ATE(p, cond, max) do { for (int i_ = 0; i_ < (max) && !(cond); i_++) tick(p); } while (0)

static void test_digitacao_histerese(void) {
    DetectorDigitacao d = { 0 };
    CHECK(!detector_digitacao(&d, 1, 0));            /* 1 leitura: ainda não */
    CHECK(detector_digitacao(&d, 1, 0));             /* 2 seguidas, cursor parado: entra */
    for (int i = 0; i < DIGITA_DESLIGA - 1; i++)
        CHECK(detector_digitacao(&d, 0, 0));         /* pausa de até 3 leituras não sai (não pisca) */
    CHECK(detector_digitacao(&d, 1, 0));             /* voltou a digitar, zera a contagem */
    for (int i = 0; i < DIGITA_DESLIGA - 1; i++) CHECK(detector_digitacao(&d, 0, 0));
    CHECK(!detector_digitacao(&d, 0, 0));            /* 4 seguidas sem nada: sai */

    /* clique solto (uma leitura com entrada entre leituras paradas) nunca entra */
    d = (DetectorDigitacao){ 0 };
    for (int i = 0; i < 10; i++) CHECK(!detector_digitacao(&d, i % 2 == 0, 0));
    /* entrada com o mouse andando (arrastar, apontar) não é digitação */
    d = (DetectorDigitacao){ 0 };
    for (int i = 0; i < 10; i++) CHECK(!detector_digitacao(&d, 1, CURSOR_TREMIDA + 1));
    /* tremida da mão no mouse conta como parado */
    d = (DetectorDigitacao){ 0 };
    detector_digitacao(&d, 1, CURSOR_TREMIDA);
    CHECK(detector_digitacao(&d, 1, CURSOR_TREMIDA));
    /* mexer muito o mouse: sai na hora, e precisa de mais 2 leituras para voltar */
    CHECK(!detector_digitacao(&d, 1, CURSOR_LONGE));
    CHECK(!detector_digitacao(&d, 1, 0));
    CHECK(detector_digitacao(&d, 1, 0));
    /* mexer pouco com a entrada parada só conta como leitura sem digitar */
    CHECK(detector_digitacao(&d, 0, 30));
}

static void test_arremesso_cesta_do_lado_com_espaco(void) {
    Pet p = novo(900, 976);
    lcg_s = 1;
    pet_set_digitando(&p, 1);
    CHECK(p.est == E_ARREMESSO && !pet_cesta_visivel(&p)); /* a cesta é posta no primeiro tick */
    tick(&p);
    CHECK(pet_cesta_visivel(&p) && p.arr.fase == ARR_MIRA);
    CHECK(p.arr.lado == 1 && p.arr.r.l == 900 + 80 + CESTA_DIST * PX);
    CHECK(p.arr.r.b == 1040 && p.arr.r.r - p.arr.r.l == CESTA_SW * PX && p.arr.r.b - p.arr.r.t == CESTA_SH * PX);
    CHECK(pes(&p) == 1040 && p.arr.x0 == 900);

    /* virado pra esquerda: cesta à esquerda */
    p = novo(900, 976);
    p.dir = -1;
    pet_set_digitando(&p, 1);
    tick(&p);
    CHECK(p.arr.lado == -1 && p.arr.r.r == 900 - CESTA_DIST * PX);

    /* virado pra direita, mas colado na borda direita: a cesta vai pro lado que tem espaço */
    p = novo(AREA.r - 100, 976);
    pet_set_digitando(&p, 1);
    tick(&p);
    CHECK(p.arr.lado == -1 && p.dir == -1 && p.arr.r.l >= AREA.l);

    /* noutra tela: a cesta respeita a tela onde ele está */
    p = novo(3200 - 100, 824 - 64);
    pet_set_digitando(&p, 1);
    pet_tick(&p, 824, &AB, rnd_lcg);
    CHECK(pet_cesta_visivel(&p) && p.arr.lado == -1 && p.arr.r.b == 824 && p.arr.r.l >= 1920);
}

/* o ciclo inteiro: mira, voo até a boca do aro, rede ou aro, comemoração, volta pro lugar */
static void test_arremesso_ciclo(void) {
    Pet p = novo(900, 976);
    lcg_s = 12345;
    pet_set_digitando(&p, 1);
    int cestas = 0, erros = 0, seguidos = 0, max_seguidos = 0, voltas = 0, ant = -1, minimo_y = 9999;
    for (int i = 0; i < 6000; i++) {
        tick(&p);
        CHECK(p.est == E_ARREMESSO);
        if (p.est != E_ARREMESSO) break;
        CHECK(pes(&p) <= 1040 && p.y >= 0);
        if ((int)p.y < minimo_y) minimo_y = (int)p.y;
        int f = p.arr.fase;
        if (f == ant) continue;
        if (f == ARR_REDE) {
            /* entra centrado na boca do aro, com os pés na altura do aro */
            cestas++;
            seguidos = 0;
            CHECK(centro(&p) == p.arr.r.l + CESTA_ARO_CX * PX);
            CHECK(pes(&p) == p.arr.r.t + CESTA_ARO_Y * PX);
        }
        if (f == ARR_ARO) {
            erros++;
            if (++seguidos > max_seguidos) max_seguidos = seguidos;
            CHECK(centro(&p) != p.arr.r.l + CESTA_ARO_CX * PX);
        }
        if (f == ARR_MIRA) {
            CHECK(p.x == p.arr.x0 && pes(&p) == 1040); /* sempre do mesmo lugar */
            if (ant == ARR_VOLTA) voltas++;
        }
        if (f == ARR_FESTA) CHECK(pes(&p) == 1040);
        ant = f;
    }
    CHECK(cestas >= 10 && erros >= 3);
    CHECK(max_seguidos <= 2);               /* três erros seguidos, nunca */
    CHECK(cestas > erros);                  /* mais cestas que aro */
    CHECK(voltas >= (cestas + erros) / 2);  /* volta pro lugar e mira de novo */
    CHECK(minimo_y < p.arr.r.t);            /* no ápice ele passa acima da tabela */
    CHECK(minimo_y + p.h <= p.arr.r.t + CESTA_ARO_Y * PX - p.h / 2); /* e chega de cima no aro */
    CHECK(p.arr.lado == 1);                 /* a cesta não troca de lado no meio */
}

static void test_arremesso_quadros(void) {
    Pet p = novo(900, 976);
    lcg_s = 99;
    pet_set_digitando(&p, 1);
    int visto[ARQ_POUSO + 1] = { 0 }, cesta[N_CESTA] = { 0 };
    for (int i = 0; i < 3000; i++) {
        tick(&p);
        int q = arremesso_quadro(&p), c = cesta_quadro(&p);
        CHECK(q >= 0 && q <= ARQ_POUSO && c >= 0 && c < N_CESTA);
        visto[q] = 1;
        cesta[c] = 1;
    }
    for (int q = 0; q <= ARQ_POUSO; q++) CHECK(visto[q]);
    for (int c = 0; c < N_CESTA; c++) CHECK(cesta[c]);
}

/* digitar vence o notebook; ao parar, volta ao notebook se o Claude continua trabalhando */
static void test_digitando_vence_notebook(void) {
    Pet p = novo(900, 976);
    lcg_s = 5;
    pet_set_trabalhando(&p, 1);
    CHECK(p.est == E_TRABALHANDO);
    pet_set_digitando(&p, 1);
    CHECK(p.est == E_ARREMESSO);
    for (int i = 0; i < 120; i++) {
        tick(&p);
        pet_set_trabalhando(&p, 1); /* sinal repetido do Claude não tira da cesta */
        pet_decidir(&p, &UMA, rnd_lcg);
        CHECK(p.est == E_ARREMESSO);
    }
    pet_set_digitando(&p, 0);
    ATE(&p, p.est == E_TRABALHANDO, 500);
    CHECK(p.est == E_TRABALHANDO && pes(&p) == 1040 && !pet_cesta_visivel(&p));

    /* Claude começa no meio do arremesso: segue arremessando, e vai pro notebook depois */
    p = novo(900, 976);
    pet_set_digitando(&p, 1);
    for (int i = 0; i < 40; i++) tick(&p);
    pet_set_trabalhando(&p, 1);
    CHECK(p.est == E_ARREMESSO);
    pet_set_digitando(&p, 0);
    ATE(&p, p.est == E_TRABALHANDO, 500);
    CHECK(p.est == E_TRABALHANDO);

    /* sem o Claude: para quieto */
    p = novo(900, 976);
    pet_set_digitando(&p, 1);
    for (int i = 0; i < 80; i++) tick(&p);
    pet_set_digitando(&p, 0);
    ATE(&p, p.est != E_ARREMESSO && p.est != E_POUSO, 500);
    CHECK(p.est == E_PARADO && pes(&p) == 1040 && !pet_cesta_visivel(&p));

    /* Claude terminou enquanto ele arremessava: continua na cesta */
    p = novo(900, 976);
    pet_set_trabalhando(&p, 1);
    pet_set_digitando(&p, 1);
    pet_set_trabalhando(&p, 0);
    CHECK(p.est == E_ARREMESSO);
}

/* digitar também tira da bola e da dancinha */
static void test_digitando_vence_bola_e_musica(void) {
    Pet p = novo(900, 976);
    p.bola = 1;
    pet_chamar_pra_bola(&p, rnd_lcg);
    CHECK(p.est == E_CORRENDO);
    pet_set_digitando(&p, 1);
    CHECK(p.est == E_ARREMESSO);
    pet_chamar_pra_bola(&p, rnd_lcg); /* mexer na bola no meio não tira da cesta */
    CHECK(p.est == E_ARREMESSO);

    p = novo(900, 976);
    pet_set_musica(&p, 1);
    CHECK(p.est == E_OUVINDO);
    pet_set_digitando(&p, 1);
    CHECK(p.est == E_ARREMESSO && pet_com_fone(&p)); /* de fone, arremessando */
}

/* arrastar vence tudo: some a cesta; ao soltar, cai, pousa e arremessa de onde parou */
static void test_arrasto_interrompe_arremesso(void) {
    Pet p = novo(900, 976);
    lcg_s = 7;
    pet_set_digitando(&p, 1);
    ATE(&p, p.est == E_ARREMESSO && p.arr.fase == ARR_VOO && p.arr.t > 3, 300);
    CHECK(pet_no_ar(&p));
    pet_clique(&p, rnd_lcg); /* clique no voo não faz nada */
    CHECK(p.est == E_ARREMESSO && p.arr.fase == ARR_VOO);
    pet_pegar(&p);
    CHECK(p.est == E_PEGO && !pet_cesta_visivel(&p) && !pet_no_ar(&p));
    for (int i = 0; i < 30; i++) tick(&p);
    CHECK(p.est == E_PEGO);
    p.x = 300;
    p.y = 400;
    pet_soltar(&p, &UMA, 0, 0);
    ATE(&p, p.est == E_ARREMESSO && p.arr.fase == ARR_MIRA, 500);
    CHECK(p.est == E_ARREMESSO && p.arr.fase == ARR_MIRA);
    CHECK(pes(&p) == 1040 && p.arr.x0 == 300 && pet_cesta_visivel(&p));
}

/* "Arremessar enquanto digito" desligado no menu: digitação não muda nada */
static void test_arremessar_desligado_no_menu(void) {
    Pet p = novo(900, 976);
    CHECK(p.arremessar == 1); /* ligado por padrão */
    p.arremessar = 0;
    pet_set_digitando(&p, 1);
    CHECK(p.est == E_PARADO);
    for (unsigned v = 0; v < 10; v++) {
        p.est = E_PARADO;
        rnd_vals(v, 0, 0);
        pet_decidir(&p, &UMA, rnd_seq);
        CHECK(p.est != E_ARREMESSO);
    }
    pet_set_trabalhando(&p, 1);
    CHECK(p.est == E_TRABALHANDO);
    for (int i = 0; i < 100; i++) tick(&p);
    CHECK(p.est == E_TRABALHANDO);

    /* desligar no meio: termina o arremesso no próximo toque no chão e para */
    p = novo(900, 976);
    pet_set_digitando(&p, 1);
    for (int i = 0; i < 30; i++) tick(&p);
    p.arremessar = 0;
    ATE(&p, p.est != E_ARREMESSO && p.est != E_POUSO, 500);
    CHECK(p.est == E_PARADO && !pet_cesta_visivel(&p));
}

/* dormindo não arremessa (quem acorda é a lógica do sono); dormir no voo cai e dorme no chão */
static void test_arremesso_e_sono(void) {
    Pet p = novo(900, 976);
    pet_dormir(&p);
    pet_set_digitando(&p, 1);
    CHECK(p.est == E_DORMINDO);
    pet_decidir(&p, &UMA, rnd_lcg);
    CHECK(p.est == E_DORMINDO);
    pet_acordar(&p);
    CHECK(p.est == E_ARREMESSO);

    p = novo(900, 976);
    lcg_s = 3;
    pet_set_digitando(&p, 1);
    ATE(&p, p.est == E_ARREMESSO && p.arr.fase == ARR_VOO && p.arr.t > 2, 300);
    pet_dormir(&p);
    CHECK(p.est == E_CAINDO && p.sono_pendente && !pet_cesta_visivel(&p));
    ATE(&p, p.est == E_DORMINDO, 500);
    CHECK(p.est == E_DORMINDO && pes(&p) == 1040);
}

/* caindo, escalando ou na escada: começa quando voltar ao normal; a escada acaba como no sinal do Claude */
static void test_arremesso_espera_voltar_ao_chao(void) {
    Pet p = novo(900, 300);
    pet_soltar(&p, &UMA, 0, 0);
    pet_set_digitando(&p, 1);
    CHECK(p.est == E_CAINDO);
    ATE(&p, p.est == E_ARREMESSO, 500);
    CHECK(p.est == E_ARREMESSO && pes(&p) == 1040);

    p = andando_ate_a_parede();
    CHECK(p.est == E_ESCALANDO);
    pet_set_digitando(&p, 1);
    CHECK(p.est == E_ESCALANDO);
    ATE(&p, p.est == E_ARREMESSO, 3000);
    CHECK(p.est == E_ARREMESSO);

    p = com_escada();
    for (int i = 0; i < 1000 && p.escada.atual < 0; i++) tick_escada(&p);
    pet_set_digitando(&p, 1);
    CHECK(!p.escada.ativa && nenhuma_viva(&p));
    for (int i = 0; i < 500 && p.est != E_ARREMESSO; i++) tick_escada(&p);
    CHECK(p.est == E_ARREMESSO && pes(&p) == 1040);

    /* digitando, não sorteia escada nova */
    p = novo(900, 976);
    p.plataformas = 1;
    p.andar = 0;
    p.digitando = 1;
    p.arr.sem_lugar = 1; /* sem cesta aqui: a decisão segue a vida, mas sem plataformas */
    rnd_vals(0, 0, 0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(!p.escada.ativa);
}

/* tábua estreita debaixo dele: o chão só existe entre 880 e 1000 */
static int chao_tabua(int x, int y_pes) { return x >= 880 && x < 1000 ? y_pes : y_pes + 300; }
/* janela que começa em 880 e vai até a borda direita da tela */
static int chao_janela(int x, int y_pes) { return x >= 880 && x < 1920 ? y_pes : y_pes + 300; }
static int chao_tela(int x, int y_pes) { return x >= 0 && x < 1920 ? y_pes : y_pes + 300; }

static void test_arremesso_sem_lugar(void) {
    Pet p = novo(900, 976);
    p.chao_em = chao_tabua;
    pet_set_digitando(&p, 1);
    tick(&p);
    CHECK(p.est == E_PARADO && p.arr.sem_lugar && !pet_cesta_visivel(&p));
    for (int i = 0; i < 30; i++) tick(&p); /* nada de tentar a cada tick */
    CHECK(p.est == E_PARADO && pet_precisa_timer(&p) == 0);
    /* a próxima decisão segue a vida (anda e acha lugar) */
    rnd_vals(0, 0, 0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_ANDANDO && !p.arr.sem_lugar);
    /* com lugar, ao terminar de andar, arremessa */
    p.chao_em = NULL;
    ATE(&p, p.est == E_ARREMESSO, 200);
    CHECK(p.est == E_ARREMESSO);
    tick(&p);
    CHECK(pet_cesta_visivel(&p));

    /* sem lugar e parado: a decisão seguinte tenta de novo */
    p = novo(900, 976);
    p.chao_em = chao_tabua;
    pet_set_digitando(&p, 1);
    tick(&p);
    p.andar = 0;
    rnd_vals(0, 0, 0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO && !p.arr.sem_lugar);
    p.chao_em = NULL;
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_ARREMESSO);

    /* na beira esquerda da janela: o erro quicaria pra fora dela (atrás dele); mais pra dentro, cabe */
    p = novo(900, 976);
    p.chao_em = chao_janela;
    pet_set_digitando(&p, 1);
    tick(&p);
    CHECK(p.est == E_PARADO && p.arr.sem_lugar);
    p = novo(1000, 976);
    p.chao_em = chao_janela;
    pet_set_digitando(&p, 1);
    tick(&p);
    CHECK(pet_cesta_visivel(&p) && p.arr.lado == 1);
    /* na borda da tela não precisa de chão atrás: ele bate na borda e volta */
    p = novo(0, 976);
    p.chao_em = chao_tela;
    pet_set_digitando(&p, 1);
    tick(&p);
    CHECK(pet_cesta_visivel(&p) && p.arr.lado == 1);

    /* tela baixa demais pro arco: não cabe */
    static const Telas BAIXA = { { { 0, 0, 1920, 200 } }, 1 };
    p = novo(900, 200 - 64);
    pet_set_digitando(&p, 1);
    pet_tick(&p, 200, &BAIXA, rnd_lcg);
    CHECK(p.est == E_PARADO && p.arr.sem_lugar);
}

static void test_arremesso_timer(void) {
    Pet p = novo(900, 976);
    lcg_s = 11;
    pet_set_digitando(&p, 1);
    CHECK(pet_precisa_timer(&p) == 1 && !pet_no_ar(&p));
    tick(&p);
    CHECK(p.arr.fase == ARR_MIRA && !pet_no_ar(&p)); /* mira no chão: 10 fps */
    ATE(&p, p.arr.fase == ARR_VOO, 50);
    CHECK(pet_no_ar(&p));                             /* voo: 30 fps */
    ATE(&p, p.arr.fase == ARR_FESTA, 300);
    CHECK(!pet_no_ar(&p) && pet_precisa_timer(&p) == 1);
    ATE(&p, p.arr.fase == ARR_VOLTA, 50);
    CHECK(pet_no_ar(&p));
}

/* Desligar na bandeja: ignora digitação, Claude e música; o timer pode parar; Ligar volta caindo */
static void test_desligado(void) {
    Pet p = novo(900, 976);
    pet_desligar(&p);
    CHECK(p.desligado && pet_precisa_timer(&p) == 0 && !pet_cesta_visivel(&p));
    pet_set_digitando(&p, 1);
    CHECK(!p.digitando && p.est == E_PARADO);
    pet_set_trabalhando(&p, 1);
    CHECK(!p.trabalhando && p.est == E_PARADO);
    pet_set_musica(&p, 1);
    CHECK(!p.musica && !pet_com_fone(&p));
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO);
    float x0 = p.x, y0 = p.y;
    for (int i = 0; i < 100; i++) pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.x == x0 && p.y == y0 && p.est == E_PARADO && pet_precisa_timer(&p) == 0);

    /* desligar no meio de tudo: trabalho, música, arremesso */
    p = novo(900, 976);
    pet_set_trabalhando(&p, 1);
    pet_set_musica(&p, 1);
    pet_set_digitando(&p, 1);
    for (int i = 0; i < 40; i++) tick(&p);
    pet_desligar(&p);
    CHECK(p.est == E_PARADO && !p.trabalhando && !p.musica && !p.digitando && !pet_cesta_visivel(&p));
    CHECK(pet_precisa_timer(&p) == 0 && !pet_no_ar(&p));

    /* desligar na escada: as tábuas somem */
    p = com_escada();
    for (int i = 0; i < 1000 && p.escada.atual < 0; i++) tick_escada(&p);
    pet_desligar(&p);
    CHECK(!p.escada.ativa && nenhuma_viva(&p) && pet_precisa_timer(&p) == 0);

    /* ligar: volta de onde estava, cai até o chão de agora e os sinais voltam a valer */
    p.y = 300;
    pet_ligar(&p, &UMA);
    CHECK(!p.desligado && p.est == E_CAINDO && pet_precisa_timer(&p) == 1);
    ATE(&p, p.est == E_PARADO, 500);
    CHECK(p.est == E_PARADO && pes(&p) == 1040);
    pet_set_trabalhando(&p, 1);
    CHECK(p.est == E_TRABALHANDO);
    pet_set_digitando(&p, 1);
    CHECK(p.est == E_ARREMESSO);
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
    test_superficie_varias_telas();
    test_andar_ate_tela_mais_alta_vira_parede();
    test_andar_pra_tela_mais_baixa_cai();
    test_cai_da_tela_de_cima();
    test_arremesso_pra_outra_tela();
    test_arremesso_nao_entra_no_vao();
    test_soltar_no_vao_puxa_pra_tela();
    test_escala_parede();
    test_escalar_para_no_topo();
    test_escalar_cansa_e_cai_pra_longe();
    test_clique_escalando_solta();
    test_nao_dorme_na_parede();
    test_detector_ignora_som_curto();
    test_detector_aguenta_pausa_curta();
    test_detector_limiar();
    test_musica_comeca_com_dancinha_e_passa();
    test_com_musica_continua_andando_e_escalando();
    test_com_musica_as_vezes_dança();
    test_com_musica_timer_nao_para();
    test_musica_para_no_meio_da_dancinha();
    test_trabalho_tem_prioridade_sobre_musica();
    test_fone_em_tudo_com_musica();
    test_musica_nao_prende_depois_de_clique_e_queda();
    test_bola_cai_quica_e_para();
    test_bola_rola_e_para_por_atrito();
    test_bola_quica_na_parede();
    test_bola_cai_se_chao_some();
    test_bola_pega_nao_se_mexe();
    test_com_bola_decide_correr_atras();
    test_corre_ate_a_bola_e_chuta();
    test_cansa_depois_de_alguns_chutes();
    test_desiste_se_bola_em_outro_nivel();
    test_bola_na_mao_ou_sumiu_para_de_correr();
    test_mexer_na_bola_chama_pra_brincar();
    test_claude_interrompe_a_bola();
    test_escada_gerar_dentro_da_tela();
    test_escada_perto_da_borda_inverte();
    test_escada_nao_cabe();
    test_superficie_com_plataformas();
    test_salto_acerta_a_plataforma();
    test_sorteio_80_20();
    test_sorteio_so_o_que_esta_disponivel();
    test_tabuas_aparecem_aos_poucos();
    test_escada_sobe_e_some_atras();
    test_escada_topo_espera_e_some();
    test_clique_no_alvo_em_voo();
    test_clique_na_plataforma_dele_derruba();
    test_escada_interrompida();
    test_escada_fim_ja_cai();
    test_dormir_na_escada_dorme_no_chao();
    test_escada_segura_o_timer();
    test_bola_nao_tira_da_escada();
    test_escalar_80();
    test_acoes_ligadas_por_padrao();
    test_sem_andar_fica_parado();
    test_sem_escalar_vira_na_borda();
    test_sem_dancar();
    test_timer();
    test_clique();
    test_trabalhando();
    test_plat_usuario();
    test_plat_usuario_vira_chao();
    test_plat_usuario_leva_o_pet();
    test_cacos_quebrar();
    test_caco_cai_pousa_e_some();
    test_caco_chao_sumiu_e_parede();
    test_cacos_pool_troca_os_mais_antigos();
    test_bichos();
    test_digitacao_histerese();
    test_arremesso_cesta_do_lado_com_espaco();
    test_arremesso_ciclo();
    test_arremesso_quadros();
    test_digitando_vence_notebook();
    test_digitando_vence_bola_e_musica();
    test_arrasto_interrompe_arremesso();
    test_arremessar_desligado_no_menu();
    test_arremesso_e_sono();
    test_arremesso_espera_voltar_ao_chao();
    test_arremesso_sem_lugar();
    test_arremesso_timer();
    test_desligado();
    printf("%d/%d checks ok\n", total - falhas, total);
    return falhas ? 1 : 0;
}

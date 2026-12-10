#include <stdio.h>
#include <string.h>
#include "../src/pet.h"
#include "../src/rede.h"
#include "../src/bomba.h"
#include "../src/sprites.h"
#include "../src/bichos.h"
#include "../src/versao.h"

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

static void test_visita_ao_amigo(void) {
    Pet p = novo(200, 1040 - 64);
    p.amigo = 1; p.amigo_x = 1000;
    rnd_vals(0, 2, 0); /* não senta nem fica parado; sorteio cai na visita */
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_ANDANDO && p.seguindo);
    for (int i = 0; i < 1000 && p.est == E_ANDANDO; i++) pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.est == E_ACENO && !p.seguindo);
    CHECK(p.x + p.w / 2.0f > 1000 - p.w - 3 && p.x + p.w / 2.0f < 1000 + p.w + 3);

    /* já está do lado: só acena */
    p = novo(960, 1040 - 64); p.amigo = 1; p.amigo_x = 1000;
    rnd_vals(0, 2, 0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(p.est == E_ACENO);

    /* amigo some no meio do caminho: desiste */
    p = novo(200, 1040 - 64); p.amigo = 1; p.amigo_x = 1000;
    rnd_vals(0, 2, 0);
    pet_decidir(&p, &UMA, rnd_seq);
    p.amigo = 0;
    pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO && !p.seguindo);

    /* sem amigo ou sem "andar" ligado, nunca visita */
    p = novo(200, 1040 - 64); p.amigo = 1; p.andar = 0;
    rnd_vals(0, 0, 0);
    pet_decidir(&p, &UMA, rnd_seq);
    CHECK(!p.seguindo);

    /* parede no caminho: desiste em vez de escalar */
    p = novo(AREA.r - 81, 1040 - 64); p.amigo = 1; p.amigo_x = AREA.r + 500;
    p.est = E_ANDANDO; p.seguindo = 1; p.duracao = 300;
    for (int i = 0; i < 100 && p.est == E_ANDANDO; i++) pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.est != E_ESCALANDO && p.x + p.w <= AREA.r);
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

/* ---------- vôlei ---------- */

/* pet de vôlei correndo atrás de uma bola parada no chão, mais à frente */
static void preparar_volei(Pet *p, Bola *b, float bola_x) {
    *p = novo(300, 976);
    *b = nova_bola(bola_x, 1040 - 32);
    p->bola = p->volei = 1;
    rnd_fixo(0); /* limite = 3 saques */
    pet_decidir(p, &UMA, rnd_seq);
}

static int ate(Pet *p, Bola *b, Estado e, int max) {
    for (int i = 0; i < max && p->est != e; i++) mundo(p, b, &UMA);
    return p->est == e;
}

static void test_volei_pega_com_as_maos_em_vez_de_chutar(void) {
    Pet p; Bola b;
    preparar_volei(&p, &b, 700);
    CHECK(ate(&p, &b, E_SEGURANDO, 500));
    CHECK(b.est == BOLA_NA_MAO);
    CHECK(pet_sacando(&p));
    CHECK(bola_precisa_timer(&b)); /* o main segue a 30 fps */
    /* a física não mexe na bola segurada; quem move é o pet */
    float y = b.y;
    bola_tick(&b, 1040, &UMA);
    CHECK(b.y == y);
    /* agachado: bola no chão; depois sobe até em cima da cabeça */
    CHECK((int)b.y + b.d == (int)p.y + p.h);
    for (int i = 0; i < TEMPO_PEGAR + 4; i++) mundo(&p, &b, &UMA);
    CHECK(p.est == E_SEGURANDO);
    CHECK(b.y + b.d <= p.y + p.h / 4);
    CHECK(b.x + b.d / 2 > p.x && b.x + b.d / 2 < p.x + p.w);
}

static void test_volei_joga_pro_alto_e_um_pouco_pra_frente(void) {
    Pet p; Bola b;
    preparar_volei(&p, &b, 700);
    CHECK(ate(&p, &b, E_LANCANDO, 800));
    CHECK(b.est == BOLA_MOVENDO);
    CHECK(b.vy < 0 && b.vx > 0);
    CHECK(b.vx < -b.vy / 3); /* bem mais pra cima que pra frente */
    /* sobe pelo menos LANCE_ALTURA acima de onde saiu */
    float saiu = b.y, topo = b.y;
    for (int i = 0; i < 40 && b.vy < 0; i++) { passo_bola(&b, &UMA); if (b.y < topo) topo = b.y; }
    CHECK(saiu - topo >= LANCE_ALTURA * p.h - b.d);
}

static void test_volei_corre_salta_e_saca_pra_frente(void) {
    Pet p; Bola b;
    preparar_volei(&p, &b, 700);
    CHECK(ate(&p, &b, E_LANCANDO, 800));
    float x_lance = p.x;
    CHECK(ate(&p, &b, E_APROXIMANDO, 50));
    CHECK(ate(&p, &b, E_IMPULSO, 200));    /* agacha antes de saltar */
    float y_chao = p.y;
    for (int i = 0; i < TEMPO_IMPULSO - 1; i++) { mundo(&p, &b, &UMA); CHECK(p.est == E_IMPULSO && p.y == y_chao); }
    CHECK(ate(&p, &b, E_SAQUE, 5));
    CHECK(p.vy < 0);           /* saiu do chão */
    CHECK(p.x > x_lance);      /* correu pra frente antes de saltar */
    CHECK(pet_sacando(&p));
    float x_salto = p.x;
    for (int i = 0; i < 100 && !p.bateu && p.est == E_SAQUE; i++) mundo(&p, &b, &UMA);
    CHECK(p.bateu > 0);        /* acertou no ar */
    CHECK(p.est == E_SAQUE);
    CHECK(p.x > x_salto);      /* viagem: o salto leva pra frente */
    CHECK(b.vx >= p.w / SAQUE_FORCA);
    CHECK(p.chutes == 1);
    /* pousa e, sem cansar, vai buscar a bola de novo */
    CHECK(ate(&p, &b, E_POUSO, 100));
    CHECK(pet_sacando(&p));
    CHECK(ate(&p, &b, E_CORRENDO, 20));
    CHECK(!pet_sacando(&p));
}

static void test_volei_cansa_depois_de_alguns_saques(void) {
    Pet p; Bola b;
    preparar_volei(&p, &b, 700);
    int saques = 0, antes = 0;
    for (int i = 0; i < 20000 && p.est != E_PARADO; i++) {
        mundo(&p, &b, &UMA);
        if (p.bateu && !antes) saques++;
        antes = p.bateu;
    }
    CHECK(p.est == E_PARADO);
    CHECK(saques == 3);
}

/* bicho de lado (gato, sapo, Chico...): cabeça na ponta, a bola e a mão vão junto e ele ainda acerta */
static void test_volei_bicho_de_lado_tambem_acerta(void) {
    Pet p; Bola b;
    preparar_volei(&p, &b, 700);
    p.cabeca_dx = 6 * 4; /* como o gato no tamanho médio */
    CHECK(ate(&p, &b, E_SEGURANDO, 500));
    for (int i = 0; i < TEMPO_PEGAR + 4; i++) mundo(&p, &b, &UMA);
    CHECK(b.x + b.d / 2 > p.x + p.w / 2 + p.cabeca_dx / 2); /* levantada em cima da cabeça, na frente */
    int saques = 0, antes = 0;
    for (int i = 0; i < 20000 && p.est != E_PARADO; i++) {
        mundo(&p, &b, &UMA);
        if (p.bateu && !antes) saques++;
        antes = p.bateu;
    }
    CHECK(saques == 3);
}

static void test_volei_largado_no_meio_a_bola_cai(void) {
    Pet p; Bola b;
    preparar_volei(&p, &b, 700);
    CHECK(ate(&p, &b, E_SEGURANDO, 500));
    for (int i = 0; i < TEMPO_PEGAR + 4; i++) mundo(&p, &b, &UMA);
    pet_pegar(&p); /* você pegou o pet com a bola no alto */
    pet_com_bola(&p, &b, &UMA, rnd_seq);
    CHECK(b.est == BOLA_MOVENDO);
    float y = b.y;
    passo_bola(&b, &UMA);
    CHECK(b.y > y);
    /* o Claude Code começou a trabalhar no meio do saque */
    preparar_volei(&p, &b, 700);
    CHECK(ate(&p, &b, E_SEGURANDO, 500));
    pet_set_trabalhando(&p, 1);
    CHECK(p.est == E_TRABALHANDO);
    pet_com_bola(&p, &b, &UMA, rnd_seq);
    CHECK(b.est == BOLA_MOVENDO);
}

static void test_volei_bola_tomada_ou_desligada(void) {
    Pet p; Bola b;
    preparar_volei(&p, &b, 700);
    CHECK(ate(&p, &b, E_APROXIMANDO, 800));
    bola_pegar(&b); /* você pegou a bola no ar */
    pet_com_bola(&p, &b, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO);
    /* trocou pra bola de futebol no meio do saque */
    preparar_volei(&p, &b, 700);
    CHECK(ate(&p, &b, E_SEGURANDO, 500));
    p.volei = 0;
    pet_com_bola(&p, &b, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO);
    CHECK(b.est == BOLA_MOVENDO);
    /* no ar não dá pra cancelar o salto: só não bate */
    preparar_volei(&p, &b, 700);
    CHECK(ate(&p, &b, E_SAQUE, 800));
    bola_pegar(&b);
    pet_com_bola(&p, &b, &UMA, rnd_seq);
    CHECK(p.est == E_SAQUE && !p.bateu);
    CHECK(ate(&p, &b, E_POUSO, 100));
}

static void test_volei_clique_e_sono_no_ar(void) {
    Pet p; Bola b;
    preparar_volei(&p, &b, 700);
    CHECK(ate(&p, &b, E_SAQUE, 800));
    pet_clique(&p, rnd_seq);
    CHECK(p.est == E_SAQUE);
    pet_dormir(&p);
    CHECK(p.est == E_SAQUE);
    pet_chamar_pra_bola(&p, rnd_seq);
    CHECK(p.est == E_SAQUE);
}

static void test_volei_bate_na_parede_sem_travar(void) {
    /* bola quase na borda direita: o lance e o salto batem na parede e mesmo assim ele termina */
    Pet p; Bola b;
    p = novo(AREA.r - 200, 976);
    b = nova_bola(AREA.r - 40, 1040 - 32);
    p.bola = p.volei = 1;
    rnd_fixo(0);
    pet_decidir(&p, &UMA, rnd_seq);
    int sacou = 0;
    for (int i = 0; i < 3000 && p.est != E_PARADO; i++) {
        mundo(&p, &b, &UMA);
        if (p.est == E_SAQUE) sacou = 1;
        CHECK((int)p.x >= AREA.l && (int)p.x + p.w <= AREA.r); /* como o cabe(): pixel inteiro */
    }
    CHECK(sacou);
    CHECK(p.est == E_PARADO);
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

static void test_pensar_aviso(void) {
    Pet p = novo(500, 976);
    CHECK(pet_pensar(&p, 70) == 1);
    CHECK(p.est == E_PENSANDO && p.duracao == 70);
    CHECK(pet_precisa_timer(&p) == 1);
    int n = 0;
    while (p.est == E_PENSANDO && n++ < 1000) pet_tick(&p, 1040, &UMA, rnd_seq);
    CHECK(p.est == E_PARADO && n == 70);

    /* só interrompe quem está à toa */
    p = novo(500, 976);
    pet_dormir(&p);
    CHECK(pet_pensar(&p, 70) == 0 && p.est == E_DORMINDO);
    p = novo(500, 976);
    pet_pegar(&p);
    CHECK(pet_pensar(&p, 70) == 0 && p.est == E_PEGO);
    p = novo(500, 976);
    p.escada.ativa = 1;
    CHECK(pet_pensar(&p, 70) == 0 && p.est == E_PARADO);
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

static void test_tabua_prende_o_pet(void) {
    PlatUsuario u = { 0 };
    Pet p = novo(500, 100);
    int i = plat_criar(&u, 960, 500, &p, &UMA); /* tábua 880..1040, topo 500 */
    p.x = 900; p.y = 500 - 64;
    p.est = E_ANDANDO; p.duracao = 1000; p.dir = -1;
    rnd_fixo(0); /* escalaria sempre, se pudesse */
    int virou = 0;
    for (int k = 0; k < 200; k++) {
        pet_ver_tabua(&p, &u);
        int d = p.dir;
        pet_tick(&p, 500, &UMA, rnd_seq);
        virou += p.dir != d;
        CHECK(p.est == E_ANDANDO);
        CHECK(p.x >= 880 && p.x + p.w <= 1040);
    }
    CHECK(virou >= 2);

    /* lá em cima não puxa a escada de plataformas */
    p.est = E_PARADO; p.plataformas = 1; p.bola = 0; p.musica = 0;
    pet_ver_tabua(&p, &u);
    for (unsigned r = 0; r < 8; r++) {
        rnd_vals(r, 0, 0);
        p.est = E_PARADO;
        pet_decidir(&p, &UMA, rnd_seq);
        CHECK(!p.escada.ativa);
    }

    /* tábua quebrou: volta a ser pet normal */
    plat_remover(&u, i);
    pet_ver_tabua(&p, &u);
    CHECK(!p.na_tabua);
}

static void test_puxao_rapido_derruba(void) {
    PlatUsuario u = { 0 };
    Pet p = novo(500, 100);
    int i = plat_criar(&u, 960, 500, &p, &UMA);
    p.x = 920; p.y = 500 - 64; p.est = E_PARADO;

    /* devagar leva junto */
    plat_mover(&u, i, 890, 500, &UMA, &p, 70, 0);
    CHECK(p.est == E_PARADO && (int)p.x == 930);

    /* puxão de lado: a tábua sai, ele fica e cai com um pouco do embalo */
    plat_mover(&u, i, 1300, 500, &UMA, &p, 90, 0);
    CHECK(p.est == E_CAINDO && (int)p.x == 930 && p.vx > 0);

    /* puxão pra baixo também derruba; pra cima rápido ele vai junto */
    p.x = 1340; p.y = 500 - 64; p.est = E_PARADO;
    plat_mover(&u, i, 1300, 700, &UMA, &p, 0, 90);
    CHECK(p.est == E_CAINDO && (int)p.y + p.h == 500);
    p.y = 700 - 64; p.est = E_PARADO;
    plat_mover(&u, i, 1300, 300, &UMA, &p, 0, -90);
    CHECK(p.est == E_PARADO && (int)p.y + p.h == 300);
}

static void test_versao(void) {
    int v[3];
    CHECK(versao_ler("v1.6.0", v) && v[0] == 1 && v[1] == 6 && v[2] == 0);
    CHECK(!versao_ler("dev", v) && !versao_ler("1.6.0", v) && !versao_ler("v1.6", v) && !versao_ler("v1.6.0-rc", v));
    CHECK(versao_mais_nova("v1.5.0", "v1.6.0"));
    CHECK(versao_mais_nova("v1.9.9", "v1.10.0")); /* número, não texto */
    CHECK(versao_mais_nova("v1.5.0", "v2.0.0"));
    CHECK(!versao_mais_nova("v1.6.0", "v1.6.0"));
    CHECK(!versao_mais_nova("v1.6.0", "v1.5.9"));
    CHECK(!versao_mais_nova("dev", "v9.0.0")); /* build local nunca se atualiza */
    CHECK(!versao_mais_nova("v1.5.0", "lixo"));
    CHECK(strcmp(VERSAO_ATUAL, "dev") == 0);

    char tag[32];
    CHECK(json_tag("{\"url\":\"x\",\"tag_name\": \"v1.6.0\",\"name\":\"y\"}", tag, sizeof tag) && strcmp(tag, "v1.6.0") == 0);
    CHECK(!json_tag("{\"name\":\"v1.6.0\"}", tag, sizeof tag));
    CHECK(!json_tag("{\"tag_name\":\"vvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvv\"}", tag, sizeof tag));

    unsigned char h[32];
    const char *ok = "\xEF\xBB\xBF  9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08\r\n";
    CHECK(sha_hex(ok, h) && h[0] == 0x9f && h[31] == 0x08);
    CHECK(sha_hex("9F86D081884C7D659A2FEAA0C55AD015A3BF4F1B2B0B822CD15D6C15B0F00A08", h));
    CHECK(!sha_hex("9f86d0", h));
    CHECK(!sha_hex("9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08ff", h));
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

    plat_mover(&u, i, 1000, 300, &UMA, &p, 0, 0);
    CHECK(u.r[i].l == 1000 && u.r[i].t == 300);
    CHECK((int)p.y + p.h == 300);
    CHECK((int)p.x == 500 + (1000 - 460));

    /* sem o pet em cima, só a tábua anda */
    p.x = 100;
    float y0 = p.y;
    plat_mover(&u, i, 1200, 400, &UMA, &p, 0, 0);
    CHECK((int)p.x == 100 && p.y == y0);

    /* destino fora da tela é preso */
    plat_mover(&u, i, -50, -50, &UMA, &p, 0, 0);
    CHECK(u.r[i].l == 0 && u.r[i].t == 64);

    /* elevador até a borda: tábua presa na tela, pet inteiro dentro dela e ainda em cima */
    plat_mover(&u, i, 1000, 500, &UMA, &p, 0, 0);
    p.x = 1110;
    p.y = 500 - 64;
    plat_mover(&u, i, 1900, 500, &UMA, &p, 0, 0);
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

/* todo bicho tem todas as poses, com quadros 20x16 e letras com cor */
static void test_bichos(void) {
    CHECK(N_BICHOS == 10);
    for (int b = 0; b < N_BICHOS; b++)
        for (int f = 0; f < 2; f++)
            for (int p = 0; p < N_POSES; p++) {
                const Pose *s = f ? &BICHOS[b].fone[p] : &BICHOS[b].pose[p];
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

static void test_sessao_claude(void) {
    SessaoClaude s;
    const char *busy = "{\"pid\":6128,\"sessionId\":\"x\",\"procStart\":\"134410342623323360\",\"pidDomain\":\"win32:pc\","
                       "\"name\":\"a\\\"status\\\":\\\"busy\\\"\",\"status\":\"busy\",\"statusUpdatedAt\":1}";
    CHECK(sessao_claude_ler(busy, &s) && s.pid == 6128 && s.ocupado && s.inicio == 134410342623323360ULL);
    const char *idle = "{\"pid\":17876,\"procStart\":\"5\",\"status\":\"idle\",\"statusUpdatedAt\":9}";
    CHECK(sessao_claude_ler(idle, &s) && s.pid == 17876 && !s.ocupado && s.inicio == 5);
    CHECK(sessao_claude_ler("{\"pid\":7,\"status\":\"waiting\"}", &s) && !s.ocupado && s.inicio == 0);
    CHECK(!sessao_claude_ler("{\"pid\":7}", &s));
    CHECK(!sessao_claude_ler("{\"status\":\"busy\"}", &s));
    CHECK(!sessao_claude_ler("{\"pid\":\"7\",\"status\":\"busy\"}", &s));
    CHECK(!sessao_claude_ler("{\"pid\":0,\"status\":\"busy\"}", &s));
    CHECK(!sessao_claude_ler("", &s));
}

static RedeMsg msg_ok(void) {
    RedeMsg m = { .tipo = REDE_ESTADO, .slot = 1, .bicho = 3, .acao = RA_ANDANDO, .x_rel = 5000, .y_rel = 9000,
                  .vx = -7, .vy = 12, .seq = 41, .ts_ms = 123456 };
    return m;
}

static void test_rede_codec(void) {
    unsigned char b[REDE_TAM_MSG];
    RedeMsg m = msg_ok(), r;
    CHECK(rede_codificar(&m, b));
    CHECK(rede_decodificar(b, REDE_TAM_MSG, 9, &r));
    CHECK(r.tipo == m.tipo && r.bicho == 3 && r.acao == RA_ANDANDO && r.x_rel == 5000 && r.y_rel == 9000);
    CHECK(r.vx == -7 && r.vy == 12 && r.seq == 41 && r.ts_ms == 123456 && r.slot == 1);
    /* extremos válidos */
    m.x_rel = 0; m.y_rel = REDE_REL_MAX; m.vx = -REDE_V_MAX; m.vy = REDE_V_MAX; m.seq = 0xFFFFFFFFu;
    CHECK(rede_codificar(&m, b) && rede_decodificar(b, REDE_TAM_MSG, 9, &r) && r.vx == -REDE_V_MAX && r.seq == 0xFFFFFFFFu);
    /* o codificador também recusa lixo */
    m = msg_ok(); m.acao = RA_N; CHECK(!rede_codificar(&m, b));
    m = msg_ok(); m.slot = REDE_MAX_PEERS; CHECK(!rede_codificar(&m, b));
    m = msg_ok(); m.slot = -1; CHECK(!rede_codificar(&m, b));
    m = msg_ok(); m.x_rel = REDE_REL_MAX + 1; CHECK(!rede_codificar(&m, b));
    m = msg_ok(); m.vx = REDE_V_MAX + 1; CHECK(!rede_codificar(&m, b));
}

static void test_rede_rejeita(void) {
    unsigned char b[REDE_TAM_MSG + 1];
    RedeMsg m = msg_ok(), r;
    rede_codificar(&m, b);
    CHECK(!rede_decodificar(b, REDE_TAM_MSG - 1, 9, &r));
    CHECK(!rede_decodificar(b, REDE_TAM_MSG + 1, 9, &r));
    CHECK(!rede_decodificar(b, 0, 9, &r));
    CHECK(!rede_decodificar(NULL, REDE_TAM_MSG, 9, &r));
    unsigned char c[REDE_TAM_MSG];
    memcpy(c, b, sizeof c); c[0] = 2; CHECK(!rede_decodificar(c, sizeof c, 9, &r));      /* versão */
    memcpy(c, b, sizeof c); c[1] = REDE_N_TIPOS; CHECK(!rede_decodificar(c, sizeof c, 9, &r));
    memcpy(c, b, sizeof c); c[3] = 1; CHECK(!rede_decodificar(c, sizeof c, 9, &r));      /* reservado */
    memcpy(c, b, sizeof c); c[2] = REDE_MAX_PEERS; CHECK(!rede_decodificar(c, sizeof c, 9, &r)); /* slot fora da sala */
    memcpy(c, b, sizeof c); c[8] = 9; CHECK(!rede_decodificar(c, sizeof c, 9, &r));      /* bicho fora da lista */
    memcpy(c, b, sizeof c); c[9] = RA_N; CHECK(!rede_decodificar(c, sizeof c, 9, &r));
    memcpy(c, b, sizeof c); c[10] = 0x11; c[11] = 0x27; CHECK(!rede_decodificar(c, sizeof c, 9, &r)); /* x_rel = 10001 */
}

/* entrada hostil: nada pode quebrar, e o que passa tem que recodificar igual */
static void test_rede_fuzz(void) {
    unsigned s = 12345;
    int aceitas = 0, igual = 1;
    for (int i = 0; i < 300000; i++) {
        unsigned char b[REDE_TAM_MSG];
        for (int k = 0; k < REDE_TAM_MSG; k++) { s = s * 1664525u + 1013904223u; b[k] = (unsigned char)(s >> 24); }
        if (i % 3 == 0) { /* perto do formato válido, pra o laço também exercitar os campos */
            unsigned x = (b[10] | b[11] << 8) % 10100, y = (b[12] | b[13] << 8) % 10100;
            b[0] = REDE_VERSAO; b[2] %= 5; b[3] = 0; b[1] %= 4; b[8] %= 12; b[9] %= 10;
            b[10] = (unsigned char)x; b[11] = (unsigned char)(x >> 8); b[12] = (unsigned char)y; b[13] = (unsigned char)(y >> 8);
            b[15] = b[15] & 1 ? 0xFF : 0; b[17] = b[17] & 1 ? 0xFF : 0; b[14] %= 70; b[16] %= 70;
            if (b[15]) b[14] = (unsigned char)-b[14];
            if (b[17]) b[16] = (unsigned char)-b[16];
        }
        RedeMsg r;
        if (rede_decodificar(b, sizeof b, 9, &r)) {
            unsigned char c[REDE_TAM_MSG];
            aceitas++;
            if (!rede_codificar(&r, c) || memcmp(b, c, sizeof b) != 0) { igual = 0; break; }
        }
    }
    CHECK(aceitas > 0 && igual);
}

static void test_rede_peer(void) {
    RedePeer p;
    RedeMsg m = msg_ok();
    rede_peer_init(&p);
    m.seq = 10; CHECK(rede_peer_aceita(&p, &m, 1000));
    CHECK(!rede_peer_aceita(&p, &m, 1000));            /* repetida */
    m.seq = 9;  CHECK(!rede_peer_aceita(&p, &m, 1000)); /* velha */
    m.seq = 11; CHECK(rede_peer_aceita(&p, &m, 1000));
    /* a volta do contador de 32 bits continua valendo */
    rede_peer_init(&p);
    m.seq = 0xFFFFFFFEu; CHECK(rede_peer_aceita(&p, &m, 0));
    m.seq = 1; CHECK(rede_peer_aceita(&p, &m, 0));
    /* flood: no máximo REDE_MSG_POR_S de uma vez, depois só o que o tempo repõe */
    rede_peer_init(&p);
    int ok = 0;
    for (unsigned i = 1; i <= 200; i++) { m.seq = i; ok += rede_peer_aceita(&p, &m, 5000); }
    CHECK(ok == REDE_MSG_POR_S);
    m.seq = 1000; CHECK(!rede_peer_aceita(&p, &m, 5000));
    m.seq = 1001; CHECK(rede_peer_aceita(&p, &m, 5000 + 40)); /* 40 ms repõem ~1 ficha */
    /* descartada por taxa não adianta o seq */
    rede_peer_init(&p);
    for (unsigned i = 1; i <= REDE_MSG_POR_S + 10; i++) { m.seq = i; rede_peer_aceita(&p, &m, 0); }
    m.seq = REDE_MSG_POR_S + 1; CHECK(rede_peer_aceita(&p, &m, 1000));
}

static void test_rede_acao_do_estado(void) {
    CHECK(rede_acao_do_estado(E_TRABALHANDO) == RA_PARADO); /* revelaria o Claude em uso */
    CHECK(rede_acao_do_estado(E_OUVINDO) == RA_PARADO);     /* revelaria a música */
    CHECK(rede_acao_do_estado(E_PEGO) == RA_PEGO && rede_acao_do_estado(E_CAINDO) == RA_NO_AR);
    CHECK(rede_acao_do_estado(E_ANDANDO) == RA_ANDANDO && rede_acao_do_estado(E_DORMINDO) == RA_DORMINDO);
    for (int e = E_PARADO; e <= E_SALTO; e++) CHECK(rede_acao_do_estado((Estado)e) != RA_DANCANDO); /* dançar não sai por padrão */
}

static void test_rede_convite(void) {
    RedeConvite c;
    const char *sala = "0123456789abcdef0123456789abcdef", *seg = "fedcba9876543210fedcba9876543210";
    char u[400];
#define U(fmt, ...) snprintf(u, sizeof u, fmt, __VA_ARGS__)
    U("ws://127.0.0.1:8080/?sala=%s#%s", sala, seg);
    CHECK(rede_convite_ler(u, &c) && !c.seguro && c.porta == 8080 && strcmp(c.host, "127.0.0.1") == 0 && strcmp(c.sala, sala) == 0);
    CHECK(strcmp(c.segredo, seg) == 0 && c.chave[0] == 0xfe && c.chave[1] == 0xdc && c.chave[15] == 0x10);
    U("  wss://relay.exemplo.com/?sala=%s#%s\r\n", sala, seg);
    CHECK(rede_convite_ler(u, &c) && c.seguro && c.porta == 443 && strcmp(c.host, "relay.exemplo.com") == 0);
    U("wss://a-b.c:65535/?sala=%s#%s", sala, seg);
    CHECK(rede_convite_ler(u, &c) && c.porta == 65535);
    U("ws://localhost/?sala=%s#%s", sala, seg);
    CHECK(rede_convite_ler(u, &c) && c.porta == 80);

    /* tudo que foge do formato é recusado */
    U("ws://relay.exemplo.com/?sala=%s#%s", sala, seg);   CHECK(!rede_convite_ler(u, &c)); /* sem TLS fora da máquina */
    U("ws://192.168.0.15:8080/?sala=%s#%s", sala, seg);   CHECK(rede_convite_ler(u, &c) && c.porta == 8080);
    U("ws://10.1.2.3/?sala=%s#%s", sala, seg);            CHECK(rede_convite_ler(u, &c));
    U("ws://172.16.0.1/?sala=%s#%s", sala, seg);          CHECK(rede_convite_ler(u, &c));
    U("ws://172.31.255.254/?sala=%s#%s", sala, seg);      CHECK(rede_convite_ler(u, &c));
    U("ws://172.32.0.1/?sala=%s#%s", sala, seg);          CHECK(!rede_convite_ler(u, &c));
    U("ws://172.15.0.1/?sala=%s#%s", sala, seg);          CHECK(!rede_convite_ler(u, &c));
    U("ws://8.8.8.8/?sala=%s#%s", sala, seg);             CHECK(!rede_convite_ler(u, &c));
    U("ws://192.168.0.1.evil.com/?sala=%s#%s", sala, seg); CHECK(!rede_convite_ler(u, &c));
    U("ws://192.168.0/?sala=%s#%s", sala, seg);           CHECK(!rede_convite_ler(u, &c));
    U("ws://192.168.0.256/?sala=%s#%s", sala, seg);       CHECK(!rede_convite_ler(u, &c));
    U("ws://192.168.01.1/?sala=%s#%s", sala, seg);        CHECK(!rede_convite_ler(u, &c));
    U("http://127.0.0.1/?sala=%s#%s", sala, seg);          CHECK(!rede_convite_ler(u, &c));
    U("wss://host:0/?sala=%s#%s", sala, seg);              CHECK(!rede_convite_ler(u, &c));
    U("wss://host:65536/?sala=%s#%s", sala, seg);          CHECK(!rede_convite_ler(u, &c));
    U("wss://host:/?sala=%s#%s", sala, seg);               CHECK(!rede_convite_ler(u, &c));
    U("wss://host:123456/?sala=%s#%s", sala, seg);         CHECK(!rede_convite_ler(u, &c));
    U("wss://user@host/?sala=%s#%s", sala, seg);           CHECK(!rede_convite_ler(u, &c));
    U("wss://ho st/?sala=%s#%s", sala, seg);               CHECK(!rede_convite_ler(u, &c));
    U("wss://-host/?sala=%s#%s", sala, seg);               CHECK(!rede_convite_ler(u, &c));
    U("wss:///?sala=%s#%s", sala, seg);                    CHECK(!rede_convite_ler(u, &c));
    U("wss://host/outra?sala=%s#%s", sala, seg);           CHECK(!rede_convite_ler(u, &c));
    U("wss://host/?sala=%sXX#%s", sala, seg);              CHECK(!rede_convite_ler(u, &c));
    U("wss://host/?sala=%.31s#%s", sala, seg);             CHECK(!rede_convite_ler(u, &c));
    U("wss://host/?sala=%s", sala);                        CHECK(!rede_convite_ler(u, &c)); /* sem segredo */
    U("wss://host/?sala=%s#", sala);                       CHECK(!rede_convite_ler(u, &c));
    U("wss://host/?sala=%s#%.31s", sala, seg);             CHECK(!rede_convite_ler(u, &c));
    U("wss://host/?sala=%s#%sab", sala, seg);              CHECK(!rede_convite_ler(u, &c));
    U("wss://host/?sala=%s?%s", sala, seg);                CHECK(!rede_convite_ler(u, &c));
    U("wss://host/?sala=%s#FEDCBA9876543210FEDCBA9876543210", sala); CHECK(!rede_convite_ler(u, &c)); /* minúsculo só */
    U("wss://host/?sala=%s#fedcba987654321gfedcba9876543210", sala); CHECK(!rede_convite_ler(u, &c));
    U("wss://host/?sala=0123456789ABCDEF0123456789ABCDEF#%s", seg);  CHECK(!rede_convite_ler(u, &c));
#undef U
    CHECK(!rede_convite_ler("", &c) && !rede_convite_ler("   ", &c) && !rede_convite_ler(NULL, &c));
    char longo[500]; memset(longo, 'a', sizeof longo - 1); longo[sizeof longo - 1] = 0;
    CHECK(!rede_convite_ler(longo, &c));

    unsigned char rs[16], rg[16]; for (int i = 0; i < 16; i++) { rs[i] = (unsigned char)(i * 17); rg[i] = (unsigned char)(255 - i * 17); }
    char out[200];
    CHECK(rede_convite_montar("ws://127.0.0.1:8080", rs, rg, out, sizeof out));
    CHECK(rede_convite_ler(out, &c) && strcmp(c.sala, "00112233445566778899aabbccddeeff") == 0 && strcmp(c.segredo, "ffeeddccbbaa99887766554433221100") == 0);
    CHECK(rede_convite_montar("wss://relay.exemplo.com/", rs, rg, out, sizeof out)); /* barra final sobra */
    CHECK(!rede_convite_montar("ws://relay.exemplo.com", rs, rg, out, sizeof out));
    CHECK(!rede_convite_montar("lixo", rs, rg, out, sizeof out));
    CHECK(!rede_convite_montar("ws://127.0.0.1:8080", rs, rg, out, 20)); /* buffer curto */
}

static void test_rede_hmac(void) {
    unsigned char o[32];
    static const char *hex = "0123456789abcdef";
    char h[65];
#define HEX() for (int i = 0; i < 32; i++) { h[2 * i] = hex[o[i] >> 4]; h[2 * i + 1] = hex[o[i] & 15]; } h[64] = 0
    /* RFC 4231, casos 1 e 2 */
    unsigned char k1[20]; memset(k1, 0x0b, sizeof k1);
    rede_hmac_sha256(k1, sizeof k1, (const unsigned char *)"Hi There", 8, o); HEX();
    CHECK(strcmp(h, "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7") == 0);
    rede_hmac_sha256((const unsigned char *)"Jefe", 4, (const unsigned char *)"what do ya want for nothing?", 28, o); HEX();
    CHECK(strcmp(h, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843") == 0);
    /* RFC 4231, caso 6: chave maior que o bloco (131 bytes) */
    unsigned char k6[131]; memset(k6, 0xaa, sizeof k6);
    rede_hmac_sha256(k6, sizeof k6, (const unsigned char *)"Test Using Larger Than Block-Size Key - Hash Key First", 54, o); HEX();
    CHECK(strcmp(h, "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54") == 0);
    /* dados longos o bastante pra o preenchimento do SHA virar dois blocos */
    unsigned char dados[100]; for (int i = 0; i < 100; i++) dados[i] = (unsigned char)i;
    unsigned char a[32], b[32];
    rede_hmac_sha256(k1, sizeof k1, dados, 100, a);
    rede_hmac_sha256(k1, sizeof k1, dados, 100, b);
    CHECK(memcmp(a, b, 32) == 0);
    dados[99] ^= 1; rede_hmac_sha256(k1, sizeof k1, dados, 100, b);
    CHECK(memcmp(a, b, 32) != 0);
#undef HEX
}

static void test_rede_selo(void) {
    RedeConvite c, outra, sala2;
    const char *sala = "0123456789abcdef0123456789abcdef", *seg = "fedcba9876543210fedcba9876543210", *seg2 = "00000000000000000000000000000001";
    char u[400];
    snprintf(u, sizeof u, "ws://127.0.0.1:8080/?sala=%s#%s", sala, seg);  CHECK(rede_convite_ler(u, &c));
    snprintf(u, sizeof u, "ws://127.0.0.1:8080/?sala=%s#%s", sala, seg2); CHECK(rede_convite_ler(u, &outra));
    snprintf(u, sizeof u, "ws://127.0.0.1:8080/?sala=%s#%s", "ffffffffffffffffffffffffffffffff", seg); CHECK(rede_convite_ler(u, &sala2));

    unsigned char msg[REDE_TAM_MSG], p[REDE_TAM_PACOTE], d[REDE_TAM_MSG];
    RedeMsg m = msg_ok();
    CHECK(rede_codificar(&m, msg));
    rede_selar(&c, msg, p);
    CHECK(memcmp(p, msg, REDE_TAM_MSG) == 0);
    CHECK(rede_abrir(&c, p, sizeof p, d) && memcmp(d, msg, REDE_TAM_MSG) == 0);
    CHECK(!rede_abrir(&outra, p, sizeof p, d));  /* segredo de outro convite: o relay não tem o segredo */
    CHECK(!rede_abrir(&sala2, p, sizeof p, d));  /* mesma chave, outra sala */
    CHECK(!rede_abrir(&c, p, sizeof p - 1, d) && !rede_abrir(&c, p, sizeof p + 1, d) && !rede_abrir(&c, NULL, sizeof p, d));
    /* qualquer bit trocado, na mensagem ou no selo, derruba */
    int todos = 1;
    for (int i = 0; i < REDE_TAM_PACOTE * 8; i++) {
        unsigned char q[REDE_TAM_PACOTE];
        memcpy(q, p, sizeof q);
        q[i / 8] ^= (unsigned char)(1 << (i % 8));
        if (rede_abrir(&c, q, sizeof q, d)) todos = 0;
    }
    CHECK(todos);
}

static void test_rede_vel_bola(void) {
    CHECK(rede_vel_codificar(0, 40) == 0 && rede_vel_codificar(10, 0) == 0);
    CHECK(rede_vel_codificar(10, 40) == 4 && rede_vel_codificar(-10, 40) == -4);        /* 10 px com bola de 40 */
    CHECK(rede_vel_codificar(10, 40) == rede_vel_codificar(20, 80));                     /* mesma velocidade relativa */
    CHECK(rede_vel_codificar(1000, 40) == REDE_V_MAX && rede_vel_codificar(-1000, 40) == -REDE_V_MAX);
    for (int v = -25; v <= 25; v++) {
        float volta = rede_vel_decodificar(rede_vel_codificar((float)v, 40), 40);
        CHECK(volta - v <= 1.3f && v - volta <= 1.3f);                                   /* erro de meia unidade (d/32) */
    }
}

static int voar(Bomba *b, int alvo_x, int *acertou) {
    *acertou = 0;
    while (bomba_tick(b)) if (bomba_acertou(b, alvo_x, BOMBA_REL)) *acertou = 1;
    if (bomba_acertou(b, alvo_x, BOMBA_REL)) *acertou = 1;
    return (int)b->x;
}

static void test_bombinha(void) {
    int vx, vy;
    CHECK(!bomba_mira(10, -10, &vx, &vy));                                  /* arrasto curto cancela */
    CHECK(bomba_mira(125, -150, &vx, &vy) && vx == 25 && vy == -30);
    CHECK(bomba_mira(5000, -5000, &vx, &vy) && vx == REDE_V_MAX && vy == -REDE_V_MAX); /* teto */

    /* mesma entrada, mesma trajetória: é o que permite os dois PCs concordarem só com o tiro */
    Bomba a, b;
    int ac;
    bomba_iniciar(&a, 1500, BOMBA_REL, 25, -30, 4);
    bomba_iniciar(&b, 1500, BOMBA_REL, 25, -30, 4);
    int xa = voar(&a, 99999, &ac), xb = voar(&b, 99999, &ac);
    CHECK(xa == xb && a.ticks == b.ticks && a.fim == 1 && xa > 3000 && xa < 9500);

    /* vento empurra pro lado dele */
    bomba_iniciar(&a, 1500, BOMBA_REL, 25, -30, 10); xa = voar(&a, 99999, &ac);
    bomba_iniciar(&b, 1500, BOMBA_REL, 25, -30, -10); xb = voar(&b, 99999, &ac);
    CHECK(xa > xb + 500);

    /* acerta quem está onde ela cai; erra quem está longe */
    bomba_iniciar(&a, 1500, BOMBA_REL, 25, -30, 0);
    int pouso = voar(&a, 99999, &ac);
    bomba_iniciar(&a, 1500, BOMBA_REL, 25, -30, 0); voar(&a, pouso, &ac); CHECK(ac);
    bomba_iniciar(&a, 1500, BOMBA_REL, 25, -30, 0); voar(&a, pouso + 3000, &ac); CHECK(!ac);
    bomba_iniciar(&a, 1500, BOMBA_REL, 25, -30, 0); voar(&a, pouso - 3000, &ac); CHECK(!ac);

    /* sai pela lateral e para; nunca voa pra sempre */
    bomba_iniciar(&a, 9000, BOMBA_REL, 64, -64, 10); voar(&a, 5000, &ac);
    CHECK(a.fim != 0 && a.ticks < 300);
    bomba_iniciar(&a, 5000, BOMBA_REL, 0, -64, 0); voar(&a, 5000, &ac); CHECK(a.fim == 1); /* pra cima: cai de volta */
    bomba_iniciar(&a, 5000, BOMBA_REL, 0, 0, 99); CHECK(a.vento == BOMBA_VENTO_MAX);        /* vento fora do limite é cortado */
    rnd_fixo(0); CHECK(bomba_vento_sortear(rnd_seq) == -BOMBA_VENTO_MAX);
    rnd_fixo(20); CHECK(bomba_vento_sortear(rnd_seq) == BOMBA_VENTO_MAX);

    /* robô sem erro cai em cima do alvo, com e sem vento, pros dois lados */
    int casos[][3] = { { 1500, 6000, 0 }, { 8500, 3000, 0 }, { 2000, 8000, 7 }, { 7000, 2500, -8 }, { 5000, 8500, 10 }, { 4000, 1500, -10 } };
    for (size_t i = 0; i < sizeof casos / sizeof *casos; i++) {
        int bx, by, ac2;
        rnd_fixo(0);
        bot_mirar(casos[i][0], casos[i][1], casos[i][2], 0, rnd_seq, &bx, &by);
        bomba_iniciar(&a, casos[i][0], BOMBA_REL, bx, by, casos[i][2]);
        voar(&a, casos[i][1], &ac2);
        CHECK(ac2);
    }
    /* com erro a mira varia, mas fica dentro da faixa */
    int menor = 99, maior = -99;
    for (unsigned v = 0; v < 7; v++) {
        int bx, by;
        rnd_fixo(v);
        bot_mirar(1500, 6000, 0, 3, rnd_seq, &bx, &by);
        if (bx < menor) menor = bx;
        if (bx > maior) maior = bx;
        CHECK(bx >= -REDE_V_MAX && bx <= REDE_V_MAX && by == -24);
    }
    CHECK(maior - menor == 6);

    /* turnos */
    Jogo j;
    memset(&j, 0, sizeof j);
    CHECK(!jogo_posso_atirar(&j, 0) && !jogo_aceita_tiro(&j, 0, 0)); /* desligado: nada entra nem sai */
    jogo_iniciar(&j);
    CHECK(jogo_posso_atirar(&j, 1000));
    jogo_atirei(&j, 1000);
    CHECK(!jogo_posso_atirar(&j, 1500));                              /* espera o colega */
    CHECK(jogo_posso_atirar(&j, 1000 + JOGO_ESPERA_MS));              /* ele sumiu: libera */
    CHECK(jogo_aceita_tiro(&j, 1, 2000) && jogo_posso_atirar(&j, 2000));
    CHECK(!jogo_aceita_tiro(&j, 1, 9000));                            /* o mesmo colega não atira duas vezes seguidas */
    CHECK(jogo_aceita_tiro(&j, 2, 2100));                             /* outro colega pode */
    CHECK(jogo_aceita_tiro(&j, 1, 20000 - 0) == 0);                   /* ainda não é a vez dele de novo */
    jogo_atirei(&j, 20000);
    CHECK(jogo_aceita_tiro(&j, 1, 20100) == 1);                       /* 18 s depois do último dele: ok */
    jogo_atirei(&j, 20200);
    CHECK(!jogo_aceita_tiro(&j, 1, 20300));                           /* rajada: abaixo do intervalo mínimo */
    CHECK(jogo_aceita_tiro(&j, 1, 20100 + JOGO_MIN_ENTRE_TIROS_MS + 1));
    CHECK(!jogo_aceita_tiro(&j, -1, 99999) && !jogo_aceita_tiro(&j, REDE_MAX_PEERS, 99999));
    jogo_colega_mudou(&j, 1);                                         /* saiu e voltou: vale de novo na hora */
    CHECK(jogo_aceita_tiro(&j, 1, 20100 + JOGO_MIN_ENTRE_TIROS_MS + 2));
    jogo_colega_mudou(&j, -1); jogo_colega_mudou(&j, 99);             /* slot ruim não faz nada */

    /* mensagem de tiro no formato da rede */
    RedeMsg m = { .tipo = REDE_TIRO, .slot = 1, .bicho = 0, .acao = 20, .x_rel = 3000, .y_rel = 10000, .vx = 25, .vy = -30, .seq = 5, .ts_ms = 7 }, r;
    unsigned char buf[REDE_TAM_MSG];
    CHECK(rede_codificar(&m, buf) && rede_decodificar(buf, sizeof buf, 9, &r) && r.tipo == REDE_TIRO && r.acao == 20 && r.vx == 25 && r.vy == -30);
    m.acao = REDE_ACAO_TIRO_N; CHECK(!rede_codificar(&m, buf));        /* vento fora da faixa */
    m.tipo = REDE_ESTADO; m.acao = RA_N; CHECK(!rede_codificar(&m, buf)); /* a regra larga é só do tiro */
}

static void hex20(const unsigned char *h, char out[41]) {
    for (int i = 0; i < 20; i++) sprintf(out + 2 * i, "%02x", h[i]);
}

static void test_ws_embutido(void) {
    unsigned char h[20];
    char hx[41];
    rede_sha1((const unsigned char *)"", 0, h); hex20(h, hx);
    CHECK(strcmp(hx, "da39a3ee5e6b4b0d3255bfef95601890afd80709") == 0);
    rede_sha1((const unsigned char *)"abc", 3, h); hex20(h, hx);
    CHECK(strcmp(hx, "a9993e364706816aba3e25717850c26c9cd0d89d") == 0);
    const char *longo = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"; /* vetor do FIPS 180: 56 bytes */
    rede_sha1((const unsigned char *)longo, strlen(longo), h); hex20(h, hx);
    CHECK(strcmp(hx, "84983e441c3bd26ebaae4aa1f95129e5e54670f1") == 0);
    unsigned char a64[64]; memset(a64, 'a', 64);
    rede_sha1(a64, 56, h); hex20(h, hx); /* 56: pad precisa de dois blocos */
    CHECK(strcmp(hx, "c2db330f6083854c99d4b5bfb6e8f29f201be699") == 0);

    char ac[29];
    rede_ws_aceite("dGhlIHNhbXBsZSBub25jZQ==", ac);
    CHECK(strcmp(ac, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") == 0);

    const char *sala = "0123456789abcdef0123456789abcdef";
    char req[600], chave[25];
    const char *bom = "GET /?sala=0123456789abcdef0123456789abcdef HTTP/1.1\r\nHost: 192.168.0.2:50000\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                      "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n";
    CHECK(rede_ws_pedido(bom, strlen(bom), sala, chave) && strcmp(chave, "dGhlIHNhbXBsZSBub25jZQ==") == 0);
    snprintf(req, sizeof req, "%s", bom);
    CHECK(!rede_ws_pedido(req, strlen(req), "ffffffffffffffffffffffffffffffff", chave));            /* outra sala */
    const char *ruins[] = {
        "GET /?sala=0123456789abcdef0123456789abcdef HTTP/1.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n", /* sem versão */
        "GET /?sala=0123456789abcdef0123456789abcdef HTTP/1.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\n\r\n",                 /* sem chave */
        "GET /?sala=0123456789abcdef0123456789abcdef HTTP/1.1\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n", /* sem upgrade */
        "GET /?sala=0123456789abcdef0123456789abcdef HTTP/1.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: curta\r\nSec-WebSocket-Version: 13\r\n\r\n",
        "GET /x?sala=0123456789abcdef0123456789abcdef HTTP/1.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n",
        "POST /?sala=0123456789abcdef0123456789abcdef HTTP/1.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n",
        "GET /?sala=0123456789abcdef0123456789abcdef HTTP/1.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 8\r\n\r\n",
        "", "GET", "\r\n\r\n",
    };
    for (size_t i = 0; i < sizeof ruins / sizeof *ruins; i++) CHECK(!rede_ws_pedido(ruins[i], strlen(ruins[i]), sala, chave));
    CHECK(!rede_ws_pedido(bom, 10, sala, chave));                                                    /* cortado */

    /* quadros do cliente */
    RedeWsQuadro q;
    unsigned char f[6 + 38] = { 0x82, 0x80 | 38, 1, 2, 3, 4 };
    CHECK(rede_ws_cabecalho(f, 1, &q) == 0 && rede_ws_cabecalho(f, 5, &q) == 0);
    CHECK(rede_ws_cabecalho(f, sizeof f, &q) == 6 && q.op == REDE_WS_BIN && q.len == 38 && q.mascara[3] == 4);
    f[0] = 0x02; CHECK(rede_ws_cabecalho(f, sizeof f, &q) == -1);   /* fragmento */
    f[0] = 0xC2; CHECK(rede_ws_cabecalho(f, sizeof f, &q) == -1);   /* RSV1 */
    f[0] = 0x81; CHECK(rede_ws_cabecalho(f, sizeof f, &q) == -1);   /* texto */
    f[0] = 0x82; f[1] = 38;   CHECK(rede_ws_cabecalho(f, sizeof f, &q) == -1); /* sem máscara */
    f[1] = 0x80 | 126;        CHECK(rede_ws_cabecalho(f, sizeof f, &q) == -1); /* tamanho estendido */
    f[1] = 0x80 | 127;        CHECK(rede_ws_cabecalho(f, sizeof f, &q) == -1);
    f[0] = 0x88; f[1] = 0x80; CHECK(rede_ws_cabecalho(f, sizeof f, &q) == 6 && q.op == REDE_WS_FECHAR && q.len == 0);
    f[0] = 0x89;              CHECK(rede_ws_cabecalho(f, sizeof f, &q) == 6 && q.op == REDE_WS_PING);
    f[0] = 0x83;              CHECK(rede_ws_cabecalho(f, sizeof f, &q) == -1); /* op reservado */

    unsigned char dados[5] = { 'o', 'l', 'a', '!', 'x' }, m[4] = { 9, 8, 7, 6 };
    rede_ws_desmascarar(dados, 5, m); rede_ws_desmascarar(dados, 5, m);
    CHECK(memcmp(dados, "ola!x", 5) == 0);
    unsigned char o[130];
    CHECK(rede_ws_quadro_servidor(REDE_WS_BIN, dados, 5, o) == 7 && o[0] == 0x82 && o[1] == 5 && memcmp(o + 2, "ola!x", 5) == 0);
    CHECK(rede_ws_quadro_servidor(REDE_WS_PONG, NULL, 0, o) == 2 && o[0] == 0x8A && o[1] == 0);

    CHECK(rede_ip_privado(0xC0A86415u) && rede_ip_privado(0x0A000001u) && rede_ip_privado(0xAC100001u) && rede_ip_privado(0xAC1FFFFFu) && rede_ip_privado(0x7F000001u));
    CHECK(!rede_ip_privado(0xAC200001u) && !rede_ip_privado(0xAC0FFFFFu) && !rede_ip_privado(0x08080808u) && !rede_ip_privado(0xC0A70001u) && !rede_ip_privado(0));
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
    test_visita_ao_amigo();
    test_ws_embutido();
    test_bombinha();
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
    test_pensar_aviso();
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
    test_volei_pega_com_as_maos_em_vez_de_chutar();
    test_volei_joga_pro_alto_e_um_pouco_pra_frente();
    test_volei_corre_salta_e_saca_pra_frente();
    test_volei_cansa_depois_de_alguns_saques();
    test_volei_bicho_de_lado_tambem_acerta();
    test_volei_largado_no_meio_a_bola_cai();
    test_volei_bola_tomada_ou_desligada();
    test_volei_clique_e_sono_no_ar();
    test_volei_bate_na_parede_sem_travar();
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
    test_versao();
    test_tabua_prende_o_pet();
    test_puxao_rapido_derruba();
    test_plat_usuario_vira_chao();
    test_plat_usuario_leva_o_pet();
    test_cacos_quebrar();
    test_caco_cai_pousa_e_some();
    test_caco_chao_sumiu_e_parede();
    test_cacos_pool_troca_os_mais_antigos();
    test_bichos();
    test_sessao_claude();
    test_rede_codec();
    test_rede_rejeita();
    test_rede_fuzz();
    test_rede_peer();
    test_rede_convite();
    test_rede_acao_do_estado();
    test_rede_hmac();
    test_rede_selo();
    test_rede_vel_bola();
    printf("%d/%d checks ok\n", total - falhas, total);
    return falhas ? 1 : 0;
}

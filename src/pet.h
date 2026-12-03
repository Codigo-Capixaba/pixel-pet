#ifndef PET_H
#define PET_H

typedef struct { int l, t, r, b; } Ret;

typedef enum {
    E_PARADO, E_ANDANDO, E_SENTADO, E_DORMINDO, E_PEGO, E_CAINDO, E_POUSO,
    E_PENSANDO, E_PULO, E_ACENO, E_TRABALHANDO
} Estado;

/* x,y = canto superior esquerdo do corpo na tela; w,h = tamanho do corpo já escalado. */
typedef struct {
    float x, y, vy;
    int w, h, dir;
    Estado est;
    int ticks, tempo_estado, duracao;
    int trabalhando;
} Pet;

#define GRAVIDADE   0.8f
#define VY_MAX      18.0f
#define VEL_ANDAR   2.0f

/* janelas em ordem z (de cima para baixo), como EnumWindows entrega. Retorna o y do chão. */
int  superficie_abaixo(int x_centro, int y_pes, const Ret *janelas, int n, Ret area);

void pet_init(Pet *p, int w, int h, float x, float y);
void pet_tick(Pet *p, int chao_y, Ret area, unsigned (*rnd)(void));
void pet_decidir(Pet *p, unsigned (*rnd)(void)); /* timer lento: próxima ação quando parado */
void pet_clique(Pet *p, unsigned (*rnd)(void));
void pet_pegar(Pet *p);
void pet_soltar(Pet *p, Ret area);
void pet_dormir(Pet *p);
void pet_acordar(Pet *p);
void pet_set_trabalhando(Pet *p, int ativo);
int  pet_precisa_timer(const Pet *p); /* 0 = pode parar o timer rápido */

#endif

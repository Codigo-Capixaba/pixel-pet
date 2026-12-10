#ifndef PET_INTERNO_H
#define PET_INTERNO_H

/* Só entre pet.c e cenas.c: o resto do programa usa pet.h. */
#include "pet.h"

/* de pet.c */
extern const signed char DIR16[16][2];
void mudar(Pet *p, Estado e, int duracao);
void voltar_ao_normal(Pet *p);
void voo_descer(Pet *p);
void soltar_da_parede(Pet *p);
void raio_inicio(Pet *p, const Telas *t, unsigned (*rnd)(void));
int px_de(const Pet *p);
float suave(float u);
unsigned misturar(unsigned x);

/* de cenas.c: luta, Wakanda e martelo */
int luta_comecar(Pet *p, const Telas *t, unsigned (*rnd)(void));
void luta_tick(Pet *p);
int wakanda_comecar(Pet *p, const Telas *t, unsigned (*rnd)(void));
void wakanda_tick(Pet *p);
int martelo_comecar(Pet *p, const Telas *t, unsigned (*rnd)(void));
void martelo_tick(Pet *p);
int mt_rapida(int fase);

#endif

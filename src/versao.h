#ifndef VERSAO_H
#define VERSAO_H

/* build local = "dev": nunca se atualiza; release = a tag, ex. "v1.6.0" */
#ifndef VERSAO
#define VERSAO dev
#endif
#define VERSAO_TXT_(x) #x
#define VERSAO_TXT(x) VERSAO_TXT_(x)
#define VERSAO_ATUAL VERSAO_TXT(VERSAO)

int versao_ler(const char *s, int v[3]);                 /* "vA.B.C" exato; 0 se não for */
int versao_mais_nova(const char *atual, const char *outra); /* 1 só se as duas forem vA.B.C e outra > atual */
int json_tag(const char *json, char *out, int max);      /* valor de "tag_name"; 0 se faltar */
int sha_hex(const char *txt, unsigned char out[32]);     /* 64 dígitos hex no começo (espaços antes ok) */

#endif

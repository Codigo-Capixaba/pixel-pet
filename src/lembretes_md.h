/* Lembretes do usuário: lembretes.md, que ele escreve à mão e o pet só lê. Uma linha por lembrete:
       - [ ] 2026-12-08 10:00 — texto     com hora: avisa na hora
       - [ ] 2026-12-08 — texto           só a data: avisa no começo do dia (a partir de LEMBRETE_INI)
       - [ ] texto                        sem data: nunca avisa
       - [x] ...                          feito
   Lógica pura (testada em tests/test_pet.c); lembretes_tela.c lê o arquivo e põe na fila dos avisos. */
#ifndef LEMBRETES_MD_H
#define LEMBRETES_MD_H

#define LMD_TEXTO       200 /* caracteres do texto de um lembrete */
#define LMD_MAX         256 /* lembretes lidos do arquivo */
#define LMD_ARQ_MAX     (64 * 1024)
#define LEMBRETE_INI    (6 * 60) /* minutos do dia */
#define LEMBRETE_LINHAS 3
#define LEMBRETE_TITULO 40

typedef struct {
    int feito;     /* [x] */
    long long dia; /* dias civis; -1 = sem data */
    int hora;      /* minutos do dia; -1 = sem hora */
    char texto[LMD_TEXTO * 4 + 4];
} LembreteMd;

/* as linhas "- [ ]" / "- [x]" (também * e +, recuo e [X]); a data e a hora só valem logo depois da caixa, separadas
   do texto por branco, "—", "–", "-" ou ":". Devolve quantos (grava até max) */
int  lmd_ler(const char *txt, LembreteMd *l, int max);
/* o "já avisei" de um lembrete (dia, hora e texto), guardado fora do arquivo */
unsigned lmd_chave(const LembreteMd *l);
/* os pendentes com data que já chegaram e não estão em avisados, pela data e hora. Devolve o total (grava até max
   índices) */
int  lmd_devidos(const LembreteMd *l, int n, long long hoje, int agora_min, const unsigned *avisados, int na, int *idx,
                 int max);
/* até LEMBRETE_LINHAS linhas ("Lembrete das 10:00: T", "Lembrete de hoje: T", "Lembrete de 05/12 às 10:00: T");
   com mais, as primeiras e "+N lembretes" */
void texto_lmd_aviso(const LembreteMd *l, const int *idx, int n, long long hoje, char *out, int max);

#endif

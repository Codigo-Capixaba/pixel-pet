/* Versículos do dia: versiculos.txt, do usuário (o pet só lê); sem nenhum lá, os do biblia.h.
   UTF-8 (BOM opcional), LF ou CRLF; linha que começa com '#' é comentário; em branco é pulada. Um versículo por
   linha: "<texto> — <Livro> <cap>:<vers>" (travessão U+2014 com um espaço de cada lado; o último da linha separa a
   referência, que fica numa linha própria no balão). Pulada: sem o travessão, texto vazio, referência sem livro ou
   sem "<cap>:<vers>" (aceita "3:16", "3:16-18", "13:4–7", "23:1,4"), UTF-8 inválido ou mais de VERS_MAX caracteres
   no balão. O texto vai como está no arquivo (só os brancos das pontas da linha saem).
   Lógica pura (testada em tests/test_pet.c); versiculos_tela.c lê o arquivo e põe na fila dos avisos. */
#ifndef VERSICULOS_H
#define VERSICULOS_H

#include "avisos.h"

#define VERS_POR_DIA   10
#define VERS_INI       (8 * 3600)  /* janela do dia, em segundos: das 08:00 às 18:00 */
#define VERS_FIM       (18 * 3600)
#define VERS_ESPACO_S  1800        /* no mínimo 30 min entre um e outro */
#define VERS_REUNIAO_S 3600        /* esperando uma reunião acabar: sai da fila com 1 h de atraso */
#define VERS_ATRASO_S  7200        /* qualquer outra espera (o usuário longe do PC): 2 h */
#define VERS_MAX       320         /* caracteres no balão: texto, quebra e referência */
/* "<texto>\n<referência>" da linha que começa em linha (até o fim dela); out pode ser NULL. 1 = linha boa */
int  versiculo_texto(const char *linha, char *out, int max);
/* o começo (deslocamento em bytes a partir de txt) de cada linha boa, até max; devolve quantas gravou */
int  ler_versiculos(const char *txt, int *ini, int max);
unsigned hash_texto(const char *s, int n); /* FNV-1a de 32 bits: o arquivo mudou? */
/* os horários do dia (segundos do dia, em ordem): VERS_POR_DIA sorteados em [VERS_INI, VERS_FIM), com pelo menos
   VERS_ESPACO_S entre eles. inicio = segundos do dia em que a agenda foi feita: depois de VERS_INI, só o resto da
   janela, com round(VERS_POR_DIA x fração que sobrou) horários. Mesma semente e inicio = mesma agenda. Devolve
   quantos (até max) */
int  versiculos_agenda(unsigned semente, int inicio, int *out, int max);
void embaralhar(unsigned semente, int *v, int n); /* v = uma permutação de 0..n-1 (Fisher-Yates) */
/* ordem sem repetição: a permutação sai da semente (só ela, a posição e o último vão pro versiculos.ini) */
typedef struct { unsigned hash, semente; int n, pos, ultimo; } OrdemVers;
/* confere a ordem salva com o arquivo (hash e quantidade): diferente, recomeça com a semente nova. Monta ordem[]
   (n índices). 1 = recomeçou */
int  versiculos_ordem(OrdemVers *o, unsigned hash, int n, unsigned semente_nova, int *ordem);
/* o índice (no arquivo) do próximo, sem avançar; a lista acabou: embaralha de novo, sem começar pelo último que
   apareceu. -1 = arquivo sem versículos */
int  versiculo_da_vez(OrdemVers *o, int *ordem);
/* o versículo apareceu: vira o último e, se era o da vez, a posição anda (mostrar o último de novo não anda) */
void versiculo_mostrado(OrdemVers *o, const int *ordem, int indice);
/* o versículo da agenda (devido em `devido`) que ainda espera na fila sai: de noite, preso numa reunião com
   VERS_REUNIAO_S de atraso ou com VERS_ATRASO_S de atraso por qualquer motivo */
int  versiculo_vencido(long long devido, long long agora, const CtxAviso *c);

#endif

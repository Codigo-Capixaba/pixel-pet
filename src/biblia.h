/* Versículos que vêm com o pet: src/biblia.bin, da Bíblia Livre (CC BY 3.0 BR), montado e comprimido por
   tools/gerar_biblia.py. Usados quando o usuário não escreveu nenhum no versiculos.txt. */
#ifndef BIBLIA_H
#define BIBLIA_H

#define BIBLIA_GRUPOS 3 /* conhecidos; sabedoria, evangelhos e cartas; resto da Bíblia */

/* O pos-ésimo sorteado: a cada 10, saem 5, 4 e 1 de cada grupo, sem repetir até acabar o grupo. Só a semente e a
   posição precisam ser guardadas. tam = quantos há em cada grupo (> 0). Devolve o índice dentro de *grupo, ou -1 */
int biblia_vez(unsigned semente, int pos, const int *tam, int *grupo);
/* "<texto>\n<referência>" do pos-ésimo; descomprime, copia e solta tudo. 0 = não deu */
int biblia_versiculo(unsigned semente, int pos, char *out, int max);
char *biblia_abrir(void); /* as linhas "<grupo><texto> — <referência>"; NULL = falhou; quem chama dá free */

#endif

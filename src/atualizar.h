#ifndef ATUALIZAR_H
#define ATUALIZAR_H

#include <windows.h>

/* Confere as releases do GitHub numa thread (1 min depois de abrir, depois 1x por dia) e deixa o exe
   novo baixado e conferido (SHA-256) ao lado do atual. Build "dev" não faz nada. */
void atualizacao_iniciar(void);
int  atualizacao_pronta(void);
/* põe o novo no lugar do atual (o em uso vira .old); devolve o caminho a abrir, ou NULL */
const WCHAR *atualizacao_trocar(void);
void atualizacao_desfazer(void); /* não conseguiu abrir o novo: volta o atual */

#endif

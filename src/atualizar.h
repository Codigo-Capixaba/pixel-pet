#ifndef ATUALIZAR_H
#define ATUALIZAR_H

#include <windows.h>

/* Confere as releases do GitHub numa thread (1 min depois de abrir, depois de 2 em 2 h) e deixa o exe
   novo baixado e conferido (SHA-256) ao lado do atual. Build "dev" não faz nada. */
void atualizacao_iniciar(void);
/* Busca agora, a pedido do menu (1 = começou; 0 = já pronta ou ocupada; -1 = build dev). */
int  atualizacao_buscar(void);
int  atualizacao_buscando(void);
/* Resultado da busca manual, uma vez só: 0 nada ainda, 1 já na mais nova, 2 não deu, 3 achou e baixou. */
int  atualizacao_resultado(void);
int  atualizacao_pronta(void);
const char *atualizacao_versao(void); /* tag da pronta ("v1.7.0"); NULL se não há */
/* põe o novo no lugar do atual (o em uso vira .old); devolve o caminho a abrir, ou NULL */
const WCHAR *atualizacao_trocar(void);
void atualizacao_desfazer(void); /* não conseguiu abrir o novo: volta o atual */

#endif

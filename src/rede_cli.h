#ifndef REDE_CLI_H
#define REDE_CLI_H

#include <windows.h>
#include "rede.h"

typedef enum { REDE_EV_DADO, REDE_EV_ENTROU, REDE_EV_SAIU, REDE_EV_BEMVINDO, REDE_EV_CAIU } RedeEvTipo;
typedef struct { int tipo, slot; unsigned char pacote[REDE_TAM_PACOTE]; } RedeEvento;

/* Conecta numa thread própria; os eventos vão pra uma fila e a janela recebe `aviso` quando ela deixa de estar vazia. */
int  rede_cli_conectar(const RedeConvite *c, HWND janela, UINT aviso);
void rede_cli_fechar(void);
int  rede_cli_ativa(void);
void rede_cli_enviar(const unsigned char pacote[REDE_TAM_PACOTE]); /* já selado */
int  rede_cli_ler(RedeEvento *ev); /* 0 se a fila está vazia */

#endif

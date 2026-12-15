/* Roda um programa de linha de comando escondido, numa thread: entrada no stdin, saída inteira de volta numa mensagem. O
   processo e o que ele abrir vivem num Job: passou do tempo, ou o pet fechou, morre tudo junto. */
#ifndef CLI_PROC_H
#define CLI_PROC_H

#include <windows.h>

enum { CLI_PERGUNTA, CLI_EMAIL, N_CLI };
#define CLI_SAIDA_MAX (512 * 1024)

typedef struct { int canal, ok; char saida[]; } CliRes; /* ok = saiu com 0 dentro do tempo */

/* um por canal. env = "NOME=valor" a mais, no formato do ag_ambiente, no lugar dos que já existirem; NULL = nenhum.
   erro = texto que, se aparecer na saída (aí com a de erro junto), dá só mais uns segundos ao programa; NULL = não olha. O resultado chega por PostMessage(h, msg, canal, (LPARAM)CliRes *, ou NULL sem memória), com o
   canal no wParam; quem recebe chama cli_liberar e dá free. 0 = não começou */
int cli_rodar(int canal, HWND h, UINT msg, const WCHAR *exe, const char *cmd, const char *entrada, const WCHAR *pasta,
             const char *env, const char *erro, int limite_s);
int cli_ocupado(int canal); /* até o cli_liberar, pra um pedido novo não passar na frente do resultado do anterior */
void cli_liberar(int canal);
/* o exe do motor (AgMotor): o do config, se houver (só ele vale), senão a pasta do instalador, as do PATH e a do npm
   dentro delas. 0 = não achou */
int cli_achar(int motor, const WCHAR *config, WCHAR *out);

#endif

/* Agente de IA: perguntas e resumo de e-mail pelo Claude Code que a pessoa já tem instalado (claude -p). Aqui só a
   lógica pura, testada: linha de comando, prompts e leitura da resposta. cli_proc.c roda o processo e agente_tela.c
   liga tudo no pet. Textos em UTF-8. */
#ifndef AGENTE_H
#define AGENTE_H

#define AG_PERGUNTA  1000        /* caracteres */
#define AG_CORPO     4096        /* bytes do corpo de um e-mail que vão pro resumo */
#define AG_RESPOSTA  16384       /* bytes */
#define AG_BALAO     420         /* caracteres no balão; mais que isso abre no clique */
#define AG_RESUMO    120         /* caracteres */
#define AG_CMD       16384

/* junta um argumento com as aspas e barras que o CommandLineToArgvW desfaz; 0 = não coube */
int ag_arg(char *cmd, int *n, int max, const char *arg);

typedef struct {
    const char *exe, *modelo;
    const char *nome;    /* da IA, no prompt das perguntas */
    const char *pastas;  /* "a;b": o que a pergunta pode ler; vazio = nenhuma ferramenta */
    const char *retomar; /* id da sessão de hoje; NULL = nova */
} AgCmd;
int ag_cmd_pergunta(const AgCmd *c, char *cmd, int max);
int ag_cmd_email(const AgCmd *c, char *cmd, int max); /* sem ferramenta nenhuma e sem gravar a sessão */

/* a pergunta com a data e a hora de agora na frente ("me lembra amanhã") */
int ag_entrada_pergunta(const char *pergunta, long long agora, char *out, int max);
/* o e-mail entre marcadores de dados; marcador dentro do texto é desfeito */
int ag_entrada_email(const char *de, const char *assunto, const char *corpo, char *out, int max);

typedef struct {
    char texto[AG_RESPOSTA];
    char sessao[40];
    char lembrete[900]; /* linha pronta pro lembretes.md; vazia = não pediu ou veio torto */
} AgResposta;
/* saida = o JSON do claude -p --output-format json; 0 = erro, ou fora do combinado */
int ag_ler_pergunta(const char *saida, AgResposta *r);
int ag_ler_resumo(const char *saida, char *out, int max); /* uma linha, até AG_RESUMO caracteres */

int ag_sessao_valida(const char *id); /* UUID */
/* o cwd do registro de sessões é a pasta do agente: foi o pet que abriu, não conta como o Claude trabalhando */
int ag_sessao_do_pet(const char *json, const char *pasta);

#endif

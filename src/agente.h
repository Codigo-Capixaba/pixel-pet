/* Agente de IA: perguntas e resumo de e-mail pelo Claude Code que a pessoa já tem instalado (claude -p); as perguntas
   também pelo OpenCode (opencode run) ou pelo Codex (codex exec). Aqui só a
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

typedef enum { AG_CLAUDE, AG_OPENCODE, AG_CODEX, N_AG_MOTOR } AgMotor;
extern const char *const AG_ID[N_AG_MOTOR], *const AG_NOME[N_AG_MOTOR]; /* no config.ini; na tela */
AgMotor ag_motor(const char *id); /* o que não existe vira o Claude */

typedef struct {
    AgMotor motor;
    const char *exe, *modelo; /* modelo vazio = o padrão do motor (menos no Claude) */
    const char *nome;    /* da IA, no prompt das perguntas */
    const char *pastas;  /* "a;b": o que a pergunta pode ler; vazio = nenhuma ferramenta. Só no Claude */
    const char *retomar; /* id da sessão de hoje; NULL = nova */
    const char *esquema; /* Codex: o arquivo com o ag_esquema() */
} AgCmd;
int ag_cmd_pergunta(const AgCmd *c, char *cmd, int max);
int ag_cmd_email(const AgCmd *c, char *cmd, int max); /* sem ferramenta nenhuma e sem gravar a sessão */

const char *ag_esquema(void);
/* "NOME=valor" a mais no ambiente do motor, cada um com o seu \0 e um \0 no fim; config = pasta vazia no lugar da
   configuração da pessoa. 0 = não coube */
int ag_ambiente(AgMotor m, const char *nome, const char *config, char *out, int max);

/* a pergunta com a data e a hora de agora na frente ("me lembra amanhã") */
int ag_entrada_pergunta(const char *pergunta, long long agora, char *out, int max);
/* o e-mail entre marcadores de dados; marcador dentro do texto é desfeito */
int ag_entrada_email(const char *de, const char *assunto, const char *corpo, char *out, int max);

typedef struct {
    char texto[AG_RESPOSTA];
    char sessao[64];
    char lembrete[900]; /* linha pronta pro lembretes.md; vazia = não pediu ou veio torto */
} AgResposta;
/* saida = o JSON do claude -p, ou os eventos do opencode e do codex, um por linha; 0 = erro, ou fora do combinado */
int ag_ler_pergunta(AgMotor m, const char *saida, AgResposta *r);
/* o motivo da falha, se o motor contou (limite do plano, login); 0 = não contou */
int ag_ler_erro(AgMotor m, const char *saida, char *out, int max);
/* sinal de que o motor vai ficar tentando de novo até acabar o tempo; NULL = não tem */
const char *ag_sinal_de_erro(AgMotor m);
int ag_ler_resumo(const char *saida, char *out, int max); /* uma linha, até AG_RESUMO caracteres */

int ag_sessao_valida(AgMotor m, const char *id); /* UUID; no OpenCode, ses_ e letras */
/* o cwd do registro de sessões é a pasta do agente: foi o pet que abriu, não conta como o Claude trabalhando */
int ag_sessao_do_pet(const char *json, const char *pasta);

#endif

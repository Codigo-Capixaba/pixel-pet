/* Reuniões e e-mails do Outlook: estágios e textos dos avisos. Lógica pura (testada em tests/test_pet.c);
   outlook_net.c lê o Outlook e outlook_tela.c põe na fila. */
#ifndef OUTLOOK_H
#define OUTLOOK_H

#include "avisos.h"

#define ESTAGIO_60 1 /* [início-3600, início-180) */
#define ESTAGIO_3  2 /* [início-180, início) */
#define ESTAGIO_0  4 /* [início, início+300) */
#define REUNIAO_ASSUNTO 60 /* caracteres no balão */
typedef struct { long long inicio, fim; char assunto[192]; } Reuniao; /* s, no relógio dos avisos */
/* o estágio a avisar agora (0 = nenhum): só o mais recente cuja janela contém agora; os anteriores entram em
   feitos sem aviso (pet aberto em T-2 min: só "Em 2 min", e a de 1 h fica marcada). Marca o devolvido em feitos */
int  estagio_reuniao(long long inicio, long long agora, int *feitos);
/* "Reunião em 1h: X às 10:30" (ou "em N min"), "Em 3 min: X", "Começou: X"; várias do mesmo estágio, uma por linha */
void texto_reuniao(int estagio, const Reuniao *r, int n, long long agora, char *out, int max);
int  reuniao_agora(const Reuniao *r, int n, long long agora); /* alguma em [início, fim) */

#define EMAIL_MAX   180 /* caracteres no balão */
#define EMAIL_NOME  40
#define EMAIL_ICONE "\xf0\x9f\x93\xa7" /* 📧 */
/* "📧 <Nome>: <texto>", até EMAIL_MAX caracteres (nome até EMAIL_NOME); quebras viram espaço */
void texto_email(const char *nome, const char *texto, char *out, int max);
/* "3 e-mails novos: A, B e C" / "5 e-mails novos: A, B e mais 3" (nomes = os 3 primeiros) */
void texto_emails_grupo(const char nomes[][AVISO_NOME], int n, char *out, int max);
/* lista = pedaços do nome ou do endereço, separados por vírgula; maiúscula e minúscula dão na mesma */
int  remetente_ignorado(const char *nome, const char *endereco, const char *lista);

#endif

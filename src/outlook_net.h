/* Leitura do Outlook clássico por COM, numa thread própria. Só leitura: nunca abre o Outlook, nem envia, move, marca
   ou apaga. Do e-mail saem o remetente e o assunto e, só com o resumo ligado, o começo do texto; nada é gravado em disco. */
#ifndef OUTLOOK_NET_H
#define OUTLOOK_NET_H

#include <windows.h>
#include <oaidl.h>
#include "outlook.h"

enum { OUTLOOK_AGENDA = 1, OUTLOOK_EMAILS = 2, OUTLOOK_CORPO = 4 }; /* CORPO: só com o resumo de e-mail ligado */
#define OUTLOOK_REUNIOES 64
#define OUTLOOK_IGNORAR  512 /* bytes da lista de remetentes ignorados */
#define OUTLOOK_VISTOS   256
#define OUTLOOK_CORPO_MAX 4096 /* bytes do começo do texto */

typedef struct { char de[AVISO_NOME], assunto[256], corpo[OUTLOOK_CORPO_MAX]; } EmailNovo; /* corpo: vazio sem OUTLOOK_CORPO ou se for reservado */
typedef struct {
    int agenda_ok, nr; /* agenda_ok = 0: não deu pra ler, vale a anterior */
    Reuniao r[OUTLOOK_REUNIOES];
    int ne;            /* todos os novos; e[] tem só os primeiros */
    EmailNovo e[AVISO_NOMES];
} OutlookRes;

/* de onde a leitura de e-mails continua: o primeiro pedido (ou depois de muito tempo parado) começa de agora */
typedef struct { long long visto, inicio; unsigned ids[OUTLOOK_VISTOS]; int prox; } OutlookEstado;

/* pede (OUTLOOK_*); chega por PostMessage(h, msg, 0, (LPARAM)OutlookRes *), NULL = Outlook fechado (quem recebe dá
   free). ignorar em UTF-8. 0 = não deu pra pedir (o anterior ainda roda) */
int  outlook_net_pedir(HWND h, UINT msg, int o_que, const char *ignorar);
/* o que a thread faz com o Outlook.Application em mãos; separado pra testar com um Outlook falso */
void outlook_ler(IDispatch *app, int o_que, const char *ignorar, long long agora, OutlookEstado *e, OutlookRes *r);

#endif

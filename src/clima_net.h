/* Clima e qualidade do ar: a rede (Win32). Google Weather API (dois GETs: condições de agora e previsão das
   próximas horas) e Air Quality API (um POST), com a chave lida de arquivo na hora e no cabeçalho X-Goog-Api-Key
   (nunca na URL, em log, mensagem ou resultado, nem segue
   redirecionamento). Cota própria, separada da ponte: Weather e ar cada um com o seu
   teto, reservada e gravada no config.ini antes de enviar. Uma thread própria (pilha de 64 KB, prioridade abaixo do
   normal) com uma máscara de trabalhos; o resultado chega junto por PostMessage. Só HTTPS, sem cookie. */
#ifndef CLIMA_NET_H
#define CLIMA_NET_H

#include <windows.h>
#include "clima.h"

/* por que não veio (ou veio) */
enum { CLIMA_R_NADA, CLIMA_R_OK, CLIMA_R_SEM_CHAVE, CLIMA_R_COTA, CLIMA_R_FALHOU };
typedef struct {
    int motivo[N_CLIMA];       /* CLIMA_R_* (NADA = não foi pedido) */
    int res[N_CLIMA];          /* CLIMA_P_* */
    DWORD http[N_CLIMA];
    char status[N_CLIMA][40];  /* "OK" ou o status do Google ("RESOURCE_EXHAUSTED"...) */
    int ms[N_CLIMA];
    int esgotou[N_CLIMA];      /* 429 / RESOURCE_EXHAUSTED: parou até amanhã */
    int cota_n, ar_cota_n;     /* consultas gastas hoje (depois destas) */
    ClimaAtual atual;
    ClimaHoras horas;
    ClimaAr ar;
} ClimaRes;

/* ini = o config.ini (cota e chave_arquivo, lidos na hora) */
void clima_net_config(const WCHAR *ini);
/* pede trabalhos (CLIMA_J_*) à thread; chegam juntos como PostMessage(h, msg, 0, (LPARAM)ClimaRes *) (NULL = sem
   memória; quem recebe dá free). 0 = não deu pra pedir */
int  clima_net_pedir(HWND h, UINT msg, int trabalhos);
void clima_net_buscar(int trabalhos, ClimaRes *out); /* síncrono (é o que a thread chama) */

#endif

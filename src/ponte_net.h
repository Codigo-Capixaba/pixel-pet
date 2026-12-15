/* Terceira Ponte: a rede (Win32). As fotos vêm da API pública da Ceturb (token anônimo de 1 h, guardado 55 min ou
   até o primeiro 401) e a situação do trânsito da Google Routes API (POST com a chave lida de arquivo na hora, a cota
   diária reservada e gravada no config.ini antes de enviar). Uma thread própria (pilha de 64 KB, prioridade abaixo do
   normal) com uma máscara de trabalhos: as 4 fotos em série chegam uma a uma por PostMessage, as rotas dos dois
   sentidos chegam juntas e já classificadas. Só HTTPS, sem cookie. A chave nunca sai desta thread: não vai pra log,
   mensagem nem resultado, nem segue redirecionamento. */
#ifndef PONTE_NET_H
#define PONTE_NET_H

#include <windows.h>
#include "camera_net.h"
#include "ponte.h"

/* por que as rotas não vieram (ou vieram) */
enum { PONTE_R_OK, PONTE_R_SEM_CHAVE, PONTE_R_COTA, PONTE_R_FALHOU };
typedef struct {
    int motivo;                    /* PONTE_R_* */
    int res[N_SENTIDOS];           /* PONTE_P_* de cada sentido; -1 = não respondeu (rede) ou não enviou */
    PonteSentido s[N_SENTIDOS];    /* classe PONTE_SEM quando não deu */
    DWORD http[N_SENTIDOS];
    char status[N_SENTIDOS][40];   /* status do Google ("OK", "RESOURCE_EXHAUSTED"...) */
    int ms[N_SENTIDOS];
    int cota_n;                    /* consultas gastas hoje (depois desta) */
    int esgotou;                   /* 429 / RESOURCE_EXHAUSTED: parou até amanhã */
} PonteRotas;

/* ini = o config.ini: a cota e [ponte] chave_arquivo=, lidos na hora */
void ponte_net_config(const WCHAR *ini);
/* pede trabalhos (PONTE_J_FOTOS | PONTE_J_ROTAS) à thread. As fotos chegam como PostMessage(h, msg_foto,
   índice | ok << 8, (LPARAM)CamFoto *) na ordem de PONTE_CAMS (a última = N_PONTE_CAMS - 1; CamFoto NULL = sem
   memória); as rotas como PostMessage(h, msg_rotas, 0, (LPARAM)PonteRotas *) (NULL = sem memória). Quem recebe
   solta (cam_foto_liberar + free; free). 0 = não deu pra pedir */
int  ponte_net_pedir(HWND h, UINT msg_foto, UINT msg_rotas, int trabalhos);
/* síncronos (é o que a thread chama) */
int  ponte_net_foto(int cam, CamFoto *out);   /* 1 = foto 640x360 em out */
void ponte_net_rotas(PonteRotas *out);
/* a chave do Google, do arquivo de [secao] chave_arquivo= e, sem ela, do de [ponte] chave_arquivo= (sem padrão):
   até GOOGLE_CHAVE_MAX bytes de [A-Za-z0-9_-], sem espaços nem quebras (as do fim são tiradas). Lida na hora, nunca
   guardada: quem chama zera k depois de usar. 0 = sem chave */
#define GOOGLE_CHAVE_MAX 64
int  google_ler_chave(const WCHAR *ini, const WCHAR *secao, char *k);

#endif

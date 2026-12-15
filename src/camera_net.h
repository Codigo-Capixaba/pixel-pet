/* Câmeras: a rede (Win32). A página pública da câmera traz a URL assinada da foto (camera.c acha e valida); a foto é
   um JPEG pequeno decodificado com o WIC na memória. Uma thread própria (pilha de 64 KB, prioridade abaixo do
   normal), um download por vez; a resposta chega ao main por PostMessage. Só GETs anônimos em HTTPS, sem cookie. */
#ifndef CAMERA_NET_H
#define CAMERA_NET_H

#include <windows.h>

typedef enum { CAMNET_OK, CAMNET_PAGINA, CAMNET_URL, CAMNET_FOTO, CAMNET_DECODIFICAR } CamStatus;
typedef struct {
    int camera, ok;
    int w, h;
    unsigned *px;          /* BGRA pré-multiplicado, w * h (malloc): cam_foto_liberar */
    long long captura_utc; /* Last-Modified da foto, segundos UTC desde 1970; 0 = sem */
    CamStatus status;
    int de_novo;           /* o S3 recusou a URL guardada (403): pegou a página outra vez */
    int ms;                /* quanto levou */
    DWORD http;            /* status HTTP da última resposta */
} CamFoto;

/* pede a foto de agora da câmera na thread: chega PostMessage(h, msg, ok, (LPARAM)CamFoto *) (CamFoto.camera diz
   qual) e quem recebe libera com cam_foto_liberar e free. Uma fila por câmera: pedir de novo a que ainda não foi
   baixada não pede duas vezes; câmeras diferentes descem uma depois da outra. 0 = sem a thread */
int  cam_net_pedir(HWND h, UINT msg, int camera);
/* o mesmo, síncrono (é o que a thread chama): 1 = foto em out */
int  cam_net_baixar(int camera, CamFoto *out);
void cam_foto_liberar(CamFoto *f);
const char *cam_status_nome(CamStatus s);
/* ---------- HTTP e JPEG, pra quem mais precisar ---------- */
typedef struct {
    char *buf;        /* corpo (malloc, terminado em 0): com 200, ou com corpo_erro */
    DWORD n, status;
    char last_mod[64];
} CamResposta;
typedef struct {
    const WCHAR *metodo;     /* NULL = GET */
    const WCHAR *cabecalhos; /* NULL = Accept e Accept-Language; com eles, não segue redirecionamento */
    const char *corpo;       /* NULL = sem */
    DWORD ncorpo;
    DWORD max;               /* teto do corpo da resposta (passou = falha) */
    int corpo_erro;          /* lê o corpo também fora do 200 (a resposta de erro do Google) */
} CamPedido;
/* só HTTPS, sem cookie, com os tempos de sempre; 1 = respondeu (veja status). Quem chama solta r->buf */
int  cam_http(const char *url8, const CamPedido *p, CamResposta *r);
/* JPEG na memória -> BGRA pré-multiplicado (até 1920x1080); com alvo_w, alvo_h > 0, reduzido pra esse tamanho
   (IWICBitmapScaler, Fant). NULL = falhou */
unsigned *cam_decodificar(const char *dados, DWORD n, int alvo_w, int alvo_h, int *w, int *h);
long long cam_agora_utc(void);

#endif

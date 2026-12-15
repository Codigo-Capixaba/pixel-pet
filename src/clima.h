/* Clima e qualidade do ar de Vitória (Google Weather API e Air Quality API), no rodapé do widget da câmera da
   Enseada e em dois avisos no balão: chuva chegando e o ar piorando. Aqui fica só a parte pura (URLs, leitura do
   JSON, ícone, rodapé e corte, decisão dos avisos, textos, cota e agenda), sem windows.h e testada em
   tests/test_pet.c; a rede fica em clima_net.c e o rodapé e os avisos no clima_tela.c. Só saem as coordenadas fixas
   abaixo (nada do usuário). O "pó preto" de Vitória é partícula sedimentável: nenhuma API mede; o PM10 é só uma
   aproximação. */
#ifndef CLIMA_H
#define CLIMA_H

#include "ponte.h" /* PonteCota */

/* Vitória (fixas, como a câmera da Enseada) */
#define CLIMA_LAT "-20.300"
#define CLIMA_LNG "-40.293"
#define CLIMA_URL_ATUAL "https://weather.googleapis.com/v1/currentConditions:lookup?location.latitude=" CLIMA_LAT \
                        "&location.longitude=" CLIMA_LNG "&languageCode=pt-BR"
#define CLIMA_URL_HORAS "https://weather.googleapis.com/v1/forecast/hours:lookup?location.latitude=" CLIMA_LAT \
                        "&location.longitude=" CLIMA_LNG "&languageCode=pt-BR&hours=4"
#define CLIMA_URL_AR    "https://airquality.googleapis.com/v1/currentConditions:lookup"
#define CLIMA_CORPO_AR  "{\"location\":{\"latitude\":" CLIMA_LAT ",\"longitude\":" CLIMA_LNG "}," \
                        "\"extraComputations\":[\"LOCAL_AQI\"],\"languageCode\":\"pt-BR\"}"

#define CLIMA_JANELA_S 7200 /* dado mais velho que isso some do rodapé */
#define CLIMA_LIMIAR   50   /* [clima] chuva_limiar=: % de chance que conta como chuva */

/* ---------- a resposta do Google ---------- */
enum { CLIMA_P_INVALIDO, CLIMA_P_OK, CLIMA_P_ERRO };
#define CLIMA_TIPO 40
typedef struct {
    int tem_temp;
    double temp;            /* temperature.degrees (só a chave "temperature" do nível de cima); ausente = 0 */
    char tipo[CLIMA_TIPO];  /* weatherCondition.type ("PARTLY_CLOUDY") */
    int dia;                /* isDaytime */
    int pct;                /* precipitation.probability.percent; ausente = 0 */
    long long agora_utc;    /* currentTime; 0 = sem */
    int codigo;             /* {"error":{"code","status"}} */
    char status[40];
} ClimaAtual;
int clima_parse_atual(const char *json, ClimaAtual *a);

#define CLIMA_HORAS_MAX 12
typedef struct {
    long long inicio_utc;   /* interval.startTime */
    int hora_local;         /* displayDateTime.hours */
    int pct;
    char tipo[CLIMA_TIPO];
} ClimaHora;
typedef struct {
    int n;                  /* as que passam de CLIMA_HORAS_MAX são puladas */
    ClimaHora h[CLIMA_HORAS_MAX];
    int codigo;
    char status[40];
} ClimaHoras;
int clima_parse_horas(const char *json, ClimaHoras *o);

/* níveis do ar, 1..5 como o índice brasileiro (bra_saopaulo, "AQI (BR)": N1 0-40, N2 41-80, N3 81-120, N4 121-200,
   N5 > 200); sem ele, o uaqi (>= 60 = 1, 40-59 = 2, < 40 = 3). 0 = sem dado */
typedef struct {
    int aqi, nivel, br;     /* br = veio do índice brasileiro */
    char categoria[64];     /* "N1 – Boa" (UTF-8) */
    char poluente[16];      /* dominantPollutant ("pm10") */
    int codigo;
    char status[40];
} ClimaAr;
int clima_parse_ar(const char *json, ClimaAr *o);

/* a cor do nível: 0 = sem dado, 1 = verde (N1), 2 = amarelo (N2), 3 = vermelho (N3 em diante) */
enum { CLIMA_COR_SEM, CLIMA_COR_VERDE, CLIMA_COR_AMARELO, CLIMA_COR_VERMELHO };
int clima_nivel_ar(int nivel);
extern const unsigned CLIMA_COR[4]; /* 0xRRGGBB: cinza, verde, amarelo, vermelho */
const char *clima_texto_ar(int nivel); /* "bom", "moderado", "ruim", "muito ruim", "péssimo"; 0 = "" */
const char *clima_poluente(const char *codigo); /* "poeira PM10", "partículas finas"...; desconhecido = NULL */

/* "2026-12-14T22:05:43.67Z" (ou com +hh:mm / -hh:mm) -> segundos UTC; -1 = inválida */
long long clima_iso_utc(const char *s);
int clima_arredondar(double t); /* 27,6 -> 28; -0,4 -> 0 */

/* o ícone pelo trecho do nome (code point do BMP; 0 = nenhum): THUNDER ⛈, RAIN/SHOWER ☂, SNOW ❄, PARTLY ⛅,
   CLOUDY ☁, CLEAR ☀ (de noite ☾) */
unsigned clima_icone(const char *tipo, int dia);

/* ---------- o rodapé: "● Vitória 28° ⛅ · chuva 15% · ar bom" ---------- */
enum { CLIMA_PT_TEMP, CLIMA_PT_CHUVA, CLIMA_PT_AR, CLIMA_N_PARTES };
typedef struct {
    int tem_atual, temp, pct;
    unsigned icone;         /* 0 = sem (ou a fonte não tem) */
    int ar_nivel;           /* 0 = sem dado do ar */
} ClimaRodape;
/* as partes em UTF-8, cada uma começando com espaço (" 28° ⛅", " · chuva 15%", " · ar bom"); devolve a máscara das
   que existem (1 << CLIMA_PT_*) */
int clima_rodape_partes(const ClimaRodape *r, char partes[CLIMA_N_PARTES][48]);
/* o que cabe em disp: as partes de larg[] (0 = não tem) na ordem CLIMA_PT_*; sai primeiro o ar, depois a chuva, por
   último a temperatura. Devolve a máscara das que ficam */
int clima_rodape_caber(const int larg[], int n, int disp);

/* ---------- avisos ---------- */
/* chuva: hora com pct >= limiar e início em (agora - 1 h, agora + 2 h]. Um aviso por evento: chuva_ate (UTC) = fim
   da sequência de horas com chuva já avisada; achou chuva que começa até chuva_ate: calado, só estica. 1 = avisar */
typedef struct {
    long long inicio_utc;   /* da primeira hora com chuva */
    int hora_local;
    int ja_chovendo;        /* a hora de agora já tem chuva */
} ClimaChuva;
int clima_chuva_decidir(const ClimaHoras *h, long long agora_utc, int limiar, long long *chuva_ate, ClimaChuva *out);
/* "Vai chover às 17h, leva guarda-chuva ☂" / "Já tá chovendo lá fora, leva guarda-chuva ☂" */
void texto_chuva(const ClimaChuva *c, char *out, int max);

/* ar: só fala quando piora de cor. O avisado só desce depois de 2 leituras seguidas abaixo dele; dia novo, a base
   volta a verde. Devolve a cor a avisar (CLIMA_COR_AMARELO ou _VERMELHO) ou 0 */
typedef struct { int avisado, melhor_seguidas, dia; } ClimaArEstado;
int clima_ar_decidir(ClimaArEstado *e, int nivel, int hoje);
/* amarelo: "O ar piorou em Vitória (moderado). Se for sair, vai com calma."; vermelho: "Ar ruim em Vitória agora
   (poeira PM10). Melhor janela fechada." (muito ruim, péssimo; sem poluente conhecido, sem o parêntese) */
void texto_ar(int nivel, const char *poluente, char *out, int max);

/* ---------- cota (a mesma lógica da ponte, com o teto dado) ---------- */
#define CLIMA_COTA_MAX 100 /* Weather (atual + previsão) por dia */
#define AR_COTA_MAX    30  /* Air Quality por dia */
int  clima_cota_pode(const PonteCota *c, int hoje, int quantas, int max);
void clima_cota_usar(PonteCota *c, int hoje, int quantas);
void clima_cota_esgotar(PonteCota *c, int hoje, int max);

/* ---------- agenda: o que pedir agora ---------- */
enum { CLIMA_ATUAL, CLIMA_HORAS, CLIMA_AR, N_CLIMA }; /* os três pedidos; CLIMA_J_* = 1 << cada um */
#define CLIMA_J_ATUAL 1
#define CLIMA_J_HORAS 2
#define CLIMA_J_AR    4
#define CLIMA_ATUAL_MIN 30
#define CLIMA_HORAS_MIN 60
#define CLIMA_AR_MIN    60
typedef struct {
    int ligado;
    int widget;                 /* o widget da Enseada está aberto */
    int avisar_chuva, avisar_ar;
    int pausa;                  /* pet oculto, sessão bloqueada ou usuário longe */
    int noite;                  /* 22h-6h */
    unsigned long long agora;   /* ms */
    unsigned long long t[N_CLIMA]; /* ms do último pedido de cada um (CLIMA_ATUAL...); 0 = nunca */
    int falhas[N_CLIMA], pedindo[N_CLIMA];
    int ciclo_min;              /* todos os intervalos viram isso (0 = os de sempre; só nos testes) */
} ClimaAgenda;
/* CLIMA_J_ATUAL (só com o widget) | CLIMA_J_HORAS (avisar_chuva ou widget) | CLIMA_J_AR (avisar_ar ou widget);
   falhas recuam como na ponte (ponte_espera_ms) */
int clima_agenda(const ClimaAgenda *a);

#endif

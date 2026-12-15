#include "ponte.h"
#include "camera.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const unsigned PONTE_COR[4] = { 0x8B949E, 0x3FB950, 0xD29922, 0xF85149 };

const char *ponte_nome_classe(int classe) {
    static const char *const n[] = { "sem dados", "livre", "lento", "agarrado" };
    return (unsigned)classe < 4 ? n[classe] : n[0];
}

/* ↑ = E2 86 91, ↓ = E2 86 93. O nome na API não diz a cabeceira: Subida_Vix é a KM 0 S e Subida_VilaVelha a
   KM 03 N (conferido no texto gravado nas fotos, 14/12/2026) */
const PonteCam PONTE_CAMS[N_PONTE_CAMS] = {
    { "Descida_Vix", "\xe2\x86\x91 olha Vit\xc3\xb3ria", PONTE_N, 2, 0 },       /* KM 0 N, cabeceira de Vitória */
    { "Subida_Vix", "\xe2\x86\x93 rumo V. Velha", PONTE_S, 0, 1 },               /* KM 0 S, cabeceira de Vitória */
    { "Subida_VilaVelha", "\xe2\x86\x91 rumo Vit\xc3\xb3ria", PONTE_N, 0, 0 },   /* KM 03 N, cabeceira de V. Velha */
    { "Descida_VilaVelha", "\xe2\x86\x93 olha V. Velha", PONTE_S, 2, 1 },        /* KM 03 S, cabeceira de V. Velha */
};

void ponte_espelhar(unsigned *px, int w, int h) {
    if (!px || w < 2 || h < 1) return;
    for (int y = 0; y < h; y++)
        for (unsigned *a = px + (size_t)y * w, *b = a + w - 1; a < b; a++, b--) { unsigned t = *a; *a = *b; *b = t; }
}

int ponte_corpo(int sentido, char *out, int max) {
    /* com os acessos (Santa Helena/Enseada em Vitória até a Rodovia do Sol perto da Última Saída em V. Velha, ~4,1 km);
       os pontos já ficam fora da ponte, cada um na sua mão: sem heading */
    static const char *const pontos[N_SENTIDOS][2] = {
        { "\"latitude\":-20.3104417,\"longitude\":-40.2949554}",
          "\"latitude\":-20.3404041,\"longitude\":-40.2886771}" },
        { "\"latitude\":-20.3406166,\"longitude\":-40.2885835}",
          "\"latitude\":-20.3104216,\"longitude\":-40.2948522}" },
    };
    if (sentido != PONTE_S && sentido != PONTE_N) return 0;
    int n = snprintf(out, (size_t)max,
                     "{\"origin\":{\"location\":{\"latLng\":{%s}},\"destination\":{\"location\":{\"latLng\":{%s}},"
                     "\"travelMode\":\"DRIVE\",\"routingPreference\":\"TRAFFIC_AWARE\",\"polylineQuality\":\"HIGH_QUALITY\","
                     "\"extraComputations\":[\"TRAFFIC_ON_POLYLINE\"]}",
                     pontos[sentido][0], pontos[sentido][1]);
    return n > 0 && n < max ? n : 0;
}

/* ---------- scanner mínimo de JSON ---------- */

typedef struct { const char *p; int prof; } Js;
#define JS_PROF_MAX 32

static void js_ws(Js *j) {
    while (*j->p == ' ' || *j->p == '\t' || *j->p == '\r' || *j->p == '\n') j->p++;
}

static int hex4(const char *s) {
    int v = 0;
    for (int i = 0; i < 4; i++) {
        char c = s[i];
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return -1;
        v = v * 16 + d;
    }
    return v;
}

/* a string em j->p (nas aspas), desescapada em out (NULL = só pula). Tamanho; -1 = inválida; -2 = não coube */
static int js_texto(Js *j, char *out, int max) {
    js_ws(j);
    if (*j->p != '"') return -1;
    const char *p = j->p + 1;
    int n = 0, cheio = 0;
    for (;;) {
        unsigned c = (unsigned char)*p;
        char tmp[4];
        int k = 0;
        if (!c || c < 0x20) return -1;
        if (c == '"') { p++; break; }
        if (c != '\\') { tmp[k++] = (char)c; p++; }
        else {
            char e = p[1];
            p += 2;
            if (e == '"' || e == '\\' || e == '/') tmp[k++] = e;
            else if (e == 'n') tmp[k++] = '\n';
            else if (e == 't') tmp[k++] = '\t';
            else if (e == 'r') tmp[k++] = '\r';
            else if (e == 'b') tmp[k++] = '\b';
            else if (e == 'f') tmp[k++] = '\f';
            else if (e == 'u') {
                int u = hex4(p);
                if (u < 0) return -1;
                p += 4;
                if (u >= 0xD800 && u <= 0xDBFF && p[0] == '\\' && p[1] == 'u') { /* par substituto */
                    int u2 = hex4(p + 2);
                    if (u2 >= 0xDC00 && u2 <= 0xDFFF) { u = 0x10000 + ((u - 0xD800) << 10) + (u2 - 0xDC00); p += 6; }
                }
                if (u >= 0xD800 && u <= 0xDFFF) u = 0xFFFD;
                if (u == 0) return -1; /* \u0000 não entra num texto C */
                if (u < 0x80) tmp[k++] = (char)u;
                else if (u < 0x800) { tmp[k++] = (char)(0xC0 | u >> 6); tmp[k++] = (char)(0x80 | (u & 63)); }
                else if (u < 0x10000) {
                    tmp[k++] = (char)(0xE0 | u >> 12); tmp[k++] = (char)(0x80 | (u >> 6 & 63)); tmp[k++] = (char)(0x80 | (u & 63));
                } else {
                    tmp[k++] = (char)(0xF0 | u >> 18); tmp[k++] = (char)(0x80 | (u >> 12 & 63));
                    tmp[k++] = (char)(0x80 | (u >> 6 & 63)); tmp[k++] = (char)(0x80 | (u & 63));
                }
            } else return -1;
        }
        if (out) {
            if (n + k >= max) cheio = 1;
            else memcpy(out + n, tmp, (size_t)k);
        }
        n += k;
    }
    j->p = p;
    if (out && max > 0) out[cheio ? 0 : n] = 0;
    return cheio ? -2 : n;
}

/* número (inteiro; a fração e o expoente são pulados); 0 = não é número */
static int js_inteiro(Js *j, long long *v) {
    js_ws(j);
    const char *p = j->p;
    int neg = *p == '-';
    if (neg) p++;
    if (*p < '0' || *p > '9') return 0;
    long long x = 0;
    for (; *p >= '0' && *p <= '9'; p++)
        if (x < 1000000000000LL) x = x * 10 + (*p - '0');
    if (*p == '.') for (p++; *p >= '0' && *p <= '9'; p++);
    if (*p == 'e' || *p == 'E') {
        p++;
        if (*p == '+' || *p == '-') p++;
        for (; *p >= '0' && *p <= '9'; p++);
    }
    j->p = p;
    *v = neg ? -x : x;
    return 1;
}

static int js_pular(Js *j);

static int js_obj_abrir(Js *j) {
    js_ws(j);
    if (*j->p != '{' || j->prof >= JS_PROF_MAX) return 0;
    j->p++;
    j->prof++;
    return 1;
}

/* a próxima chave do objeto: 1 = chave em k (o ':' já foi), 0 = acabou ('}' consumido), -1 = erro */
static int js_obj_chave(Js *j, char *k, int max) {
    js_ws(j);
    if (*j->p == '}') { j->p++; j->prof--; return 0; }
    if (*j->p == ',') j->p++;
    int n = js_texto(j, k, max);
    if (n == -2) k[0] = 0; /* chave comprida demais: nenhuma das nossas */
    else if (n < 0) return -1;
    js_ws(j);
    if (*j->p != ':') return -1;
    j->p++;
    return 1;
}

static int js_arr_abrir(Js *j) {
    js_ws(j);
    if (*j->p != '[' || j->prof >= JS_PROF_MAX) return 0;
    j->p++;
    j->prof++;
    return 1;
}

/* 1 = vem um elemento, 0 = acabou (']' consumido) */
static int js_arr_prox(Js *j) {
    js_ws(j);
    if (*j->p == ']') { j->p++; j->prof--; return 0; }
    if (*j->p == ',') j->p++;
    js_ws(j);
    return *j->p ? 1 : -1;
}

static int js_pular(Js *j) {
    js_ws(j);
    char c = *j->p;
    long long v;
    if (c == '"') return js_texto(j, NULL, 0) >= 0;
    if (c == '{') {
        char k[8];
        int e;
        if (!js_obj_abrir(j)) return 0;
        while ((e = js_obj_chave(j, k, sizeof k)) == 1)
            if (!js_pular(j)) return 0;
        return e == 0;
    }
    if (c == '[') {
        int e;
        if (!js_arr_abrir(j)) return 0;
        while ((e = js_arr_prox(j)) == 1)
            if (!js_pular(j)) return 0;
        return e == 0;
    }
    if (!strncmp(j->p, "true", 4)) { j->p += 4; return 1; }
    if (!strncmp(j->p, "false", 5)) { j->p += 5; return 1; }
    if (!strncmp(j->p, "null", 4)) { j->p += 4; return 1; }
    return js_inteiro(j, &v);
}

/* "284s" (ou "284.5s") -> 284; -1 = inválido */
static int js_duracao(Js *j) {
    char t[24];
    if (js_texto(j, t, sizeof t) <= 0) return -1;
    int s = 0, i = 0;
    for (; t[i] >= '0' && t[i] <= '9' && i < 9; i++) s = s * 10 + (t[i] - '0');
    if (!i) return -1;
    if (t[i] == '.') for (i++; t[i] >= '0' && t[i] <= '9'; i++);
    return t[i] == 's' && !t[i + 1] ? s : -1;
}

static int ler_intervalo(Js *j, PonteIntervalo *iv) {
    char k[40];
    int e;
    long long v;
    *iv = (PonteIntervalo){ 0, 0, PONTE_V_NORMAL };
    if (!js_obj_abrir(j)) return 0;
    while ((e = js_obj_chave(j, k, sizeof k)) == 1) {
        if (!strcmp(k, "startPolylinePointIndex") || !strcmp(k, "endPolylinePointIndex")) {
            if (!js_inteiro(j, &v) || v < 0 || v > 1000000) return 0;
            if (k[0] == 's') iv->i0 = (int)v;
            else iv->i1 = (int)v;
        } else if (!strcmp(k, "speed")) {
            char s[24];
            int n = js_texto(j, s, sizeof s);
            if (n == -1) return 0;
            iv->v = n > 0 && !strcmp(s, "TRAFFIC_JAM") ? PONTE_V_JAM : n > 0 && !strcmp(s, "SLOW") ? PONTE_V_SLOW : PONTE_V_NORMAL;
        } else if (!js_pular(j)) return 0;
    }
    return e == 0;
}

static int ler_rota(Js *j, PonteRota *r) {
    char k[40];
    int e;
    long long v;
    if (!js_obj_abrir(j)) return 0;
    while ((e = js_obj_chave(j, k, sizeof k)) == 1) {
        if (!strcmp(k, "distanceMeters")) {
            if (!js_inteiro(j, &v) || v < 0 || v > 100000000) return 0;
            r->dist_m = (int)v;
        } else if (!strcmp(k, "duration") || !strcmp(k, "staticDuration")) {
            int s = js_duracao(j);
            if (s < 0) return 0;
            if (k[0] == 'd') r->dur_s = s;
            else r->static_s = s;
        } else if (!strcmp(k, "polyline")) {
            int e2;
            if (!js_obj_abrir(j)) return 0;
            while ((e2 = js_obj_chave(j, k, sizeof k)) == 1) {
                if (!strcmp(k, "encodedPolyline")) {
                    if (js_texto(j, r->poly, sizeof r->poly) < 0) return 0;
                } else if (!js_pular(j)) return 0;
            }
            if (e2) return 0;
        } else if (!strcmp(k, "travelAdvisory")) {
            int e2;
            if (!js_obj_abrir(j)) return 0;
            while ((e2 = js_obj_chave(j, k, sizeof k)) == 1) {
                if (!strcmp(k, "speedReadingIntervals")) {
                    int e3;
                    if (!js_arr_abrir(j)) return 0;
                    while ((e3 = js_arr_prox(j)) == 1) {
                        if (r->niv >= PONTE_IV_MAX || !ler_intervalo(j, &r->iv[r->niv])) return 0;
                        r->niv++;
                    }
                    if (e3) return 0;
                } else if (!js_pular(j)) return 0;
            }
            if (e2) return 0;
        } else if (!js_pular(j)) return 0;
    }
    return e == 0;
}

int ponte_parse(const char *json, PonteRota *r) {
    memset(r, 0, sizeof *r);
    if (!json) return PONTE_P_INVALIDO;
    Js j = { json, 0 };
    char k[40];
    int e, rotas = 0, erro = 0;
    if (!js_obj_abrir(&j)) return PONTE_P_INVALIDO;
    while ((e = js_obj_chave(&j, k, sizeof k)) == 1) {
        if (!strcmp(k, "routes")) {
            int e2;
            if (!js_arr_abrir(&j)) return PONTE_P_INVALIDO;
            while ((e2 = js_arr_prox(&j)) == 1) {
                if (!(rotas++ ? js_pular(&j) : ler_rota(&j, r))) return PONTE_P_INVALIDO; /* só a primeira */
            }
            if (e2) return PONTE_P_INVALIDO;
        } else if (!strcmp(k, "error")) {
            int e2;
            long long v;
            erro = 1;
            if (!js_obj_abrir(&j)) return PONTE_P_INVALIDO;
            while ((e2 = js_obj_chave(&j, k, sizeof k)) == 1) {
                if (!strcmp(k, "status")) {
                    if (js_texto(&j, r->status, sizeof r->status) == -1) return PONTE_P_INVALIDO;
                } else if (!strcmp(k, "code")) {
                    if (!js_inteiro(&j, &v)) return PONTE_P_INVALIDO;
                    r->codigo = (int)v;
                } else if (!js_pular(&j)) return PONTE_P_INVALIDO;
            }
            if (e2) return PONTE_P_INVALIDO;
        } else if (!js_pular(&j)) return PONTE_P_INVALIDO;
    }
    if (e) return PONTE_P_INVALIDO;
    if (erro) return PONTE_P_ERRO;
    return rotas && r->poly[0] ? PONTE_P_OK : PONTE_P_SEM_ROTA;
}

int ponte_json_texto(const char *json, const char *chave, char *out, int max) {
    if (!json || max < 1) return 0;
    Js j = { json, 0 };
    char k[64];
    int e;
    out[0] = 0;
    if (!js_obj_abrir(&j)) return 0;
    while ((e = js_obj_chave(&j, k, sizeof k)) == 1) {
        if (!strcmp(k, chave)) {
            int n = js_texto(&j, out, max);
            if (n <= 0) { out[0] = 0; return 0; }
            return n;
        }
        if (!js_pular(&j)) return 0;
    }
    return 0;
}

int ponte_token_ok(const char *t) {
    int n = 0;
    for (; t[n]; n++) {
        char c = t[n];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.'))
            return 0;
        if (n >= PONTE_TOKEN_MAX - 1) return 0;
    }
    return n >= 20;
}

/* ---------- polyline e trechos ---------- */

int ponte_polyline(const char *enc, double *lat, double *lng, int max) {
    long long v[2] = { 0, 0 };
    int n = 0;
    const char *p = enc;
    while (*p) {
        for (int c = 0; c < 2; c++) {
            long long res = 0;
            int shift = 0, b;
            do {
                if (!*p || shift > 30) return -1;
                b = *p++ - 63;
                if (b < 0 || b > 63) return -1;
                res |= (long long)(b & 0x1f) << shift;
                shift += 5;
            } while (b >= 0x20);
            v[c] += res & 1 ? ~(res >> 1) : res >> 1;
        }
        if (n >= max) return -1;
        lat[n] = v[0] / 1e5;
        lng[n] = v[1] / 1e5;
        n++;
    }
    return n;
}

int ponte_trechos(const double *lat, const double *lng, int n, const PonteIntervalo *iv, int niv, int trecho[3]) {
    trecho[0] = trecho[1] = trecho[2] = PONTE_SEM;
    if (n < 2) return 0;
    double *d = malloc(sizeof *d * (size_t)n);
    if (!d) return 0;
    const double rad = 3.14159265358979323846 / 180, R = 6371000;
    d[0] = 0;
    for (int i = 1; i < n; i++) {
        double x = (lng[i] - lng[i - 1]) * rad * cos((lat[i] + lat[i - 1]) / 2 * rad), y = (lat[i] - lat[i - 1]) * rad;
        d[i] = d[i - 1] + R * sqrt(x * x + y * y);
    }
    double L = d[n - 1], slow[3] = { 0 }, jam[3] = { 0 };
    if (L <= 0) { free(d); return 0; }
    for (int k = 0; k < niv; k++) {
        int i0 = iv[k].i0, i1 = iv[k].i1;
        if (i0 > n - 1) i0 = n - 1;
        if (i1 > n - 1) i1 = n - 1;
        if (i1 <= i0 || iv[k].v == PONTE_V_NORMAL) continue;
        for (int t = 0; t < 3; t++) {
            double lo = L * t / 3, hi = L * (t + 1) / 3, a = d[i0] > lo ? d[i0] : lo, b = d[i1] < hi ? d[i1] : hi;
            if (b <= a) continue;
            if (iv[k].v == PONTE_V_JAM) jam[t] += b - a;
            else slow[t] += b - a;
        }
    }
    free(d);
    for (int t = 0; t < 3; t++) {
        double quarto = L / 3 * 0.25;
        trecho[t] = jam[t] >= quarto ? PONTE_AGARRADO : slow[t] + jam[t] >= quarto ? PONTE_LENTO : PONTE_LIVRE;
    }
    return 1;
}

int ponte_classe_sentido(const int trecho[3], int dur_s, int static_s) {
    int c = PONTE_SEM;
    for (int t = 0; t < 3; t++)
        if (trecho[t] > c) c = trecho[t];
    if (static_s > 0 && dur_s > 0) {
        int r = dur_s * 10 >= static_s * 20 ? PONTE_AGARRADO : dur_s * 10 >= static_s * 14 ? PONTE_LENTO : PONTE_LIVRE;
        if (r > c) c = r;
    }
    return c;
}

int ponte_resolver(const char *json, PonteSentido *s, char *status, int max) {
    *s = (PonteSentido){ PONTE_SEM, { PONTE_SEM, PONTE_SEM, PONTE_SEM }, 0, 0 };
    if (status && max > 0) status[0] = 0;
    PonteRota *r = malloc(sizeof *r);
    if (!r) return PONTE_P_INVALIDO;
    int res = ponte_parse(json, r);
    if (res == PONTE_P_ERRO && status && max > 0) snprintf(status, (size_t)max, "%s", r->status[0] ? r->status : "erro");
    if (res == PONTE_P_OK && (r->dist_m < PONTE_DIST_MIN || r->dist_m > PONTE_DIST_MAX)) {
        res = PONTE_P_SEM_ROTA; /* outro caminho, não a ponte */
        if (status && max > 0) snprintf(status, (size_t)max, "distancia %d", r->dist_m);
    }
    if (res == PONTE_P_OK) {
        int cap = (int)strlen(r->poly) / 2 + 1;
        double *lat = malloc(sizeof *lat * (size_t)cap * 2), *lng = lat ? lat + cap : NULL;
        int n = lat ? ponte_polyline(r->poly, lat, lng, cap) : -1;
        if (n < 2 || !ponte_trechos(lat, lng, n, r->iv, r->niv, s->trecho)) res = PONTE_P_INVALIDO;
        free(lat);
    }
    if (res == PONTE_P_OK) {
        s->classe = ponte_classe_sentido(s->trecho, r->dur_s, r->static_s);
        s->dur_s = r->dur_s;
        s->dist_m = r->dist_m;
    } else s->trecho[0] = s->trecho[1] = s->trecho[2] = PONTE_SEM;
    free(r);
    return res;
}

/* ---------- textos ---------- */

int ponte_cabecalho(int classe_s, int classe_n, char *out, int max) {
    static const char *const nome[] = { "sem dados", "Livre", "Lento", "Agarrado" };
    if ((unsigned)classe_s > 3) classe_s = PONTE_SEM;
    if ((unsigned)classe_n > 3) classe_n = PONTE_SEM;
    int pior = classe_s > classe_n ? classe_s : classe_n;
    if (pior == PONTE_SEM) snprintf(out, (size_t)max, "sem dados");
    else if (classe_s == classe_n) snprintf(out, (size_t)max, "%s nos dois sentidos", nome[pior]);
    else snprintf(out, (size_t)max, "%s sentido %s", nome[pior], pior == classe_s ? "V. Velha" : "Vit\xc3\xb3ria");
    return pior;
}

void ponte_tempo(int dur_s, char *out, int max) {
    if (dur_s <= 0) { snprintf(out, (size_t)max, "--"); return; }
    int m = (dur_s + 30) / 60;
    snprintf(out, (size_t)max, "%d min", m < 1 ? 1 : m);
}

int ponte_legenda(int cam, int parada, char *out, int max) {
    if ((unsigned)cam >= N_PONTE_CAMS || max < 1) { if (max > 0) out[0] = 0; return 0; }
    int n = snprintf(out, (size_t)max, "%s", PONTE_CAMS[cam].legenda);
    if (n < 0 || n >= max) return 0;
    if (parada) snprintf(out + n, (size_t)(max - n), " \xc2\xb7 c\xc3\xa2mera parada");
    return n;
}

/* ---------- cota ---------- */

int ponte_cota_pode(const PonteCota *c, int hoje, int quantas) {
    int n = hoje > c->dia ? 0 : c->n; /* relógio voltando (hoje < dia) fica com o que já gastou */
    return quantas > 0 && n + quantas <= PONTE_COTA_MAX;
}

void ponte_cota_usar(PonteCota *c, int hoje, int quantas) {
    if (hoje > c->dia) { c->dia = hoje; c->n = 0; }
    c->n += quantas;
}

void ponte_cota_esgotar(PonteCota *c, int hoje) {
    if (hoje > c->dia) c->dia = hoje;
    c->n = PONTE_COTA_MAX;
}

/* ---------- agenda ---------- */

unsigned long long ponte_espera_ms(int intervalo_s, int falhas) {
    unsigned long long base = (unsigned long long)(intervalo_s > 0 ? intervalo_s : 0) * 1000, recuo = 0;
    if (falhas > 0) {
        recuo = 60000ULL << (falhas - 1 > 6 ? 6 : falhas - 1);
        if (recuo > 3600000ULL) recuo = 3600000ULL;
    }
    return recuo > base ? recuo : base;
}

static int vencido(unsigned long long agora, unsigned long long t, unsigned long long espera) {
    return !t || (agora >= t && agora - t >= espera);
}

int ponte_agenda(const PonteAgenda *a) {
    if (a->pausa || (a->modo != 5 && a->modo != 3)) return 0;
    int fs = a->fotos_s < PONTE_FOTOS_MIN_S ? PONTE_FOTOS_MIN_S : a->fotos_s;
    int gm = a->google_min < PONTE_GOOGLE_MIN ? PONTE_GOOGLE_MIN : a->google_min;
    int j = 0;
    if (a->modo == 5 && !a->fotos_pedindo && vencido(a->agora, a->fotos_t, ponte_espera_ms(fs, a->fotos_falhas)))
        j |= PONTE_J_FOTOS;
    if (!a->rotas_pedindo && vencido(a->agora, a->rotas_t, ponte_espera_ms(gm * 60, a->rotas_falhas)))
        j |= PONTE_J_ROTAS;
    return j;
}

/* ---------- o widget ---------- */

static int px96(int v, int dpi) { return (v * dpi + 48) / 96; }

PonteGeo ponte_geo(int dpi, int modo, int largura, int alt_max) {
    PonteGeo g;
    memset(&g, 0, sizeof g);
    if (dpi < 48) dpi = 96;
    modo = modo == 3 ? 3 : 5;
    int base = modo == 5 ? PONTE_LARG5 : PONTE_LARG3, lmin = modo == 5 ? PONTE_LARG5_MIN : PONTE_LARG3_MIN,
        lmax = modo == 5 ? PONTE_LARG5_MAX : PONTE_LARG3_MAX;
    if (largura < lmin) largura = lmin;
    if (largura > lmax) largura = lmax;
    for (;;) {
        long long num = (long long)largura * dpi, den = (long long)base * 96;
#define S(v) ((int)(((long long)(v) * num + den / 2) / den))
        g.modo = modo;
        g.larg = largura;
        g.borda = px96(6, dpi);
        g.raio = px96(4, dpi);
        g.w = S(base);
        int xs = px96(16, dpi), dx = px96(4, dpi);
        g.xis = (Ret){ g.w - dx - xs, dx, g.w - dx, dx + xs };
        if (modo == 5) {
            g.h = S(783);
            g.fonte = S(13);
            g.fonte_peq = S(11);
            g.cab[0] = (Ret){ S(10), S(6), S(420), S(26) };
            g.cab[1] = (Ret){ S(10), S(26), S(420), S(46) };
            g.sep_y = S(52);
            g.sep_h = px96(1, dpi) < 1 ? 1 : px96(1, dpi);
            int b = S(3) < 1 ? 1 : S(3);
            for (int i = 0; i < N_PONTE_CAMS; i++) {
                int y = 63 + i * 179;
                g.moldura[i] = (Ret){ S(10), S(y), S(310), S(y + 156) };
                g.foto[i] = (Ret){ g.moldura[i].l + b, g.moldura[i].t + b, g.moldura[i].r - b, g.moldura[i].b - b };
                g.legenda[i] = (Ret){ S(10), S(y + 158), S(310), S(y + 173) };
            }
            /* a ponte: coluna de 322 a 418, de 63 a 773 */
            g.nome_cima = (Ret){ S(322), S(63), S(418), S(79) };
            g.nome_baixo = (Ret){ S(322), S(757), S(418), S(773) };
            g.lado[0] = (Ret){ S(340), S(83), S(343), S(753) };
            g.lado[1] = (Ret){ S(397), S(83), S(400), S(753) };
            g.meio = (Ret){ S(369), S(83), S(371), S(753) };
            g.mao[PONTE_S] = (Ret){ S(346), S(89), S(366), S(747) };
            g.mao[PONTE_N] = (Ret){ S(374), S(89), S(394), S(747) };
            g.ponto_x = S(370);
            g.ponto_y[0] = S(155);
            g.ponto_y[1] = S(681);
            g.ponto_r = S(6) < 2 ? 2 : S(6);
        } else {
            g.h = S(82);
            g.fonte = S(12);
            g.fonte_peq = S(11);
            g.titulo = (Ret){ S(12), S(8), S(318), S(26) };
            g.linha[PONTE_S] = (Ret){ S(12), S(30), S(318), S(52) };
            g.linha[PONTE_N] = (Ret){ S(12), S(52), S(318), S(74) };
            g.barra_w = S(26);
            g.barra_h = S(8) < 2 ? 2 : S(8);
            g.barra_gap = S(4) < 1 ? 1 : S(4);
        }
#undef S
        if (modo != 5 || alt_max <= 0 || g.h <= alt_max || largura <= lmin) break;
        largura--; /* não cabe na altura: mais estreito */
    }
    return g;
}

Ret ponte_trecho_ret(const PonteGeo *g, int sentido, int trecho) {
    Ret m = g->mao[sentido == PONTE_N ? PONTE_N : PONTE_S];
    int h = m.b - m.t, p = sentido == PONTE_N ? 2 - trecho : trecho;
    return (Ret){ m.l, m.t + h * p / 3, m.r, m.t + h * (p + 1) / 3 };
}

int ponte_em(const PonteGeo *g, int x, int y, int hover) {
    CamWidgetGeo c;
    memset(&c, 0, sizeof c);
    c.w = g->w;
    c.h = g->h;
    c.borda = g->borda;
    c.xis = g->xis;
    return cam_widget_em(&c, x, y, hover);
}

int ponte_redim(int dpi, int modo, int larg0, int x0, int y0, int lados, int dx, int dy, Ret area, int *x, int *y) {
    modo = modo == 3 ? 3 : 5;
    int lmin = modo == 5 ? PONTE_LARG5_MIN : PONTE_LARG3_MIN;
    PonteGeo g0 = ponte_geo(dpi, modo, larg0, 0);
    int th = lados & (CAM_LADO_ESQ | CAM_LADO_DIR), tv = lados & (CAM_LADO_CIMA | CAM_LADO_BAIXO);
    int nw = lados & CAM_LADO_ESQ ? g0.w - dx : g0.w + dx, nh = lados & CAM_LADO_CIMA ? g0.h - dy : g0.h + dy;
    int lh = (int)(((long long)g0.larg * nw + g0.w / 2) / g0.w), lv = (int)(((long long)g0.larg * nh + g0.h / 2) / g0.h);
    int larg = g0.larg;
    if (th || tv) larg = !tv || (th && abs(lh - g0.larg) >= abs(lv - g0.larg)) ? lh : lv; /* no canto, a que mudou mais */
    PonteGeo g = ponte_geo(dpi, modo, larg, 0);
    if (area.r > area.l && area.b > area.t) /* nunca maior que a área útil */
        while (g.larg > lmin && (g.w > area.r - area.l || g.h > area.b - area.t)) g = ponte_geo(dpi, modo, g.larg - 1, 0);
    *x = lados & CAM_LADO_ESQ ? x0 + g0.w - g.w : x0;
    *y = lados & CAM_LADO_CIMA ? y0 + g0.h - g.h : y0;
    return g.larg;
}

int ponte_soltou(int em, int dx, int dy) {
    return em == CAM_W_CORPO && abs(dx) <= 4 && abs(dy) <= 4;
}

Ret ponte_recorte(int sw, int sh, int dw, int dh) {
    if (sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return (Ret){ 0, 0, sw > 0 ? sw : 0, sh > 0 ? sh : 0 };
    if ((long long)sw * dh > (long long)dw * sh) { /* a foto é mais larga: corta os lados */
        int cw = (int)((long long)dw * sh / dh), x = (sw - cw) / 2;
        return (Ret){ x, 0, x + cw, sh };
    }
    int ch = (int)((long long)dh * sw / dw), y = (sh - ch) / 2;
    return (Ret){ 0, y, sw, y + ch };
}

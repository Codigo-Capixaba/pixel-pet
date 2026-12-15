#include "clima.h"
#include "avisos.h" /* dias_civis */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const unsigned CLIMA_COR[4] = { 0x8B949E, 0x3FB950, 0xD29922, 0xF85149 };

/* ---------- scanner mínimo de JSON (o mesmo da ponte.c, mais número com fração e true/false) ---------- */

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
                if (u == 0) return -1;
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

/* número com fração (o expoente é pulado); 0 = não é número */
static int js_numero(Js *j, double *v) {
    js_ws(j);
    const char *p = j->p;
    int neg = *p == '-';
    if (neg) p++;
    if (*p < '0' || *p > '9') return 0;
    double x = 0;
    for (; *p >= '0' && *p <= '9'; p++)
        if (x < 1e12) x = x * 10 + (*p - '0');
    if (*p == '.') {
        double f = 0.1;
        for (p++; *p >= '0' && *p <= '9'; p++, f /= 10) x += (*p - '0') * f;
    }
    if (*p == 'e' || *p == 'E') {
        p++;
        if (*p == '+' || *p == '-') p++;
        for (; *p >= '0' && *p <= '9'; p++);
    }
    j->p = p;
    *v = neg ? -x : x;
    return 1;
}

static int js_inteiro(Js *j, long long *v) {
    double d;
    if (!js_numero(j, &d)) return 0;
    *v = (long long)d;
    return 1;
}

/* true/false; -1 = não é booleano */
static int js_bool(Js *j) {
    js_ws(j);
    if (!strncmp(j->p, "true", 4)) { j->p += 4; return 1; }
    if (!strncmp(j->p, "false", 5)) { j->p += 5; return 0; }
    return -1;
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
    if (n == -2) k[0] = 0;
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
    double v;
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
    if (js_bool(j) >= 0) return 1;
    if (!strncmp(j->p, "null", 4)) { j->p += 4; return 1; }
    return js_numero(j, &v);
}

/* dentro do objeto em j->p, o valor no caminho cam[0..n-1] (objetos aninhados): número em *num ou texto em txt.
   tem = 1 se achou. 0 = JSON inválido */
static int js_caminho(Js *j, const char *const *cam, int n, double *num, char *txt, int max, int *tem) {
    char k[40];
    int e;
    if (!js_obj_abrir(j)) return 0;
    while ((e = js_obj_chave(j, k, sizeof k)) == 1) {
        if (strcmp(k, cam[0])) {
            if (!js_pular(j)) return 0;
        } else if (n > 1) {
            if (!js_caminho(j, cam + 1, n - 1, num, txt, max, tem)) return 0;
        } else if (txt) {
            int r = js_texto(j, txt, max);
            if (r == -1) return 0;
            *tem = r > 0;
        } else {
            if (!js_numero(j, num)) return 0;
            *tem = 1;
        }
    }
    return e == 0;
}

/* {"error":{"code":429,"status":"RESOURCE_EXHAUSTED",...}} */
static int ler_erro(Js *j, int *codigo, char *status, int max) {
    char k[40];
    int e;
    long long v;
    if (!js_obj_abrir(j)) return 0;
    while ((e = js_obj_chave(j, k, sizeof k)) == 1) {
        if (!strcmp(k, "status")) {
            if (js_texto(j, status, max) == -1) return 0;
        } else if (!strcmp(k, "code")) {
            if (!js_inteiro(j, &v)) return 0;
            *codigo = (int)v;
        } else if (!js_pular(j)) return 0;
    }
    return e == 0;
}

/* ---------- datas ---------- */

static int dig(const char *s, int n, int *v) {
    *v = 0;
    for (int i = 0; i < n; i++) {
        if (s[i] < '0' || s[i] > '9') return 0;
        *v = *v * 10 + (s[i] - '0');
    }
    return 1;
}

long long clima_iso_utc(const char *s) {
    int a, m, d, h, mi, sg;
    if (!s || strlen(s) < 19 || !dig(s, 4, &a) || s[4] != '-' || !dig(s + 5, 2, &m) || s[7] != '-' || !dig(s + 8, 2, &d) ||
        (s[10] != 'T' && s[10] != 't') || !dig(s + 11, 2, &h) || s[13] != ':' || !dig(s + 14, 2, &mi) || s[16] != ':' ||
        !dig(s + 17, 2, &sg) || !data_valida(a, m, d) || h > 23 || mi > 59 || sg > 60)
        return -1;
    const char *p = s + 19;
    if (*p == '.') for (p++; *p >= '0' && *p <= '9'; p++);
    long long off = 0;
    if (*p == 'Z' || *p == 'z') p++;
    else if (*p == '+' || *p == '-') {
        int oh, om;
        if (!dig(p + 1, 2, &oh) || p[3] != ':' || !dig(p + 4, 2, &om)) return -1;
        off = (oh * 60 + om) * 60 * (*p == '+' ? 1 : -1);
        p += 6;
    } else return -1;
    if (*p) return -1;
    return dias_civis(a, m, d) * 86400 + (h * 60 + mi) * 60 + sg - off;
}

int clima_arredondar(double t) {
    double r = t >= 0 ? t + 0.5 : t - 0.5;
    int v = (int)r; /* trunca pra zero: 28,1 -> 28; -0,9 -> -1 */
    return v;
}

/* ---------- parse ---------- */

int clima_parse_atual(const char *json, ClimaAtual *a) {
    memset(a, 0, sizeof *a);
    if (!json) return CLIMA_P_INVALIDO;
    Js j = { json, 0 };
    char k[40];
    int e, erro = 0, tem;
    if (!js_obj_abrir(&j)) return CLIMA_P_INVALIDO;
    while ((e = js_obj_chave(&j, k, sizeof k)) == 1) {
        if (!strcmp(k, "temperature")) { /* a exata: não pega feelsLikeTemperature nem maxTemperature */
            static const char *const c[] = { "degrees" };
            a->tem_temp = 1;
            if (!js_caminho(&j, c, 1, &a->temp, NULL, 0, &tem)) return CLIMA_P_INVALIDO;
        } else if (!strcmp(k, "weatherCondition")) {
            static const char *const c[] = { "type" };
            if (!js_caminho(&j, c, 1, NULL, a->tipo, sizeof a->tipo, &tem)) return CLIMA_P_INVALIDO;
        } else if (!strcmp(k, "precipitation")) {
            static const char *const c[] = { "probability", "percent" };
            double v = 0;
            tem = 0;
            if (!js_caminho(&j, c, 2, &v, NULL, 0, &tem)) return CLIMA_P_INVALIDO;
            a->pct = tem ? (int)v : 0;
        } else if (!strcmp(k, "isDaytime")) {
            int b = js_bool(&j);
            if (b < 0) return CLIMA_P_INVALIDO;
            a->dia = b;
        } else if (!strcmp(k, "currentTime")) {
            char t[48];
            if (js_texto(&j, t, sizeof t) == -1) return CLIMA_P_INVALIDO;
            long long u = clima_iso_utc(t);
            a->agora_utc = u > 0 ? u : 0;
        } else if (!strcmp(k, "error")) {
            erro = 1;
            if (!ler_erro(&j, &a->codigo, a->status, sizeof a->status)) return CLIMA_P_INVALIDO;
        } else if (!js_pular(&j)) return CLIMA_P_INVALIDO;
    }
    if (e) return CLIMA_P_INVALIDO;
    if (erro) return CLIMA_P_ERRO;
    return a->tem_temp ? CLIMA_P_OK : CLIMA_P_INVALIDO;
}

static int ler_previsao(Js *j, ClimaHora *h, int *boa) {
    char k[40];
    int e, tem;
    memset(h, 0, sizeof *h);
    h->hora_local = -1;
    *boa = 0;
    if (!js_obj_abrir(j)) return 0;
    while ((e = js_obj_chave(j, k, sizeof k)) == 1) {
        if (!strcmp(k, "interval")) {
            static const char *const c[] = { "startTime" };
            char t[48] = "";
            tem = 0;
            if (!js_caminho(j, c, 1, NULL, t, sizeof t, &tem)) return 0;
            h->inicio_utc = tem ? clima_iso_utc(t) : -1;
            *boa = h->inicio_utc > 0;
        } else if (!strcmp(k, "displayDateTime")) {
            static const char *const c[] = { "hours" };
            double v = 0;
            tem = 0;
            if (!js_caminho(j, c, 1, &v, NULL, 0, &tem)) return 0;
            h->hora_local = (int)v; /* proto3: 0 h vem sem a chave */
        } else if (!strcmp(k, "precipitation")) {
            static const char *const c[] = { "probability", "percent" };
            double v = 0;
            tem = 0;
            if (!js_caminho(j, c, 2, &v, NULL, 0, &tem)) return 0;
            h->pct = tem ? (int)v : 0;
        } else if (!strcmp(k, "weatherCondition")) {
            static const char *const c[] = { "type" };
            if (!js_caminho(j, c, 1, NULL, h->tipo, sizeof h->tipo, &tem)) return 0;
        } else if (!js_pular(j)) return 0;
    }
    if (h->hora_local < 0 || h->hora_local > 23) h->hora_local = 0;
    return e == 0;
}

int clima_parse_horas(const char *json, ClimaHoras *o) {
    memset(o, 0, sizeof *o);
    if (!json) return CLIMA_P_INVALIDO;
    Js j = { json, 0 };
    char k[40];
    int e, erro = 0, achou = 0;
    if (!js_obj_abrir(&j)) return CLIMA_P_INVALIDO;
    while ((e = js_obj_chave(&j, k, sizeof k)) == 1) {
        if (!strcmp(k, "forecastHours")) {
            int e2;
            achou = 1;
            if (!js_arr_abrir(&j)) return CLIMA_P_INVALIDO;
            while ((e2 = js_arr_prox(&j)) == 1) {
                ClimaHora h;
                int boa;
                if (!ler_previsao(&j, &h, &boa)) return CLIMA_P_INVALIDO;
                if (boa && o->n < CLIMA_HORAS_MAX) o->h[o->n++] = h;
            }
            if (e2) return CLIMA_P_INVALIDO;
        } else if (!strcmp(k, "error")) {
            erro = 1;
            if (!ler_erro(&j, &o->codigo, o->status, sizeof o->status)) return CLIMA_P_INVALIDO;
        } else if (!js_pular(&j)) return CLIMA_P_INVALIDO;
    }
    if (e) return CLIMA_P_INVALIDO;
    if (erro) return CLIMA_P_ERRO;
    return achou && o->n ? CLIMA_P_OK : CLIMA_P_INVALIDO;
}

/* nível 1..5 do índice brasileiro: o "N<d>" da categoria; sem ele, pelas faixas do aqi */
static int nivel_br(const char *categoria, int aqi) {
    if (categoria[0] == 'N' && categoria[1] >= '1' && categoria[1] <= '5' && (categoria[2] < '0' || categoria[2] > '9'))
        return categoria[1] - '0';
    return aqi <= 40 ? 1 : aqi <= 80 ? 2 : aqi <= 120 ? 3 : aqi <= 200 ? 4 : 5;
}

typedef struct { char codigo[24], categoria[64], poluente[16]; int aqi, tem_aqi; } Indice;

static int ler_indice(Js *j, Indice *x) {
    char k[40];
    int e;
    long long v;
    memset(x, 0, sizeof *x);
    if (!js_obj_abrir(j)) return 0;
    while ((e = js_obj_chave(j, k, sizeof k)) == 1) {
        if (!strcmp(k, "code")) {
            if (js_texto(j, x->codigo, sizeof x->codigo) == -1) return 0;
        } else if (!strcmp(k, "category")) {
            if (js_texto(j, x->categoria, sizeof x->categoria) == -1) return 0;
        } else if (!strcmp(k, "dominantPollutant")) {
            if (js_texto(j, x->poluente, sizeof x->poluente) == -1) return 0;
        } else if (!strcmp(k, "aqi")) {
            if (!js_inteiro(j, &v)) return 0;
            x->aqi = (int)v;
            x->tem_aqi = 1;
        } else if (!js_pular(j)) return 0;
    }
    return e == 0;
}

int clima_parse_ar(const char *json, ClimaAr *o) {
    memset(o, 0, sizeof *o);
    if (!json) return CLIMA_P_INVALIDO;
    Js j = { json, 0 };
    char k[40];
    int e, erro = 0, tem_br = 0, tem_u = 0;
    Indice br, u;
    if (!js_obj_abrir(&j)) return CLIMA_P_INVALIDO;
    while ((e = js_obj_chave(&j, k, sizeof k)) == 1) {
        if (!strcmp(k, "indexes")) {
            int e2;
            if (!js_arr_abrir(&j)) return CLIMA_P_INVALIDO;
            while ((e2 = js_arr_prox(&j)) == 1) {
                Indice x;
                if (!ler_indice(&j, &x)) return CLIMA_P_INVALIDO;
                /* proto3: aqi 0 vem sem a chave; a categoria diz que o índice está lá */
                if (!tem_br && !strcmp(x.codigo, "bra_saopaulo") && (x.tem_aqi || x.categoria[0])) { br = x; tem_br = 1; }
                if (!tem_u && !strcmp(x.codigo, "uaqi") && (x.tem_aqi || x.categoria[0])) { u = x; tem_u = 1; }
            }
            if (e2) return CLIMA_P_INVALIDO;
        } else if (!strcmp(k, "error")) {
            erro = 1;
            if (!ler_erro(&j, &o->codigo, o->status, sizeof o->status)) return CLIMA_P_INVALIDO;
        } else if (!js_pular(&j)) return CLIMA_P_INVALIDO;
    }
    if (e) return CLIMA_P_INVALIDO;
    if (erro) return CLIMA_P_ERRO;
    if (!tem_br && !tem_u) return CLIMA_P_INVALIDO;
    const Indice *x = tem_br ? &br : &u;
    o->aqi = x->aqi;
    o->br = tem_br;
    o->nivel = tem_br ? nivel_br(x->categoria, x->aqi) : x->aqi >= 60 ? 1 : x->aqi >= 40 ? 2 : 3;
    memcpy(o->categoria, x->categoria, sizeof o->categoria);
    memcpy(o->poluente, x->poluente, sizeof o->poluente);
    return CLIMA_P_OK;
}

int clima_nivel_ar(int nivel) {
    return nivel <= 0 ? CLIMA_COR_SEM : nivel == 1 ? CLIMA_COR_VERDE : nivel == 2 ? CLIMA_COR_AMARELO : CLIMA_COR_VERMELHO;
}

const char *clima_texto_ar(int nivel) {
    static const char *const t[] = { "", "bom", "moderado", "ruim", "muito ruim", "p\xc3\xa9ssimo" };
    return nivel >= 1 && nivel <= 5 ? t[nivel] : t[0];
}

const char *clima_poluente(const char *codigo) {
    static const char *const p[][2] = {
        { "pm10", "poeira\xc2\xa0PM10" }, { "pm25", "part\xc3\xad" "culas finas" }, { "o3", "oz\xc3\xb4nio" },
        { "no2", "NO\xe2\x82\x82" }, { "so2", "SO\xe2\x82\x82" }, { "co", "mon\xc3\xb3xido de carbono" },
    };
    for (unsigned i = 0; codigo && i < sizeof p / sizeof p[0]; i++)
        if (!strcmp(codigo, p[i][0])) return p[i][1];
    return NULL;
}

unsigned clima_icone(const char *tipo, int dia) {
    if (!tipo || !tipo[0]) return 0;
    if (strstr(tipo, "THUNDER")) return 0x26C8;                       /* ⛈ */
    if (strstr(tipo, "RAIN") || strstr(tipo, "SHOWER")) return 0x2602; /* ☂ */
    if (strstr(tipo, "SNOW")) return 0x2744;                          /* ❄ */
    if (strstr(tipo, "PARTLY")) return 0x26C5;                        /* ⛅ */
    if (strstr(tipo, "CLOUDY")) return 0x2601;                        /* ☁ */
    if (strstr(tipo, "CLEAR")) return dia ? 0x2600 : 0x263E;          /* ☀ ☾ */
    return 0;
}

/* ---------- rodapé ---------- */

static int utf8(unsigned u, char *o) {
    if (u < 0x80) { o[0] = (char)u; return 1; }
    if (u < 0x800) { o[0] = (char)(0xC0 | u >> 6); o[1] = (char)(0x80 | (u & 63)); return 2; }
    o[0] = (char)(0xE0 | u >> 12); o[1] = (char)(0x80 | (u >> 6 & 63)); o[2] = (char)(0x80 | (u & 63));
    return 3;
}

int clima_rodape_partes(const ClimaRodape *r, char partes[CLIMA_N_PARTES][48]) {
    int m = 0;
    for (int i = 0; i < CLIMA_N_PARTES; i++) partes[i][0] = 0;
    if (r->tem_atual) {
        int n = snprintf(partes[CLIMA_PT_TEMP], 48, " %d\xc2\xb0", r->temp);
        if (r->icone && r->icone < 0x10000 && n > 0 && n < 40) {
            partes[CLIMA_PT_TEMP][n++] = ' ';
            n += utf8(r->icone, partes[CLIMA_PT_TEMP] + n);
            partes[CLIMA_PT_TEMP][n] = 0;
        }
        snprintf(partes[CLIMA_PT_CHUVA], 48, " \xc2\xb7 chuva %d%%", r->pct);
        m |= 1 << CLIMA_PT_TEMP | 1 << CLIMA_PT_CHUVA;
    }
    if (r->ar_nivel >= 1 && r->ar_nivel <= 5) {
        snprintf(partes[CLIMA_PT_AR], 48, " \xc2\xb7 ar %s", clima_texto_ar(r->ar_nivel));
        m |= 1 << CLIMA_PT_AR;
    }
    return m;
}

int clima_rodape_caber(const int larg[], int n, int disp) {
    static const int ordem[CLIMA_N_PARTES] = { CLIMA_PT_AR, CLIMA_PT_CHUVA, CLIMA_PT_TEMP };
    int m = 0, total = 0;
    for (int i = 0; i < n && i < CLIMA_N_PARTES; i++)
        if (larg[i] > 0) { m |= 1 << i; total += larg[i]; }
    for (int k = 0; k < CLIMA_N_PARTES && total > disp; k++)
        if (m & 1 << ordem[k]) { m &= ~(1 << ordem[k]); total -= larg[ordem[k]]; }
    return m;
}

/* ---------- avisos ---------- */

int clima_chuva_decidir(const ClimaHoras *h, long long agora_utc, int limiar, long long *chuva_ate, ClimaChuva *out) {
    int i = 0;
    for (; i < h->n; i++)
        if (h->h[i].pct >= limiar && h->h[i].inicio_utc > agora_utc - 3600 && h->h[i].inicio_utc <= agora_utc + 7200) break;
    if (i == h->n) return 0;
    long long r = h->h[i].inicio_utc, fim = r + 3600;
    for (int k = i + 1; k < h->n && h->h[k].inicio_utc == fim && h->h[k].pct >= limiar; k++) fim += 3600;
    if (r <= *chuva_ate) { /* a mesma chuva: calado, só estica */
        if (fim > *chuva_ate) *chuva_ate = fim;
        return 0;
    }
    *chuva_ate = fim;
    out->inicio_utc = r;
    out->hora_local = h->h[i].hora_local;
    out->ja_chovendo = r <= agora_utc;
    return 1;
}

void texto_chuva(const ClimaChuva *c, char *out, int max) {
    if (c->ja_chovendo) snprintf(out, (size_t)max, "J\xc3\xa1 t\xc3\xa1 chovendo l\xc3\xa1 fora, leva guarda-chuva\xc2\xa0\xe2\x98\x82");
    else snprintf(out, (size_t)max, "Vai chover \xc3\xa0s %dh, leva guarda-chuva\xc2\xa0\xe2\x98\x82", c->hora_local);
}

int clima_ar_decidir(ClimaArEstado *e, int nivel, int hoje) {
    int cor = clima_nivel_ar(nivel);
    if (hoje != e->dia) { /* dia novo: a base volta a verde */
        e->dia = hoje;
        e->avisado = CLIMA_COR_VERDE;
        e->melhor_seguidas = 0;
    }
    if (e->avisado < CLIMA_COR_VERDE) e->avisado = CLIMA_COR_VERDE;
    if (cor == CLIMA_COR_SEM) return 0;
    if (cor > e->avisado) {
        e->avisado = cor;
        e->melhor_seguidas = 0;
        return cor;
    }
    if (cor == e->avisado) { e->melhor_seguidas = 0; return 0; }
    if (++e->melhor_seguidas >= 2) { /* 2 leituras seguidas abaixo: o avisado desce */
        e->avisado = cor;
        e->melhor_seguidas = 0;
    }
    return 0;
}

void texto_ar(int nivel, const char *poluente, char *out, int max) {
    if (clima_nivel_ar(nivel) == CLIMA_COR_AMARELO) {
        snprintf(out, (size_t)max, "O ar piorou em Vit\xc3\xb3ria (moderado). Se for sair, vai com calma.");
        return;
    }
    static const char *const ruim[] = { "Ar ruim", "Ar muito ruim", "Ar p\xc3\xa9ssimo" };
    const char *r = ruim[nivel >= 5 ? 2 : nivel == 4 ? 1 : 0], *p = clima_poluente(poluente);
    if (p) snprintf(out, (size_t)max, "%s em Vit\xc3\xb3ria agora (%s). Melhor janela fechada.", r, p);
    else snprintf(out, (size_t)max, "%s em Vit\xc3\xb3ria agora. Melhor janela fechada.", r);
}

/* ---------- cota ---------- */

int clima_cota_pode(const PonteCota *c, int hoje, int quantas, int max) {
    int n = hoje > c->dia ? 0 : c->n; /* relógio voltando (hoje < dia) fica com o que já gastou */
    return quantas > 0 && n + quantas <= max;
}

void clima_cota_usar(PonteCota *c, int hoje, int quantas) {
    if (hoje > c->dia) { c->dia = hoje; c->n = 0; }
    c->n += quantas;
}

void clima_cota_esgotar(PonteCota *c, int hoje, int max) {
    if (hoje > c->dia) c->dia = hoje;
    c->n = max;
}

/* ---------- agenda ---------- */

static int vencido(unsigned long long agora, unsigned long long t, unsigned long long espera) {
    return !t || (agora >= t && agora - t >= espera);
}

int clima_agenda(const ClimaAgenda *a) {
    if (!a->ligado || a->pausa || a->noite) return 0;
    static const int min[3] = { CLIMA_ATUAL_MIN, CLIMA_HORAS_MIN, CLIMA_AR_MIN }, bit[3] = { CLIMA_J_ATUAL, CLIMA_J_HORAS, CLIMA_J_AR };
    int quer[3] = { a->widget, a->widget || a->avisar_chuva, a->widget || a->avisar_ar }, j = 0;
    for (int i = 0; i < 3; i++) {
        int s = (a->ciclo_min > 0 ? a->ciclo_min : min[i]) * 60;
        if (quer[i] && !a->pedindo[i] && vencido(a->agora, a->t[i], ponte_espera_ms(s, a->falhas[i]))) j |= bit[i];
    }
    return j;
}

#include "camera.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const Camera CAMERAS[N_CAMERAS] = {
    { CAM_VITORIA, "Vit\xc3\xb3ria - Enseada", "Vit\xc3\xb3ria",
      "https://www.climaaovivo.com.br/es/vitoria-golden-tulip-porto-vitoria", "es_vitoria-1/last/vitoria1.es_now.jpg",
      NULL, NULL, "camera", 60, CAM_PARADA_S, CAM_LARG_MIN, CAM_LARG_MAX, CAM_LARG_MIN },
    /* Windy: a foto muda a cada ~10 min, então "parada" só depois de 30 */
    { CAM_NOROESTE, "Vit\xc3\xb3ria - Noroeste", "Vit\xc3\xb3ria - Noroeste", NULL, NULL,
      "https://imgproxy.windy.com/_/full/plain/current/1793918391/original.jpg?v=2", "Windy.com", "camera_noroeste", 600,
      1800, 288, CAM_HD_W, 384 },
    { CAM_JABOUR, "Vit\xc3\xb3ria - Jabour", "Jabour", NULL, NULL,
      "https://imgproxy.windy.com/_/full/plain/current/1793906941/original.jpg?v=2", "Windy.com", "camera_jabour", 600,
      1800, 288, CAM_HD_W, 384 },
};

int cam_rodizio(int inicio, unsigned tentadas) {
    if (inicio < 0 || inicio >= N_CAMERAS) inicio = 0;
    for (int i = 0; i < N_CAMERAS; i++) {
        int k = (inicio + i) % N_CAMERAS;
        if (!(tentadas & 1u << k)) return k;
    }
    return -1;
}

int cam_reduzir(int w, int h, int max_w, int max_h, int *rw, int *rh) {
    if (w <= 0 || h <= 0 || max_w <= 0 || max_h <= 0) return 0;
    *rw = w;
    *rh = h;
    if ((long long)w * max_h > (long long)h * max_w) { /* mais larga que a caixa: a largura manda */
        if (w > max_w) { *rw = max_w; *rh = (int)(((long long)h * max_w + w / 2) / w); }
    } else if (h > max_h) {
        *rh = max_h;
        *rw = (int)(((long long)w * max_h + h / 2) / h);
    }
    if (*rw < 1) *rw = 1;
    if (*rh < 1) *rh = 1;
    return 1;
}

/* ---------- a URL da foto ---------- */

int cam_desescapar(char *s) {
    char *o = s;
    for (const char *p = s; *p;) {
        if (p[0] == '\\' && p[1] == '\\') { *o++ = '\\'; p += 2; } /* barra escapada: o que vem depois é texto */
        else if (!strncmp(p, "\\u0026", 6)) { *o++ = '&'; p += 6; }
        else if (p[0] == '\\' && p[1] == '/') { *o++ = '/'; p += 2; }
        else if (!strncmp(p, "&amp;", 5)) { *o++ = '&'; p += 5; }
        else *o++ = *p++;
    }
    *o = 0;
    return (int)(o - s);
}

static int url_limpa(const char *s, int n) {
    for (int i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c <= 0x20 || c >= 0x7F || strchr("\"'<>\\`", c)) return 0;
    }
    return 1;
}

int cam_extrair_url(const char *html, const char *marcador, char *out, int max) {
    int nh = (int)strlen(CAM_HOST), nm = (int)strlen(marcador);
    if (!html || !nm || max < 1) return 0;
    for (const char *m = strstr(html, marcador); m; m = strstr(m + 1, marcador)) {
        const char *a = m; /* as aspas que abrem a string onde o marcador está */
        while (a > html && a[-1] != '"' && m - a < CAM_URL_MAX) a--;
        if (a == html || a[-1] != '"') continue;
        const char *f = strchr(m, '"');
        if (!f || f - a >= CAM_URL_MAX) continue;
        char tmp[CAM_URL_MAX];
        int n = (int)(f - a);
        memcpy(tmp, a, (size_t)n);
        tmp[n] = 0;
        n = cam_desescapar(tmp);
        if (n >= max || n < nh + nm || strncmp(tmp, CAM_HOST, (size_t)nh) || strncmp(tmp + nh, marcador, (size_t)nm))
            continue;
        if (tmp[nh + nm] && tmp[nh + nm] != '?') continue;
        if (!url_limpa(tmp, n)) continue;
        memcpy(out, tmp, (size_t)n + 1);
        return n;
    }
    return 0;
}

/* dias desde 01/01/1970 (calendário gregoriano) */
static long long dias(int a, int m, int d) {
    a -= m <= 2;
    long long era = (a >= 0 ? a : a - 399) / 400;
    int ano = a - (int)(era * 400), mm = m + (m > 2 ? -3 : 9);
    int dia_ano = (153 * mm + 2) / 5 + d - 1, dia_era = ano * 365 + ano / 4 - ano / 100 + dia_ano;
    return era * 146097 + dia_era - 719468;
}

static long long instante(int a, int mes, int d, int h, int mi, int s) {
    if (a < 1970 || mes < 1 || mes > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || s > 60 || h < 0 || mi < 0 || s < 0)
        return 0;
    return dias(a, mes, d) * 86400 + h * 3600 + mi * 60 + s;
}

/* valor do parâmetro nome= da query (depois de ? ou &); NULL se não tem */
static const char *parametro(const char *url, const char *nome) {
    size_t n = strlen(nome);
    for (const char *p = strchr(url, '?'); p; p = strchr(p + 1, '&'))
        if (!strncmp(p + 1, nome, n) && p[1 + n] == '=') return p + 2 + n;
    return NULL;
}

static int digitos(const char *s, int n) {
    int v = 0;
    for (int i = 0; i < n; i++) {
        if (s[i] < '0' || s[i] > '9') return -1;
        v = v * 10 + (s[i] - '0');
    }
    return v;
}

long long cam_url_expira(const char *url) {
    const char *d = parametro(url, "X-Amz-Date"), *e = parametro(url, "X-Amz-Expires");
    if (!d || !e) return 0;
    /* 20261214T165557Z */
    int a = digitos(d, 4), mes = digitos(d + 4, 2), dia = digitos(d + 6, 2), h = digitos(d + 9, 2),
        mi = digitos(d + 11, 2), s = digitos(d + 13, 2);
    if (a < 0 || mes < 0 || dia < 0 || d[8] != 'T' || h < 0 || mi < 0 || s < 0 || d[15] != 'Z') return 0;
    long long t = instante(a, mes, dia, h, mi, s), vale = 0;
    int k = 0;
    for (; e[k] >= '0' && e[k] <= '9' && k < 9; k++) vale = vale * 10 + (e[k] - '0');
    if (!t || !k || (e[k] && e[k] != '&')) return 0;
    return t + vale;
}

int cam_url_vale(long long expira, long long agora, int folga) {
    return expira > 0 && agora + folga < expira;
}

long long cam_last_modified(const char *v) {
    static const char *const meses = "JanFebMarAprMayJunJulAugSepOctNovDec";
    char mes[4] = "", zona[4] = "";
    int d, a, h, mi, s;
    if (!v || sscanf(v, "%*3s, %d %3s %d %d:%d:%d %3s", &d, mes, &a, &h, &mi, &s, zona) != 7 || strcmp(zona, "GMT"))
        return 0;
    const char *m = strlen(mes) == 3 ? strstr(meses, mes) : NULL;
    if (!m || (m - meses) % 3) return 0;
    return instante(a, (int)(m - meses) / 3 + 1, d, h, mi, s);
}

int cam_foto_parada(long long last_modified, long long agora) {
    return last_modified > 0 && agora - last_modified > CAM_PARADA_S;
}

int cam_parada(int camera, long long last_modified, long long agora) {
    int lim = camera >= 0 && camera < N_CAMERAS ? CAMERAS[camera].parada_s : CAM_PARADA_S;
    return last_modified > 0 && agora - last_modified > lim;
}

/* ---------- janela de casa ---------- */

CamGeo cam_janela_geo(int foto_w, int foto_h, int cel) {
    CamGeo g;
    int c = cel < 1 ? 1 : cel, borda = 3 * c; /* contorno (1 cel) + moldura (2 cel) */
    g.cel = c;
    int maco = foto_w * 15 / 70; /* ~15% do vidro, como antes, só que fora da foto */
    if (maco < 2 * c) maco = 2 * c;
    int vw = foto_w + 2 * maco;
    g.moldura = (Ret){ c, 0, c + 2 * borda + vw, borda + foto_h };
    g.vidro = (Ret){ c + borda, borda, c + borda + vw, borda + foto_h };
    g.foto = (Ret){ g.vidro.l + maco, g.vidro.t, g.vidro.r - maco, g.vidro.b };
    g.parapeito = (Ret){ 0, g.vidro.b, g.moldura.r + c, g.vidro.b + 3 * c };
    g.w = g.parapeito.r;
    g.h = g.parapeito.b;
    g.pes_y = g.parapeito.t;
    return g;
}

void cam_cortinas(const CamGeo *g, int abertura, int *esq, int *dir) {
    int vw = g->vidro.r - g->vidro.l, e0 = (vw + 1) / 2, d0 = vw - e0;
    int maco = g->foto.r > g->foto.l ? g->foto.l - g->vidro.l : vw * 15 / 100;
    if (maco < 2 * g->cel) maco = 2 * g->cel;
    if (maco > d0) maco = d0; /* vidro estreito: o maço não passa do meio */
    if (abertura < 0) abertura = 0;
    if (abertura > 1000) abertura = 1000;
    *esq = e0 - (e0 - maco) * abertura / 1000;
    *dir = d0 - (d0 - maco) * abertura / 1000;
}

unsigned cam_listra(int x, int cel) {
    if (cel < 1) cel = 1;
    if (x < 0) x = -x;
    return (x / cel) % 3 == 2 ? CAM_LISTRA : CAM_CORTINA;
}

int cam_posicionar(int pet_cx, int pet_w, const CamGeo *g, int seg_l, int seg_r, int *x, int *alvo_cx) {
    if (seg_r - seg_l < g->w) return 0;
    int vw = g->vidro.r - g->vidro.l, lado = seg_r - pet_cx >= pet_cx - seg_l ? 1 : -1;
    int terco = lado > 0 ? g->vidro.l + vw / 3 : g->vidro.r - vw / 3; /* chegada, em relação à janela */
    int xx = pet_cx + lado * pet_w - terco;
    if (xx > seg_r - g->w) xx = seg_r - g->w;
    if (xx < seg_l) xx = seg_l;
    *x = xx;
    *alvo_cx = xx + terco;
    return 1;
}

static void ev_fase(CamEvento *e, CamFase f, long long agora) {
    e->fase = f;
    e->t0 = agora;
    e->de = f == CAM_SAINDO ? e->alpha : e->abertura;
}

void cam_ev_iniciar(CamEvento *e, long long agora) {
    *e = (CamEvento){ CAM_ENTRANDO, agora, 0, 0, 0 };
}

int cam_ev_passo(CamEvento *e, long long agora, int chegou, int saiu) {
    CamEvento antes = *e;
    if (saiu && e->fase >= CAM_ENTRANDO && e->fase <= CAM_OLHANDO) ev_fase(e, CAM_FECHANDO, agora);
    long long dt = agora - e->t0;
    if (dt < 0) dt = 0;
    switch (e->fase) {
    case CAM_ENTRANDO:
        e->alpha = dt >= CAM_FADE_MS ? 255 : (int)(255 * dt / CAM_FADE_MS);
        if (dt >= CAM_FADE_MS) ev_fase(e, CAM_ABRINDO, agora);
        break;
    case CAM_ABRINDO:
        e->abertura = dt >= CAM_CORTINA_MS ? 1000 : (int)(1000 * dt / CAM_CORTINA_MS);
        if (dt >= CAM_CORTINA_MS) ev_fase(e, CAM_ABERTA, agora);
        break;
    case CAM_ABERTA:
        if (chegou) ev_fase(e, CAM_OLHANDO, agora);
        else if (dt >= CAM_CHEGAR_MS) ev_fase(e, CAM_FECHANDO, agora);
        break;
    case CAM_OLHANDO:
        if (dt >= CAM_OLHAR_MS) ev_fase(e, CAM_FECHANDO, agora);
        break;
    case CAM_FECHANDO: { /* no mesmo passo de sempre: de toda aberta, 1,2 s */
        long long dur = (long long)CAM_CORTINA_MS * e->de / 1000;
        e->abertura = dt >= dur ? 0 : e->de - (int)(e->de * dt / dur);
        if (dt >= dur) ev_fase(e, CAM_SAINDO, agora);
        break;
    }
    case CAM_SAINDO: {
        long long dur = (long long)CAM_FADE_MS * e->de / 255;
        e->alpha = dt >= dur ? 0 : e->de - (int)(e->de * dt / dur);
        if (dt >= dur) e->fase = CAM_INATIVO;
        break;
    }
    default:
        break;
    }
    return e->fase != antes.fase || e->abertura != antes.abertura || e->alpha != antes.alpha;
}

int cam_ev_precisa_timer(const CamEvento *e) {
    return e->fase == CAM_ENTRANDO || e->fase == CAM_ABRINDO || e->fase == CAM_FECHANDO || e->fase == CAM_SAINDO;
}

long long cam_ev_prazo(const CamEvento *e) {
    if (e->fase == CAM_ABERTA) return e->t0 + CAM_CHEGAR_MS;
    if (e->fase == CAM_OLHANDO) return e->t0 + CAM_OLHAR_MS;
    return 0;
}

int cam_pode_sortear(const CamCtx *c) {
    return c->ligada && !c->evento && c->livre && !c->oculto && !c->pergunta && !c->resposta &&
           !c->arrasto && !c->jogo && c->presente && !c->esperando && !c->sentar_fixo && !c->tabua && !c->escada;
}

int cam_pode_manual(const CamCtx *c) {
    return !c->evento && !c->oculto && !c->arrasto && !c->tabua && !c->escada;
}

int cam_intervalo_s(unsigned r, int falhas) {
    int s = CAM_MIN_S + (int)(r % (unsigned)(CAM_MAX_S - CAM_MIN_S + 1));
    for (; falhas > 0 && s < CAM_TETO_S; falhas--) s *= 2;
    return s > CAM_TETO_S ? CAM_TETO_S : s;
}

/* ---------- widget ---------- */

static int px96(int v, int dpi) { return (v * dpi + 48) / 96; }

static CamWidgetGeo geo(int dpi, int largura, int lmin, int lmax) {
    CamWidgetGeo g;
    if (dpi < 48) dpi = 96;
    if (largura < lmin) largura = lmin;
    if (largura > lmax) largura = lmax;
    int pad = px96(6, dpi), fw = px96(largura, dpi), fh = fw * 9 / 16, lh = px96(22, dpi), x = px96(16, dpi),
        dx = px96(4, dpi);
    g.larg = largura;
    g.borda = pad;
    g.w = fw + 2 * pad;
    g.h = pad + fh + lh;
    g.raio = px96(4, dpi);
    g.foto = (Ret){ pad, pad, pad + fw, pad + fh };
    g.linha = (Ret){ pad, pad + fh, g.w - pad, g.h };
    g.xis = (Ret){ g.foto.r - dx - x, g.foto.t + dx, g.foto.r - dx, g.foto.t + dx + x };
    return g;
}

static const Camera *cam_ou_enseada(int camera) {
    return &CAMERAS[camera >= 0 && camera < N_CAMERAS ? camera : CAM_VITORIA];
}

CamWidgetGeo cam_widget_geo(int dpi, int largura) { return geo(dpi, largura, CAM_LARG_MIN, CAM_LARG_MAX); }

CamWidgetGeo cam_widget_geo_cam(int camera, int dpi, int largura) {
    const Camera *c = cam_ou_enseada(camera);
    return geo(dpi, largura, c->larg_min, c->larg_max);
}

static int dentro(const Ret *r, int x, int y) { return x >= r->l && x < r->r && y >= r->t && y < r->b; }

int cam_widget_em(const CamWidgetGeo *g, int x, int y, int hover) {
    if (x < 0 || y < 0 || x >= g->w || y >= g->h) return CAM_W_FORA;
    int b = g->borda, c = 2 * b, h = x < b ? CAM_LADO_ESQ : x >= g->w - b ? CAM_LADO_DIR : 0,
        v = y < b ? CAM_LADO_CIMA : y >= g->h - b ? CAM_LADO_BAIXO : 0;
    if (h && !v) v = y < c ? CAM_LADO_CIMA : y >= g->h - c ? CAM_LADO_BAIXO : 0; /* perto da ponta: canto */
    if (v && !h) h = x < c ? CAM_LADO_ESQ : x >= g->w - c ? CAM_LADO_DIR : 0;
    if (h | v) return CAM_W_BORDA | h | v;
    return hover && dentro(&g->xis, x, y) ? CAM_W_FECHAR : CAM_W_CORPO;
}

int cam_widget_redim(int dpi, int larg0, int x0, int y0, int lados, int dx, int dy, Ret area, int *x, int *y) {
    return cam_widget_redim_cam(CAM_VITORIA, dpi, larg0, x0, y0, lados, dx, dy, area, x, y);
}

int cam_widget_redim_cam(int camera, int dpi, int larg0, int x0, int y0, int lados, int dx, int dy, Ret area, int *x,
                         int *y) {
    const Camera *c = cam_ou_enseada(camera);
    int lmin = c->larg_min, lmax = c->larg_max;
    if (dpi < 48) dpi = 96;
    CamWidgetGeo g0 = geo(dpi, larg0, lmin, lmax);
    int fw0 = g0.foto.r - g0.foto.l, fh0 = g0.foto.b - g0.foto.t, fw = fw0;
    int th = lados & (CAM_LADO_ESQ | CAM_LADO_DIR), tv = lados & (CAM_LADO_CIMA | CAM_LADO_BAIXO);
    int lh = lados & CAM_LADO_ESQ ? fw0 - dx : fw0 + dx;
    int lv = (lados & CAM_LADO_CIMA ? fh0 - dy : fh0 + dy) * 16 / 9;
    if (th || tv) /* no canto, a que mudou mais */
        fw = !tv || (th && abs(lh - fw0) >= abs(lv - fw0)) ? lh : lv;
    int larg = lados ? (fw * 96 + dpi / 2) / dpi : g0.larg;
    if (larg < lmin) larg = lmin;
    if (larg > lmax) larg = lmax;
    CamWidgetGeo g = geo(dpi, larg, lmin, lmax);
    if (area.r > area.l && area.b > area.t) /* nunca maior que a área útil */
        while (larg > lmin && (g.w > area.r - area.l || g.h > area.b - area.t))
            g = geo(dpi, --larg, lmin, lmax);
    *x = lados & CAM_LADO_ESQ ? x0 + g0.w - g.w : x0;
    *y = lados & CAM_LADO_CIMA ? y0 + g0.h - g.h : y0;
    return larg;
}

int cam_pos_valida(const Telas *t, int x, int y, int w, int h) {
    return w > 0 && h > 0 && tela_em(t, x + w / 2, y + h / 2) >= 0;
}

void cam_prender(const Telas *t, int *x, int *y, int w, int h) {
    if (t->n < 1) return;
    int cx = *x + w / 2, cy = *y + h / 2, k = tela_em(t, cx, cy);
    if (k < 0) { /* centro fora de qualquer tela: a mais próxima */
        long long dmin = LLONG_MAX;
        for (int i = 0; i < t->n; i++) {
            const Ret *r = &t->r[i];
            long long dx = cx < r->l ? r->l - cx : cx >= r->r ? cx - r->r + 1 : 0;
            long long dy = cy < r->t ? r->t - cy : cy >= r->b ? cy - r->b + 1 : 0;
            if (dx * dx + dy * dy < dmin) { dmin = dx * dx + dy * dy; k = i; }
        }
    }
    const Ret *m = &t->r[k];
    if (*x + w > m->r) *x = m->r - w;
    if (*x < m->l) *x = m->l;
    if (*y + h > m->b) *y = m->b - h;
    if (*y < m->t) *y = m->t;
}

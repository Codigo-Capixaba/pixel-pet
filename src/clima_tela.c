/* Tempo e qualidade do ar de Vitória: no rodapé dos widgets das câmeras e nos avisos de chuva e de ar. Incluído pelo
   main.c, no meio dele: usa os static de lá e não compila sozinho. clima_net.c consulta o Google numa thread e manda
   WM_CLIMA; clima_agendar (no ID_CLIMA) decide o que pedir. Sem a chave do Google nada disso aparece. */

#define CLIMA_CONFERE_MS 15000

static struct {
    int rodape, limiar;         /* [clima] rodape=, chuva_limiar= */
    int tem_chave;              /* [clima] ou [ponte] chave_arquivo= preenchido (o arquivo só é lido na thread) */
    ULONGLONG t[N_CLIMA];       /* GetTickCount64 do último pedido de cada um; 0 = nunca */
    int falhas[N_CLIMA], pedindo[N_CLIMA];
    ULONGLONG chegou[N_CLIMA];  /* da última resposta boa; 0 = nenhuma */
    ClimaAtual atual;
    ClimaAr ar;
    long long chuva_ate;        /* [clima] chuva_ate= (UTC): a chuva já avisada vai até aqui */
    ClimaArEstado ar_est;       /* [clima] ar_avisado=, ar_dia= */
} g_cl;

static void clima_ler_config(void) {
    WCHAR v[MAX_PATH];
    g_cl.rodape = GetPrivateProfileIntW(L"clima", L"rodape", 0, g_ini) != 0;
    g_cl.limiar = (int)GetPrivateProfileIntW(L"clima", L"chuva_limiar", CLIMA_LIMIAR, g_ini);
    if (g_cl.limiar < 1 || g_cl.limiar > 100) g_cl.limiar = CLIMA_LIMIAR;
    GetPrivateProfileStringW(L"clima", L"chuva_ate", L"0", v, 32, g_ini);
    g_cl.chuva_ate = _wtoi64(v);
    g_cl.ar_est.avisado = (int)GetPrivateProfileIntW(L"clima", L"ar_avisado", 0, g_ini);
    g_cl.ar_est.dia = (int)GetPrivateProfileIntW(L"clima", L"ar_dia", 0, g_ini);
    g_cl.tem_chave = (GetPrivateProfileStringW(L"clima", L"chave_arquivo", L"", v, MAX_PATH, g_ini) && v[0]) ||
                     (GetPrivateProfileStringW(L"ponte", L"chave_arquivo", L"", v, MAX_PATH, g_ini) && v[0]);
}

static int clima_rodape_ativo(void) { return g_cl.rodape && g_cl.tem_chave; }

/* a bolinha do rodapé: a cor do ar; cinza sem dado; laranja com o rodapé desligado */
static unsigned clima_bolinha(void) {
    if (!clima_rodape_ativo()) return 0xD97757;
    int ok = g_cl.chegou[CLIMA_AR] && GetTickCount64() - g_cl.chegou[CLIMA_AR] < CLIMA_JANELA_S * 1000ULL;
    return CLIMA_COR[ok ? clima_nivel_ar(g_cl.ar.nivel) : CLIMA_COR_SEM];
}

/* " 28° ⛅ · chuva 15% · ar bom" de x até lim na linha l: o que não cabe sai (o ar, depois a chuva, por último a
   temperatura); dado com mais de CLIMA_JANELA_S some */
static void cam_rodape_clima(HDC dc, HFONT sim, int x, int lim, Ret l) {
    ULONGLONG t = GetTickCount64();
    int at = g_cl.chegou[CLIMA_ATUAL] && t - g_cl.chegou[CLIMA_ATUAL] < CLIMA_JANELA_S * 1000ULL;
    int ar = g_cl.chegou[CLIMA_AR] && t - g_cl.chegou[CLIMA_AR] < CLIMA_JANELA_S * 1000ULL;
    ClimaRodape rr = { .tem_atual = at, .temp = clima_arredondar(g_cl.atual.temp), .pct = g_cl.atual.pct,
                       .ar_nivel = ar ? g_cl.ar.nivel : 0 }; /* o ícone vai à parte, na fonte de símbolos */
    char p8[CLIMA_N_PARTES][48];
    WCHAR p[CLIMA_N_PARTES][48];
    int m = clima_rodape_partes(&rr, p8), larg[CLIMA_N_PARTES] = { 0 }, txt[CLIMA_N_PARTES] = { 0 };
    SIZE sz;
    for (int i = 0; i < CLIMA_N_PARTES; i++) {
        p[i][0] = 0;
        if (!(m & 1 << i) || MultiByteToWideChar(CP_UTF8, 0, p8[i], -1, p[i], 48) <= 0) continue;
        GetTextExtentPoint32W(dc, p[i], lstrlenW(p[i]), &sz);
        larg[i] = txt[i] = sz.cx;
    }
    WCHAR ic[2] = { at ? (WCHAR)clima_icone(g_cl.atual.tipo, g_cl.atual.dia) : 0, 0 };
    int esp = 0;
    if (ic[0] && sim) { /* sem o desenho na fonte (quadradinho): fica só "28°" */
        GetTextExtentPoint32W(dc, L" ", 1, &sz);
        esp = sz.cx;
        HGDIOBJ f0 = SelectObject(dc, sim);
        WORD gi = 0xFFFF;
        if (GetGlyphIndicesW(dc, ic, 1, &gi, GGI_MARK_NONEXISTING_GLYPHS) != 1 || gi == 0xFFFF) ic[0] = 0;
        else {
            GetTextExtentPoint32W(dc, ic, 1, &sz);
            larg[CLIMA_PT_TEMP] += esp + sz.cx;
        }
        SelectObject(dc, f0);
    } else ic[0] = 0;
    m = clima_rodape_caber(larg, CLIMA_N_PARTES, lim - x);
    for (int i = 0; i < CLIMA_N_PARTES; i++) {
        if (!(m & 1 << i)) continue;
        cam_texto(dc, p[i], (Ret){ x, l.t, lim, l.b }, i == CLIMA_PT_TEMP ? 0xC9D1D9 : 0x8B949E, DT_LEFT);
        if (i == CLIMA_PT_TEMP && ic[0]) {
            HGDIOBJ f0 = SelectObject(dc, sim);
            cam_texto(dc, ic, (Ret){ x + txt[i] + esp, l.t, lim, l.b }, 0xC9D1D9, DT_LEFT);
            SelectObject(dc, f0);
        }
        x += larg[i];
    }
}

static void clima_agendar(void) {
    if (!g_ligado || !g_cl.tem_chave) return;
    LASTINPUTINFO li = { sizeof li, 0 };
    GetLastInputInfo(&li);
    ULONGLONG agora = GetTickCount64();
    ClimaAgenda a = { .ligado = 1, .avisar_chuva = g_ao[AO_CHUVA], .avisar_ar = g_ao[AO_AR],
                      .pausa = GetTickCount() - li.dwTime > OCIOSO_MS, .noite = rotina_agora() == ROT_NOITE, .agora = agora };
    for (int k = 0; k < N_CAMERAS; k++) a.widget |= g_cl.rodape && g_cams[k].wnd;
    for (int i = 0; i < N_CLIMA; i++) {
        a.t[i] = g_cl.t[i];
        a.falhas[i] = g_cl.falhas[i];
        a.pedindo[i] = g_cl.pedindo[i];
    }
    int j = clima_agenda(&a);
    if (!j || !clima_net_pedir(g_wnd, WM_CLIMA, j)) return;
    for (int i = 0; i < N_CLIMA; i++)
        if (j & 1 << i) {
            g_cl.pedindo[i] = 1;
            g_cl.t[i] = agora;
        }
}

static void clima_gravar_int(const WCHAR *chave, long long v) {
    WCHAR t[32];
    _snwprintf(t, NQ(t) - 1, L"%lld", v);
    t[NQ(t) - 1] = 0;
    WritePrivateProfileStringW(L"clima", chave, t, g_ini);
}

/* a chuva chegando (previsão nova): no máximo um aviso por evento */
static void clima_avaliar_chuva(const ClimaHoras *h, long long agora_utc) {
    if (!g_ao[AO_CHUVA] || rotina_agora() == ROT_NOITE) return;
    long long antes = g_cl.chuva_ate;
    ClimaChuva c;
    if (clima_chuva_decidir(h, agora_utc, g_cl.limiar, &g_cl.chuva_ate, &c)) {
        Aviso a = { .tipo = AV_CHUVA };
        long long ini = c.inicio_utc > agora_utc ? c.inicio_utc : agora_utc; /* já chovendo: 30 min a partir de agora */
        a.expira = relogio() + (ini + 1800 - agora_utc);
        texto_chuva(&c, a.texto, sizeof a.texto);
        fila_por(&g_fila, &a);
    }
    if (g_cl.chuva_ate != antes) clima_gravar_int(L"chuva_ate", g_cl.chuva_ate);
}

/* o ar piorou de cor: um aviso (o que ainda esperava na fila sai) */
static void clima_avaliar_ar(const ClimaAr *ar) {
    if (!g_ao[AO_AR] || rotina_agora() == ROT_NOITE) return;
    ClimaArEstado antes = g_cl.ar_est;
    int cor = clima_ar_decidir(&g_cl.ar_est, ar->nivel, (int)(relogio() / 86400));
    if (cor) {
        for (int i = 0; i < g_fila.n;)
            if (g_fila.a[i].tipo == AV_AR) fila_tirar(&g_fila, i, NULL);
            else i++;
        Aviso a = { .tipo = AV_AR, .expira = relogio() + 3600 };
        texto_ar(ar->nivel, ar->poluente, a.texto, sizeof a.texto);
        fila_por(&g_fila, &a);
    }
    if (g_cl.ar_est.avisado != antes.avisado) clima_gravar_int(L"ar_avisado", g_cl.ar_est.avisado);
    if (g_cl.ar_est.dia != antes.dia) clima_gravar_int(L"ar_dia", g_cl.ar_est.dia);
}

/* a resposta da thread (os trabalhos pedidos juntos) */
static void clima_chegou(int trab, ClimaRes *r) {
    ULONGLONG agora = GetTickCount64();
    for (int i = 0; i < N_CLIMA; i++)
        if (trab & 1 << i) {
            g_cl.pedindo[i] = 0;
            if (!r) g_cl.falhas[i]++;
        }
    if (!r) return;
    for (int i = 0; i < N_CLIMA; i++) {
        if (!(trab & 1 << i)) continue;
        if (r->res[i] == CLIMA_P_OK) {
            g_cl.falhas[i] = 0;
            g_cl.chegou[i] = agora;
        } else if (r->motivo[i] == CLIMA_R_FALHOU) g_cl.falhas[i]++;
        /* sem chave ou sem cota não é falha de rede: tenta de novo no próximo intervalo */
    }
    if (r->res[CLIMA_ATUAL] == CLIMA_P_OK) g_cl.atual = r->atual;
    if (r->res[CLIMA_AR] == CLIMA_P_OK) g_cl.ar = r->ar;
    if (r->res[CLIMA_HORAS] == CLIMA_P_OK) clima_avaliar_chuva(&r->horas, cam_agora_utc());
    if (r->res[CLIMA_AR] == CLIMA_P_OK) clima_avaliar_ar(&r->ar);
    free(r);
    for (int k = 0; k < N_CAMERAS; k++) cam_render(k);
}

static void clima_configurar(void) {
    if (g_ligado && !g_extra && g_cl.tem_chave && (g_cl.rodape || g_ao[AO_CHUVA] || g_ao[AO_AR])) {
        SetTimer(g_wnd, ID_CLIMA, CLIMA_CONFERE_MS, NULL);
        clima_agendar();
    } else KillTimer(g_wnd, ID_CLIMA);
}

static void clima_alternar_rodape(void) {
    g_cl.rodape = !g_cl.rodape;
    clima_gravar_int(L"rodape", g_cl.rodape);
    clima_configurar();
    for (int k = 0; k < N_CAMERAS; k++) cam_render(k);
}

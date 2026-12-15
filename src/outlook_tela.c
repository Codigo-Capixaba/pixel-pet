/* Avisos de reunião e de e-mail do Outlook. Incluído pelo main.c depois do avisos_tela.c: usa os static de lá e não
   compila sozinho. Tudo fica só na memória, fora o texto que vai pro resumo (agente_tela.c), se ele foi ligado. */

#define OUTLOOK_AGENDA_MS 120000
#define OUTLOOK_EMAILS_MS 60000
#define OUTLOOK_VELHA_S   7200 /* agenda sem atualizar há mais que isso (Outlook fechado) não vale */
static struct { /* só o principal usa */
    ULONGLONG t_agenda, t_emails; /* GetTickCount64 do último pedido; 0 = nunca */
    long long lida;
    int n, feitos[OUTLOOK_REUNIOES];
    Reuniao r[OUTLOOK_REUNIOES];
} g_out;

static int agente_quer_email(void);
static int agente_resumir(const EmailNovo *e);

static int outlook_em_reuniao(void) { return g_ao[AO_REUNIOES] && reuniao_agora(g_out.r, g_out.n, relogio()); }

static void outlook_agendar(void) {
    ULONGLONG t = GetTickCount64();
    int o = 0;
    if (g_ao[AO_REUNIOES] && (!g_out.t_agenda || t - g_out.t_agenda >= OUTLOOK_AGENDA_MS)) o |= OUTLOOK_AGENDA;
    if (g_ao[AO_EMAILS] && (o || !g_out.t_emails || t - g_out.t_emails >= OUTLOOK_EMAILS_MS))
        o |= OUTLOOK_EMAILS; /* junto com a agenda: pedido sem ele zera o ponto de onde os e-mails continuam */
    if (!o) return;
    int corpo = o & OUTLOOK_EMAILS && agente_quer_email() ? OUTLOOK_CORPO : 0;
    WCHAR w[OUTLOOK_IGNORAR / 2];
    char ign[OUTLOOK_IGNORAR];
    GetPrivateProfileStringW(L"avisos", L"ignorar_remetentes", L"", w, NQ(w), g_ini);
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, ign, sizeof ign, NULL, NULL)) ign[0] = 0;
    if (!outlook_net_pedir(g_wnd, WM_OUTLOOK, o | corpo, ign)) return; /* o anterior ainda roda */
    if (o & OUTLOOK_EMAILS) g_out.t_emails = t;
    if (o & OUTLOOK_AGENDA) g_out.t_agenda = t;
}

static void outlook_chegou(OutlookRes *r) {
    if (!r) return;
    if (r->agenda_ok && g_ao[AO_REUNIOES]) {
        int f[OUTLOOK_REUNIOES] = { 0 };
        for (int i = 0; i < r->nr; i++) /* a mesma reunião lida de novo lembra o que já avisou */
            for (int j = 0; j < g_out.n; j++)
                if (r->r[i].inicio == g_out.r[j].inicio && !strcmp(r->r[i].assunto, g_out.r[j].assunto)) f[i] |= g_out.feitos[j];
        memcpy(g_out.feitos, f, sizeof f);
        memcpy(g_out.r, r->r, sizeof g_out.r);
        g_out.n = r->nr;
        g_out.lida = relogio();
    }
    if (r->ne && g_ao[AO_EMAILS] && !(r->ne == 1 && agente_resumir(&r->e[0]))) {
        Aviso a = { .tipo = AV_EMAIL, .expira = relogio() + 4 * 3600 };
        char nomes[AVISO_NOMES][AVISO_NOME];
        if (r->ne == 1) texto_email(r->e[0].de, r->e[0].assunto[0] ? r->e[0].assunto : "(sem assunto)", a.texto, AVISO_TXT);
        else {
            for (int i = 0; i < AVISO_NOMES; i++) memcpy(nomes[i], r->e[i].de, AVISO_NOME);
            texto_emails_grupo((const char (*)[AVISO_NOME])nomes, r->ne, a.texto, AVISO_TXT);
        }
        fila_por(&g_fila, &a);
    }
    SecureZeroMemory(r, sizeof *r);
    free(r);
}

/* as do mesmo estágio vão no mesmo balão; de noite, marca sem avisar */
static void avaliar_outlook(long long agora) {
    static const struct { int est; TipoAviso tipo; int dura; } E[3] = {
        { ESTAGIO_60, AV_REUNIAO_60, -180 }, { ESTAGIO_3, AV_REUNIAO_3, 0 }, { ESTAGIO_0, AV_REUNIAO_0, 300 } };
    static Reuniao junta[3][OUTLOOK_REUNIOES];
    int nj[3] = { 0 };
    if (!g_ao[AO_EMAILS]) g_out.t_emails = 0;
    if (!g_ao[AO_REUNIOES]) {
        g_out.n = 0;
        g_out.t_agenda = 0;
    }
    outlook_agendar();
    if (g_out.n && agora - g_out.lida > OUTLOOK_VELHA_S) g_out.n = 0;
    for (int i = 0; i < g_out.n; i++) {
        int e = estagio_reuniao(g_out.r[i].inicio, agora, &g_out.feitos[i]);
        if (!e || rotina_agora() == ROT_NOITE) continue;
        int k = e == ESTAGIO_60 ? 0 : e == ESTAGIO_3 ? 1 : 2;
        junta[k][nj[k]++] = g_out.r[i];
    }
    for (int k = 0; k < 3; k++) {
        if (!nj[k]) continue;
        long long ini = junta[k][0].inicio;
        for (int i = 1; i < nj[k]; i++)
            if (junta[k][i].inicio < ini) ini = junta[k][i].inicio;
        Aviso a = { .tipo = E[k].tipo, .ref = ini, .expira = ini + E[k].dura };
        texto_reuniao(E[k].est, junta[k], nj[k], agora, a.texto, AVISO_TXT);
        fila_por(&g_fila, &a);
    }
}

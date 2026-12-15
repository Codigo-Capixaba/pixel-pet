/* Versículos do dia no balão. Incluído pelo main.c depois do lembretes_tela.c: usa os static de lá e não compila
   sozinho. O versiculos.txt é do usuário; sem ele, ou sem nenhuma linha boa, saem os que vêm com o pet (biblia.h). */

#define VERS_LINHAS 4096
#define VERS_ARQ    (1 << 20)
static struct { /* só o principal usa */
    char *txt;
    ULONGLONG mtime, tam;
    int n, ini[VERS_LINHAS], ordem[VERS_LINHAS];
    OrdemVers o;
    long long dia; /* o da agenda; 0 = montar */
    int hor[VERS_POR_DIA], nhor, prox;
} g_vers;

static void vers_gravar(const WCHAR *sec, const WCHAR *chave, int v) {
    WCHAR arq[MAX_PATH], t[16];
    arq_dados(arq, L"versiculos.ini");
    wsprintfW(t, L"%d", v);
    WritePrivateProfileStringW(sec, chave, t, arq);
}

static int vers_ler(const WCHAR *sec, const WCHAR *chave, int padrao) {
    WCHAR arq[MAX_PATH];
    arq_dados(arq, L"versiculos.ini");
    return (int)GetPrivateProfileIntW(sec, chave, padrao, arq);
}

static void vers_gravar_ordem(void) {
    vers_gravar(L"ordem", L"hash", (int)g_vers.o.hash);
    vers_gravar(L"ordem", L"semente", (int)g_vers.o.semente);
    vers_gravar(L"ordem", L"n", g_vers.o.n);
    vers_gravar(L"ordem", L"pos", g_vers.o.pos);
    vers_gravar(L"ordem", L"ultimo", g_vers.o.ultimo);
}

static void vers_soltar(void) {
    free(g_vers.txt);
    g_vers.txt = NULL;
    g_vers.n = 0;
    g_vers.mtime = g_vers.tam = 0;
}

/* relê o versiculos.txt se mudou; a ordem salva continua de onde parou se ele é o mesmo */
static void vers_carregar(void) {
    WCHAR arq[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA fa;
    arq_dados(arq, L"versiculos.txt");
    if (!GetFileAttributesExW(arq, GetFileExInfoStandard, &fa) || fa.nFileSizeHigh || fa.nFileSizeLow >= VERS_ARQ) {
        vers_soltar();
        return;
    }
    ULONGLONG mt = (ULONGLONG)fa.ftLastWriteTime.dwHighDateTime << 32 | fa.ftLastWriteTime.dwLowDateTime;
    if (g_vers.txt && mt == g_vers.mtime && fa.nFileSizeLow == g_vers.tam) return;
    char *b = malloc(VERS_ARQ);
    int lidos = b ? ler_pequeno(arq, b, VERS_ARQ) : -1;
    if (lidos < 0) { free(b); return; } /* sendo gravado: fica pra próxima */
    vers_soltar();
    g_vers.txt = b;
    g_vers.mtime = mt;
    g_vers.tam = fa.nFileSizeLow;
    g_vers.n = ler_versiculos(b, g_vers.ini, VERS_LINHAS);
    g_vers.o = (OrdemVers){ (unsigned)vers_ler(L"ordem", L"hash", 0), (unsigned)vers_ler(L"ordem", L"semente", 0),
                            vers_ler(L"ordem", L"n", -1), vers_ler(L"ordem", L"pos", 0), vers_ler(L"ordem", L"ultimo", -1) };
    if (versiculos_ordem(&g_vers.o, hash_texto(b, lidos), g_vers.n, GetTickCount() ^ (unsigned)relogio() * 2654435761u, g_vers.ordem))
        vers_gravar_ordem();
}

/* os horários de hoje: reaberto no mesmo dia, a mesma agenda; os que já passaram não voltam */
static void vers_montar_agenda(long long hoje, int seg) {
    int inicio = seg;
    if (vers_ler(L"agenda", L"dia", 0) == (int)hoje) inicio = vers_ler(L"agenda", L"inicio", seg);
    else {
        vers_gravar(L"agenda", L"dia", (int)hoje);
        vers_gravar(L"agenda", L"inicio", seg);
    }
    g_vers.nhor = versiculos_agenda((unsigned)hoje, inicio, g_vers.hor, VERS_POR_DIA);
    for (g_vers.prox = 0; g_vers.prox < g_vers.nhor && g_vers.hor[g_vers.prox] <= seg;) g_vers.prox++;
    g_vers.dia = hoje;
}

/* no Aviso.n: 0 em diante = linha do arquivo; VERS_BIBLIA - posição = dos que vêm com o pet */
#define VERS_BIBLIA (-2)

static int vers_da_biblia(Aviso *a) {
    int semente = vers_ler(L"biblia", L"semente", 0), pos = vers_ler(L"biblia", L"pos", 0);
    if (!semente) {
        semente = (int)(GetTickCount() ^ (unsigned)relogio() * 2654435761u) | 1;
        vers_gravar(L"biblia", L"semente", semente);
    }
    if (pos < 0) pos = 0; /* ini estragado */
    a->n = VERS_BIBLIA - pos;
    return biblia_versiculo((unsigned)semente, pos, a->texto, AVISO_TXT);
}

/* o da vez, sem avançar; 0 = não deu */
static int vers_proximo(Aviso *a) {
    vers_carregar();
    a->tipo = AV_VERSICULO;
    if (!g_vers.n) return vers_da_biblia(a);
    a->n = versiculo_da_vez(&g_vers.o, g_vers.ordem);
    return a->n >= 0 && versiculo_texto(g_vers.txt + g_vers.ini[a->n], a->texto, AVISO_TXT);
}

static void avaliar_versiculos(long long agora) {
    long long hoje = agora / 86400, devido = -1;
    int seg = (int)(agora % 86400);
    for (int i = 0; i < g_fila.n; i++) {
        if (g_fila.a[i].tipo != AV_VERSICULO) continue;
        CtxAviso c = avisos_contexto();
        if (!g_ao[AO_VERSICULOS] || versiculo_vencido(g_fila.a[i].ref, agora, &c)) fila_tirar(&g_fila, i, NULL);
        break; /* a fila só guarda um */
    }
    if (!g_ao[AO_VERSICULOS]) {
        if (g_vers.txt) vers_soltar();
        g_vers.dia = 0;
        return;
    }
    if (hoje != g_vers.dia) vers_montar_agenda(hoje, seg);
    while (g_vers.prox < g_vers.nhor && g_vers.hor[g_vers.prox] <= seg) devido = hoje * 86400 + g_vers.hor[g_vers.prox++];
    if (devido < 0) return;
    Aviso a = { .ref = devido, .expira = devido + VERS_ATRASO_S };
    if (vers_proximo(&a)) fila_por(&g_fila, &a);
}

/* a ordem só anda com o que apareceu de verdade */
static void versiculos_mostrou(int i) {
    if (i <= VERS_BIBLIA) {
        if (VERS_BIBLIA - i == vers_ler(L"biblia", L"pos", 0)) vers_gravar(L"biblia", L"pos", VERS_BIBLIA - i + 1);
        return;
    }
    if (i < 0 || i >= g_vers.n) return; /* o arquivo mudou no meio */
    versiculo_mostrado(&g_vers.o, g_vers.ordem, i);
    vers_gravar_ordem();
}

/* pedido no menu: aparece na hora, mesmo de noite ou em reunião */
static void versiculo_agora(void) {
    Aviso a = { .expira = relogio() + 600 };
    if (vers_proximo(&a)) avisos_mostrar(&a);
}

static void versiculos_editar(void) {
    WCHAR arq[MAX_PATH];
    arq_dados(arq, L"versiculos.txt");
    arq_criar(arq, "# Escreva aqui pra usar s\xc3\xb3 os seus; vazio, o pet sorteia os da B\xc3\xad" "blia Livre.\r\n"
                   "# Um vers\xc3\xad" "culo por linha: o texto, um travess\xc3\xa3o com espa\xc3\xa7os e a refer\xc3\xaancia.\r\n"
                   "# Exemplo (linha com # n\xc3\xa3o conta):\r\n"
                   "# O Senhor \xc3\xa9 o meu pastor; nada me faltar\xc3\xa1. \xe2\x80\x94 Salmos 23:1\r\n\r\n");
    arq_editar(arq);
}

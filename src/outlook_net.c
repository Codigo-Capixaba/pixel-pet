#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include "outlook_net.h"
#include <objbase.h>
#include <oleauto.h>
#include <stdlib.h>
#include <string.h>

#define PARADO_S  1800 /* sem conferir há mais que isso: os e-mails acumulados não viram aviso */
#define ITENS_MAX 100

static const GUID IID_DISP = { 0x00020400, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_NADA = { 0 };

/* propriedade ou método pelo nome; args na ordem invertida do COM. 1 = ok (ret é de quem chama) */
static int invocar(IDispatch *d, const WCHAR *nome, WORD tipo, VARIANT *args, int n, VARIANT *ret) {
    DISPID id, put = DISPID_PROPERTYPUT;
    OLECHAR *pn = (OLECHAR *)nome;
    VARIANT lixo;
    VariantInit(&lixo);
    if (ret) VariantInit(ret);
    if (!d || FAILED(IDispatch_GetIDsOfNames(d, &IID_NADA, &pn, 1, LOCALE_USER_DEFAULT, &id))) return 0;
    int grava = tipo == DISPATCH_PROPERTYPUT;
    DISPPARAMS p = { args, grava ? &put : NULL, (UINT)n, (UINT)grava };
    HRESULT h = IDispatch_Invoke(d, id, &IID_NADA, LOCALE_USER_DEFAULT, tipo, &p, ret ? ret : &lixo, NULL, NULL);
    VariantClear(&lixo);
    return SUCCEEDED(h);
}

static IDispatch *objeto(IDispatch *d, const WCHAR *nome, VARIANT *args, int n) { /* NULL = não veio */
    VARIANT v;
    if (!invocar(d, nome, DISPATCH_METHOD | DISPATCH_PROPERTYGET, args, n, &v)) return NULL;
    if (v.vt == VT_DISPATCH) return v.pdispVal;
    VariantClear(&v);
    return NULL;
}

static void soltar(IDispatch *d) { if (d) IDispatch_Release(d); }

static int numero(IDispatch *d, const WCHAR *nome, int padrao) {
    VARIANT v;
    if (!invocar(d, nome, DISPATCH_PROPERTYGET, NULL, 0, &v)) return padrao;
    int r = v.vt == VT_BOOL ? v.boolVal != 0 : v.vt == VT_I4 ? (int)v.lVal : v.vt == VT_I2 ? v.iVal : padrao;
    VariantClear(&v);
    return r;
}

static long long data(IDispatch *d, const WCHAR *nome) { /* -1 = sem data */
    VARIANT v;
    SYSTEMTIME s;
    if (!invocar(d, nome, DISPATCH_PROPERTYGET, NULL, 0, &v)) return -1;
    int ok = v.vt == VT_DATE && VariantTimeToSystemTime(v.date, &s);
    VariantClear(&v);
    return ok ? dias_civis(s.wYear, s.wMonth, s.wDay) * 86400 + s.wHour * 3600 + s.wMinute * 60 + s.wSecond : -1;
}

/* UTF-8 numa linha só, cortado em max - 1 bytes sem partir caractere */
static void texto(IDispatch *d, const WCHAR *nome, char *out, int max) {
    VARIANT v;
    out[0] = 0;
    if (!invocar(d, nome, DISPATCH_PROPERTYGET, NULL, 0, &v)) return;
    if (v.vt == VT_BSTR && v.bstrVal) {
        int n = WideCharToMultiByte(CP_UTF8, 0, v.bstrVal, -1, NULL, 0, NULL, NULL);
        char *b = n > 0 ? malloc((size_t)n) : NULL;
        if (b && WideCharToMultiByte(CP_UTF8, 0, v.bstrVal, -1, b, n, NULL, NULL)) {
            for (char *p = b; *p; p++)
                if ((unsigned char)*p < 0x20) *p = ' ';
            truncar_cp(b, max, out, max);
            SecureZeroMemory(b, (size_t)n);
        }
        free(b);
    }
    VariantClear(&v);
}

static unsigned id_item(IDispatch *d) {
    VARIANT v;
    unsigned h = 2166136261u;
    if (!invocar(d, L"EntryID", DISPATCH_PROPERTYGET, NULL, 0, &v)) return 0;
    if (v.vt == VT_BSTR && v.bstrVal)
        for (WCHAR *p = v.bstrVal; *p; p++) h = (h ^ *p) * 16777619u;
    VariantClear(&v);
    return h;
}

/* o Outlook lê as datas do filtro no formato do Windows do usuário, por minuto */
static void data_filtro(long long t, WCHAR *out) { /* out: 140 */
    int a, m, d, s = (int)(t % 86400);
    civil_de_dias(t / 86400, &a, &m, &d);
    SYSTEMTIME st = { .wYear = (WORD)a, .wMonth = (WORD)m, .wDay = (WORD)d, .wHour = (WORD)(s / 3600), .wMinute = (WORD)(s / 60 % 60) };
    WCHAR dia[64] = L"", hora[64] = L"";
    GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, dia, 64);
    GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &st, NULL, hora, 64);
    wsprintfW(out, L"%s %s", dia, hora);
}

static VARIANT v_txt(const WCHAR *s) { return (VARIANT){ .vt = VT_BSTR, .bstrVal = SysAllocString(s) }; }
static VARIANT v_sim(void) { return (VARIANT){ .vt = VT_BOOL, .boolVal = VARIANT_TRUE }; }

static IDispatch *itens_da_pasta(IDispatch *app, int pasta) {
    VARIANT mapi = v_txt(L"MAPI"), num = { .vt = VT_I4, .lVal = pasta };
    IDispatch *ns = objeto(app, L"GetNamespace", &mapi, 1), *p = objeto(ns, L"GetDefaultFolder", &num, 1);
    IDispatch *itens = objeto(p, L"Items", NULL, 0);
    VariantClear(&mapi);
    soltar(p);
    soltar(ns);
    return itens;
}

static IDispatch *filtrar(IDispatch *itens, const WCHAR *filtro) {
    VARIANT f = v_txt(filtro);
    IDispatch *r = objeto(itens, L"Restrict", &f, 1);
    VariantClear(&f);
    return r;
}

static void ler_agenda(IDispatch *app, long long agora, OutlookRes *r) {
    WCHAR a[140], b[140], f[400];
    IDispatch *itens = itens_da_pasta(app, 9); /* olFolderCalendar */
    VARIANT ordem = v_txt(L"[Start]"), sim = v_sim();
    /* a ordem vem antes: sem ela o Outlook não abre as repetições */
    int ok = invocar(itens, L"Sort", DISPATCH_METHOD, &ordem, 1, NULL) &&
             invocar(itens, L"IncludeRecurrences", DISPATCH_PROPERTYPUT, &sim, 1, NULL);
    VariantClear(&ordem);
    data_filtro(agora + 86400, a);
    data_filtro(agora, b);
    wsprintfW(f, L"[Start] < '%s' AND [End] > '%s'", a, b);
    IDispatch *sel = ok ? filtrar(itens, f) : NULL;
    r->agenda_ok = sel != NULL;
    IDispatch *it = objeto(sel, L"GetFirst", NULL, 0);
    for (int n = 0; it && n < ITENS_MAX && r->nr < OUTLOOK_REUNIOES; n++) {
        int st = numero(it, L"MeetingStatus", 0); /* 5 e 7 = cancelada; resposta 4 = recusada */
        if (!numero(it, L"AllDayEvent", 0) && st != 5 && st != 7 && numero(it, L"ResponseStatus", 0) != 4) {
            Reuniao x = { data(it, L"Start"), data(it, L"End"), "" };
            texto(it, L"Subject", x.assunto, sizeof x.assunto);
            if (x.inicio >= 0 && x.fim >= x.inicio) r->r[r->nr++] = x;
        }
        soltar(it);
        it = objeto(sel, L"GetNext", NULL, 0);
    }
    soltar(it);
    soltar(sel);
    soltar(itens);
}

static int ja_visto(OutlookEstado *e, unsigned id) {
    for (int i = 0; i < OUTLOOK_VISTOS; i++)
        if (e->ids[i] == id) return 1;
    e->ids[e->prox] = id;
    e->prox = (e->prox + 1) % OUTLOOK_VISTOS;
    return 0;
}

/* particular, pessoal, confidencial ou com restrição de uso: o texto não sai daqui; na dúvida, também não */
static int reservado(IDispatch *it) {
    char classe[64];
    texto(it, L"MessageClass", classe, sizeof classe); /* cifrado ou assinado é IPM.Note.SMIME... */
    return strcmp(classe, "IPM.Note") || numero(it, L"Sensitivity", -1) != 0 || numero(it, L"Permission", -1) != 0;
}

static void ler_emails(IDispatch *app, int com_corpo, const char *ignorar, long long agora, OutlookEstado *e, OutlookRes *r) {
    if (!e->visto || agora - e->visto > PARADO_S || agora < e->visto) *e = (OutlookEstado){ .visto = agora, .inicio = agora };
    WCHAR a[140], f[200];
    data_filtro(e->visto - 60, a);
    wsprintfW(f, L"[ReceivedTime] >= '%s'", a);
    IDispatch *itens = itens_da_pasta(app, 6), *sel = filtrar(itens, f); /* olFolderInbox */
    if (sel) {
        VARIANT arg[2] = { v_sim(), v_txt(L"[ReceivedTime]") }; /* do mais novo pro mais velho */
        invocar(sel, L"Sort", DISPATCH_METHOD, arg, 2, NULL);
        VariantClear(&arg[1]);
        IDispatch *it = objeto(sel, L"GetFirst", NULL, 0);
        for (int n = 0; it && n < ITENS_MAX; n++) {
            if (numero(it, L"Class", 0) == 43 && data(it, L"ReceivedTime") >= e->inicio && /* olMail */
                !ja_visto(e, id_item(it)) && numero(it, L"UnRead", 0)) {
                EmailNovo x = { 0 };
                char ender[256] = "";
                texto(it, L"SenderName", x.de, sizeof x.de);
                texto(it, L"Subject", x.assunto, sizeof x.assunto);
                if (ignorar[0]) texto(it, L"SenderEmailAddress", ender, sizeof ender);
                if (!remetente_ignorado(x.de, ender, ignorar)) {
                    if (com_corpo && !r->ne && !reservado(it)) texto(it, L"Body", x.corpo, sizeof x.corpo); /* só o primeiro vira resumo */
                    if (r->ne < AVISO_NOMES) r->e[r->ne] = x;
                    r->ne++;
                }
            }
            soltar(it);
            it = objeto(sel, L"GetNext", NULL, 0);
        }
        soltar(it);
        e->visto = agora;
    }
    soltar(sel);
    soltar(itens);
}

void outlook_ler(IDispatch *app, int o_que, const char *ignorar, long long agora, OutlookEstado *e, OutlookRes *r) {
    if (o_que & OUTLOOK_AGENDA) ler_agenda(app, agora, r);
    if (o_que & OUTLOOK_EMAILS) ler_emails(app, o_que & OUTLOOK_CORPO, ignorar, agora, e, r);
    else e->visto = 0; /* desligado: religar começa de agora */
}

/* ---------- a thread ---------- */

static HANDLE g_evento, g_thread;
static volatile LONG g_trab; /* != 0: pedido em andamento, e os campos abaixo são da thread */
static HWND g_dest;
static UINT g_msg;
static char g_ignorar[OUTLOOK_IGNORAR];

static DWORD WINAPI rodar(LPVOID nada) {
    static OutlookEstado e;
    (void)nada;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    for (;;) {
        WaitForSingleObject(g_evento, INFINITE);
        CLSID id;
        IUnknown *u = NULL;
        IDispatch *app = NULL;
        OutlookRes *r = NULL;
        SYSTEMTIME s;
        /* só o que já está aberto: GetActiveObject nunca inicia o Outlook */
        if (SUCCEEDED(CLSIDFromProgID(L"Outlook.Application", &id)) && SUCCEEDED(GetActiveObject(&id, NULL, &u)) &&
            SUCCEEDED(IUnknown_QueryInterface(u, &IID_DISP, (void **)&app)) && (r = calloc(1, sizeof *r)) != NULL) {
            GetLocalTime(&s);
            outlook_ler(app, (int)g_trab, g_ignorar,
                        dias_civis(s.wYear, s.wMonth, s.wDay) * 86400 + s.wHour * 3600 + s.wMinute * 60 + s.wSecond, &e, r);
        }
        soltar(app);
        if (u) IUnknown_Release(u);
        HWND h = g_dest;
        UINT m = g_msg;
        InterlockedExchange(&g_trab, 0);
        if (!PostMessageW(h, m, 0, (LPARAM)r)) free(r);
    }
}

int outlook_net_pedir(HWND h, UINT msg, int o_que, const char *ignorar) {
    if (!o_que || InterlockedCompareExchange(&g_trab, 0, 0)) return 0;
    if (!g_evento) g_evento = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (g_evento && !g_thread) g_thread = CreateThread(NULL, 0, rodar, NULL, 0, NULL);
    if (!g_thread) return 0;
    g_dest = h;
    g_msg = msg;
    lstrcpynA(g_ignorar, ignorar, OUTLOOK_IGNORAR);
    InterlockedExchange(&g_trab, o_que);
    SetEvent(g_evento);
    return 1;
}

/* Outlook de mentira (IDispatch em C) pra testar o outlook_net.c sem o programa instalado. */
#define COBJMACROS
#define UNICODE
#define _UNICODE
#include "../src/outlook_net.h"
#include <oleauto.h>
#include <string.h>
#include <wchar.h>
#include "outlook_falso.h"

typedef struct {
    int classe, lido, dia_todo, status, resposta;
    long long ini, fim;
    const WCHAR *id, *de, *ender, *assunto, *corpo, *tipo;
    int sensivel, restrito;
} Item;

enum { APP, SESSAO, PASTA, ITENS, ITEM };
typedef struct { const IDispatchVtbl *lpVtbl; int tipo, i; } Obj;

static Item g_cal[4], g_cx[6];
static int g_ncal, g_ncx, g_pasta, g_vivos, g_repeticoes, g_proibido, g_corpos;
static WCHAR g_filtro[400];

enum { GETNS, GETFOLDER, ITEMS, SORT, RECUR, RESTRICT, FIRST, NEXT, STATUS, ALLDAY, RESP, START, END, SUBJ, CLASSE, RECV, ID,
       UNREAD, DE, ENDER, CORPO, SENSIVEL, RESTRITO, TIPO, N_NOMES };
static const WCHAR *const NOMES[N_NOMES] = {
    L"GetNamespace", L"GetDefaultFolder", L"Items", L"Sort", L"IncludeRecurrences", L"Restrict", L"GetFirst", L"GetNext",
    L"MeetingStatus", L"AllDayEvent", L"ResponseStatus", L"Start", L"End", L"Subject", L"Class", L"ReceivedTime",
    L"EntryID", L"UnRead", L"SenderName", L"SenderEmailAddress",
    L"Body", L"Sensitivity", L"Permission", L"MessageClass" };

static HRESULT novo(int tipo, int i, VARIANT *r);
static HRESULT WINAPI f_qi(IDispatch *d, REFIID id, void **p) { (void)id; *p = d; return S_OK; }
static ULONG WINAPI f_ref(IDispatch *d) { (void)d; return 1; }
static ULONG WINAPI f_rel(IDispatch *d) {
    if (((Obj *)d)->tipo == APP) return 1;
    CoTaskMemFree(d);
    g_vivos--;
    return 0;
}
static HRESULT WINAPI f_cont(IDispatch *d, UINT *n) { (void)d; *n = 0; return S_OK; }
static HRESULT WINAPI f_info(IDispatch *d, UINT i, LCID l, ITypeInfo **t) { (void)d; (void)i; (void)l; (void)t; return E_NOTIMPL; }
static HRESULT WINAPI f_ids(IDispatch *d, REFIID id, LPOLESTR *n, UINT k, LCID l, DISPID *out) {
    (void)d; (void)id; (void)k; (void)l;
    for (int i = 0; i < N_NOMES; i++)
        if (!lstrcmpW(*n, NOMES[i])) { *out = i; return S_OK; }
    g_proibido++; /* a lista só tem leitura: nada de Send, Delete, Move... */
    return DISP_E_UNKNOWNNAME;
}

static HRESULT num(VARIANT *r, int v) { r->vt = VT_I4; r->lVal = v; return S_OK; }
static HRESULT logico(VARIANT *r, int v) { r->vt = VT_BOOL; r->boolVal = v ? VARIANT_TRUE : VARIANT_FALSE; return S_OK; }
static HRESULT txt(VARIANT *r, const WCHAR *s) { r->vt = VT_BSTR; r->bstrVal = SysAllocString(s); return S_OK; }
static HRESULT dt(VARIANT *r, long long t) { /* 25569 = 01/01/1970 */
    r->vt = VT_DATE;
    r->date = (double)t / 86400.0 + 25569.0;
    return S_OK;
}

static HRESULT WINAPI f_inv(IDispatch *d, DISPID id, REFIID x, LCID l, WORD tipo, DISPPARAMS *p, VARIANT *r, EXCEPINFO *e, UINT *u) {
    (void)x; (void)l; (void)e; (void)u;
    Obj *o = (Obj *)d;
    Item *it = o->tipo == ITEM ? &(g_pasta == 9 ? g_cal : g_cx)[o->i] : NULL;
    int n = g_pasta == 9 ? g_ncal : g_ncx;
    if ((tipo & DISPATCH_PROPERTYPUT) && id != RECUR) g_proibido++;
    switch (id) {
    case GETNS: return novo(SESSAO, 0, r);
    case GETFOLDER: g_pasta = (int)p->rgvarg[0].lVal; return novo(PASTA, 0, r);
    case ITEMS: return novo(ITENS, 0, r);
    case SORT: return S_OK;
    case RECUR: g_repeticoes = p->cNamedArgs == 1 && p->rgvarg[0].boolVal != 0; return S_OK;
    case RESTRICT: lstrcpynW(g_filtro, p->rgvarg[0].bstrVal, 400); return novo(ITENS, 0, r);
    case FIRST: case NEXT:
        if (id == FIRST) o->i = 0;
        if (o->i < n) return novo(ITEM, o->i++, r);
        r->vt = VT_DISPATCH;
        r->pdispVal = NULL;
        return S_OK;
    }
    if (!it) return E_FAIL;
    switch (id) {
    case STATUS: return num(r, it->status);
    case ALLDAY: return logico(r, it->dia_todo);
    case RESP: return num(r, it->resposta);
    case START: case RECV: return dt(r, it->ini);
    case END: return dt(r, it->fim);
    case SUBJ: return txt(r, it->assunto);
    case CLASSE: return num(r, it->classe);
    case ID: return txt(r, it->id);
    case UNREAD: return logico(r, !it->lido);
    case DE: return txt(r, it->de);
    case ENDER: return txt(r, it->ender);
    case CORPO: g_corpos++; return txt(r, it->corpo ? it->corpo : L"");
    case SENSIVEL: return num(r, it->sensivel);
    case TIPO: return txt(r, it->tipo ? it->tipo : L"IPM.Note");
    case RESTRITO: return num(r, it->restrito);
    }
    return E_FAIL;
}

static const IDispatchVtbl VT = { f_qi, f_ref, f_rel, f_cont, f_info, f_ids, f_inv };
static HRESULT novo(int tipo, int i, VARIANT *r) {
    Obj *o = CoTaskMemAlloc(sizeof *o);
    *o = (Obj){ &VT, tipo, i };
    g_vivos++;
    r->vt = VT_DISPATCH;
    r->pdispVal = (IDispatch *)o;
    return S_OK;
}

#define OK(c) do { if (!(c)) return __LINE__; } while (0)

int outlook_falso_rodar(void) {
    static OutlookRes r;
    static OutlookEstado e;
    Obj app = { &VT, APP, 0 };
    IDispatch *a = (IDispatch *)&app;
    long long T = dias_civis(2026, 12, 4) * 86400 + 10 * 3600;

    g_cal[0] = (Item){ .ini = T + 1800, .fim = T + 3600, .assunto = L"Reuni\x00e3o\tde\r\nprojeto" };
    g_cal[1] = (Item){ .ini = T, .fim = T + 86400, .dia_todo = 1, .assunto = L"Feriado" };
    g_cal[2] = (Item){ .ini = T + 60, .fim = T + 120, .status = 5, .assunto = L"Cancelada" };
    g_cal[3] = (Item){ .ini = T + 60, .fim = T + 120, .resposta = 4, .assunto = L"Recusada" };
    g_ncal = 4;
    outlook_ler(a, OUTLOOK_AGENDA, "", T, &e, &r);
    OK(r.agenda_ok && r.nr == 1 && r.ne == 0 && g_repeticoes);
    OK(r.r[0].inicio == T + 1800 && r.r[0].fim == T + 3600);
    OK(!strcmp(r.r[0].assunto, "Reuni\xc3\xa3o de  projeto"));
    OK(wcsstr(g_filtro, L"[Start] < '") && wcsstr(g_filtro, L"' AND [End] > '"));

    /* a primeira leitura não avisa o que já estava na caixa */
    g_cx[0] = (Item){ .classe = 43, .ini = T - 30, .id = L"velho", .de = L"Ana", .ender = L"a@x", .assunto = L"antes" };
    g_ncx = 1;
    memset(&r, 0, sizeof r);
    outlook_ler(a, OUTLOOK_EMAILS, "", T, &e, &r);
    OK(r.ne == 0);
    g_cx[1] = (Item){ .classe = 43, .ini = T + 10, .id = L"n1", .de = L"Jo\x00e3o", .ender = L"j@x", .assunto = L"Oi" };
    g_cx[2] = (Item){ .classe = 43, .ini = T + 20, .id = L"n2", .lido = 1, .de = L"Lido", .ender = L"", .assunto = L"x" };
    g_cx[3] = (Item){ .classe = 53, .ini = T + 20, .id = L"n3", .de = L"Convite", .ender = L"", .assunto = L"x" };
    g_cx[4] = (Item){ .classe = 43, .ini = T + 20, .id = L"n4", .de = L"Boletim", .ender = L"noreply@x", .assunto = L"x" };
    g_ncx = 5;
    outlook_ler(a, OUTLOOK_EMAILS, "noreply", T + 60, &e, &r);
    OK(r.ne == 1 && !strcmp(r.e[0].de, "Jo\xc3\xa3o") && !strcmp(r.e[0].assunto, "Oi"));
    memset(&r, 0, sizeof r);
    outlook_ler(a, OUTLOOK_EMAILS, "noreply", T + 120, &e, &r);
    OK(r.ne == 0); /* nenhum repete */

    /* Outlook fechado por muito tempo: começa de agora */
    g_cx[5] = (Item){ .classe = 43, .ini = T + 5000, .id = L"n5", .de = L"B", .ender = L"", .assunto = L"x" };
    g_ncx = 6;
    outlook_ler(a, OUTLOOK_EMAILS, "", T + 9000, &e, &r);
    OK(r.ne == 0);
    OK(g_corpos == 0); /* sem o resumo ligado, o texto do e-mail nem é lido */

    /* com ele: só o primeiro, e nunca o reservado */
    static WCHAR longo[6000];
    for (int i = 0; i < 5999; i++) longo[i] = 0xE7;
    static const struct { int sensivel, restrito; const WCHAR *corpo; int leu; const WCHAR *tipo; } C[] = {
        { 0, 0, L"Manda a\r\nplanilha", 1, NULL }, { 1, 0, L"x", 0, NULL }, { 2, 0, L"x", 0, NULL }, { 3, 0, L"x", 0, NULL }, { 0, 1, L"x", 0, NULL }, { 0, 0, longo, 1, NULL },
        { .corpo = L"x", .tipo = L"IPM.Note.SMIME" } };
    for (int i = 0; i < 7; i++) {
        WCHAR id[8];
        wsprintfW(id, L"c%d", i);
        e = (OutlookEstado){ .visto = T, .inicio = T };
        g_cx[0] = (Item){ .classe = 43, .ini = T + 10, .id = id, .de = L"Ana", .ender = L"", .assunto = L"x", .corpo = C[i].corpo,
                          .sensivel = C[i].sensivel, .restrito = C[i].restrito, .tipo = C[i].tipo };
        g_ncx = 1;
        g_corpos = 0;
        memset(&r, 0, sizeof r);
        outlook_ler(a, OUTLOOK_EMAILS | OUTLOOK_CORPO, "", T + 60, &e, &r);
        OK(r.ne == 1 && g_corpos == C[i].leu && !r.e[0].corpo[0] == !C[i].leu);
        if (!i) OK(!strcmp(r.e[0].corpo, "Manda a  planilha"));
        if (i == 5) OK(strlen(r.e[0].corpo) > 4000 && utf8_valido(r.e[0].corpo, (int)strlen(r.e[0].corpo)));
    }
    OK(g_vivos == 0 && g_proibido == 0);
    return 0;
}

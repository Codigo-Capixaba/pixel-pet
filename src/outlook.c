#include "outlook.h"

#include <stdio.h>
#include <string.h>

void texto_email(const char *nome, const char *texto, char *out, int max) {
    char n[EMAIL_NOME * 4 + 4], t[EMAIL_MAX * 4 + 4], limpo[EMAIL_MAX * 4 + 64];
    truncar_cp(nome && nome[0] ? nome : "E-mail", EMAIL_NOME, n, sizeof n);
    int k = 0;
    for (const char *p = texto; *p && k < (int)sizeof limpo - 1; p++) { /* uma linha só, espaços juntos */
        char c = *p == '\n' || *p == '\r' || *p == '\t' ? ' ' : *p;
        if (c == ' ' && (k == 0 || limpo[k - 1] == ' ')) continue;
        limpo[k++] = c;
    }
    while (k && limpo[k - 1] == ' ') k--;
    limpo[k] = 0;
    int resta = EMAIL_MAX - 4 - contar_codepoints(n); /* "📧 " + nome + ": " */
    truncar_cp(limpo, resta > 1 ? resta : 1, t, sizeof t);
    snprintf(out, (size_t)max, EMAIL_ICONE " %s: %s", n, t);
}

void texto_emails_grupo(const char nomes[][AVISO_NOME], int n, char *out, int max) {
    char a[3][AVISO_NOME];
    for (int i = 0; i < 3 && i < n; i++) truncar_cp(nomes[i][0] ? nomes[i] : "E-mail", 24, a[i], AVISO_NOME);
    if (n <= 1) snprintf(out, (size_t)max, "1 e-mail novo: %s", a[0]);
    else if (n == 2) snprintf(out, (size_t)max, "2 e-mails novos: %s e %s", a[0], a[1]);
    else if (n == 3) snprintf(out, (size_t)max, "3 e-mails novos: %s, %s e %s", a[0], a[1], a[2]);
    else snprintf(out, (size_t)max, "%d e-mails novos: %s, %s e mais %d", n, a[0], a[1], n - 2);
}

int estagio_reuniao(long long inicio, long long agora, int *feitos) {
    int e = agora >= inicio - 3600 && agora < inicio - 180 ? ESTAGIO_60
          : agora >= inicio - 180 && agora < inicio     ? ESTAGIO_3
          : agora >= inicio && agora < inicio + 300     ? ESTAGIO_0 : 0;
    if (!e) return 0; /* longe ou já passou */
    *feitos |= e - 1; /* os estágios anteriores não avisam mais */
    if (*feitos & e) return 0;
    *feitos |= e;
    return e;
}

void texto_reuniao(int estagio, const Reuniao *r, int n, long long agora, char *out, int max) {
    int k = 0;
    out[0] = 0;
    for (int i = 0; i < n && k < max - 1; i++) {
        char a[REUNIAO_ASSUNTO * 4 + 4];
        truncar_cp(r[i].assunto[0] ? r[i].assunto : "(sem assunto)", REUNIAO_ASSUNTO, a, sizeof a);
        long long falta = r[i].inicio - agora, min = (falta + 59) / 60;
        int hh = (int)(r[i].inicio % 86400 / 3600), mm = (int)(r[i].inicio % 3600 / 60);
        const char *q = k ? "\n" : "";
        if (estagio == ESTAGIO_60 && min >= 60)
            k += snprintf(out + k, (size_t)(max - k), "%sReuni\xc3\xa3o em 1h: %s \xc3\xa0s %02d:%02d", q, a, hh, mm);
        else if (estagio == ESTAGIO_60)
            k += snprintf(out + k, (size_t)(max - k), "%sReuni\xc3\xa3o em %d min: %s \xc3\xa0s %02d:%02d", q, (int)min, a,
                          hh, mm);
        else if (estagio == ESTAGIO_3)
            k += snprintf(out + k, (size_t)(max - k), "%sEm %d min: %s", q, (int)(min < 1 ? 1 : min), a);
        else k += snprintf(out + k, (size_t)(max - k), "%sCome\xc3\xa7ou: %s", q, a);
    }
    if (k >= max) out[max - 1] = 0;
}

int reuniao_agora(const Reuniao *r, int n, long long agora) {
    for (int i = 0; i < n; i++)
        if (r[i].inicio <= agora && agora < r[i].fim) return 1;
    return 0;
}

static int igual_ascii(const char *a, const char *b, int n) {
    for (int i = 0; i < n; i++) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x |= 32;
        if (y >= 'A' && y <= 'Z') y |= 32;
        if (!x || x != y) return 0;
    }
    return 1;
}

int remetente_ignorado(const char *nome, const char *endereco, const char *lista) {
    while (*lista) {
        while (*lista == ',' || *lista == ';' || *lista == ' ') lista++;
        const char *f = lista;
        while (*f && *f != ',' && *f != ';') f++;
        int n = (int)(f - lista);
        while (n > 0 && lista[n - 1] == ' ') n--;
        for (const char *p = nome; n && *p; p++)
            if (igual_ascii(p, lista, n)) return 1;
        for (const char *p = endereco; n && *p; p++)
            if (igual_ascii(p, lista, n)) return 1;
        lista = f;
    }
    return 0;
}

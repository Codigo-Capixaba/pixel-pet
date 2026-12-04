#include "versao.h"

#include <string.h>

static int ler_num(const char **s, int *n) {
    if (**s < '0' || **s > '9') return 0;
    *n = 0;
    while (**s >= '0' && **s <= '9') {
        if (*n > 99999) return 0;
        *n = *n * 10 + (*(*s)++ - '0');
    }
    return 1;
}

int versao_ler(const char *s, int v[3]) {
    if (!s || *s++ != 'v') return 0;
    for (int i = 0; i < 3; i++) {
        if (!ler_num(&s, &v[i])) return 0;
        if (i < 2 && *s++ != '.') return 0;
    }
    return *s == 0;
}

int versao_mais_nova(const char *atual, const char *outra) {
    int a[3], b[3];
    if (!versao_ler(atual, a) || !versao_ler(outra, b)) return 0;
    for (int i = 0; i < 3; i++)
        if (a[i] != b[i]) return b[i] > a[i];
    return 0;
}

int json_tag(const char *json, char *out, int max) {
    const char *p = strstr(json, "\"tag_name\"");
    if (!p) return 0;
    p += 10;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p++ != ':') return 0;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p++ != '"') return 0;
    int n = 0;
    while (*p && *p != '"') {
        if (n >= max - 1 || *p == '\\') return 0;
        out[n++] = *p++;
    }
    out[n] = 0;
    return *p == '"' && n > 0;
}

static int hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int sha_hex(const char *txt, unsigned char out[32]) {
    if ((unsigned char)txt[0] == 0xEF && (unsigned char)txt[1] == 0xBB && (unsigned char)txt[2] == 0xBF) txt += 3;
    while (*txt == ' ' || *txt == '\t' || *txt == '\n' || *txt == '\r') txt++;
    for (int i = 0; i < 32; i++) {
        int a = hex(txt[2 * i]), b = a < 0 ? -1 : hex(txt[2 * i + 1]);
        if (a < 0 || b < 0) return 0;
        out[i] = (unsigned char)(a << 4 | b);
    }
    return hex(txt[64]) < 0;
}

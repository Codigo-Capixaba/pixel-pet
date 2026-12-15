#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include "biblia.h"
#include "versiculos.h"

#pragma clang diagnostic ignored "-Wc23-extensions"
static const unsigned char BIBLIA[] = {
#embed "biblia.bin"
};

static const unsigned char MISTURA[10] = { 0, 1, 0, 1, 0, 2, 0, 1, 0, 1 };

int biblia_vez(unsigned semente, int pos, const int *tam, int *grupo) {
    if (pos < 0) return -1;
    int g = MISTURA[pos % 10], antes = 0, por_dez = 0;
    for (int i = 0; i < 10; i++) {
        por_dez += MISTURA[i] == g;
        antes += MISTURA[i] == g && i < pos % 10;
    }
    if (tam[g] <= 0) return -1;
    int k = pos / 10 * por_dez + antes, volta = k / tam[g];
    int *v = malloc(sizeof *v * (size_t)tam[g]);
    if (!v) return -1;
    embaralhar(semente + (unsigned)(volta * BIBLIA_GRUPOS + g) * 0x9E3779B1u, v, tam[g]);
    int i = v[k % tam[g]];
    free(v);
    *grupo = g;
    return i;
}

typedef BOOL (WINAPI *FnCriar)(DWORD, void *, HANDLE *);
typedef BOOL (WINAPI *FnAbrir)(HANDLE, const void *, SIZE_T, void *, SIZE_T, SIZE_T *);
typedef BOOL (WINAPI *FnFechar)(HANDLE);

char *biblia_abrir(void) {
    HMODULE dll = LoadLibraryExW(L"cabinet.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll) return NULL;
    FnCriar criar = (FnCriar)(void *)GetProcAddress(dll, "CreateDecompressor");
    FnAbrir abrir = (FnAbrir)(void *)GetProcAddress(dll, "Decompress");
    FnFechar fechar = (FnFechar)(void *)GetProcAddress(dll, "CloseDecompressor");
    HANDLE d = NULL;
    SIZE_T n = 0;
    char *t = NULL;
    if (criar && abrir && fechar && criar(5 /* LZMS */, NULL, &d)) {
        abrir(d, BIBLIA, sizeof BIBLIA, NULL, 0, &n); /* só o tamanho */
        t = n ? malloc(n + 1) : NULL;
        if (t && !abrir(d, BIBLIA, sizeof BIBLIA, t, n, &n)) { free(t); t = NULL; }
        if (t) t[n] = 0;
        fechar(d);
    }
    FreeLibrary(dll);
    return t;
}

static const char *seguinte(const char *p) {
    while (*p && *p != '\n') p++;
    return *p ? p + 1 : p;
}

int biblia_versiculo(unsigned semente, int pos, char *out, int max) {
    char *t = biblia_abrir();
    if (!t) return 0;
    int tam[BIBLIA_GRUPOS] = { 0 }, g = 0, ok = 0;
    for (const char *p = t; *p; p = seguinte(p))
        if (*p >= '1' && *p < '1' + BIBLIA_GRUPOS) tam[*p - '1']++;
    int i = biblia_vez(semente, pos, tam, &g);
    for (const char *p = t; i >= 0 && *p; p = seguinte(p))
        if (*p == '1' + g && i-- == 0) ok = versiculo_texto(p + 1, out, max);
    free(t);
    return ok;
}

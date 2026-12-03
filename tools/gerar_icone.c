/* Gera o .ico do exe a partir do mesmo quadro da bandeja (SPR_PARADO, corpo 16x16).
   Uso: gerar_icone <saida.ico>. Chamado pelo build.ps1 antes de compilar o app. */
#include <stdio.h>
#include <string.h>
#include "../src/sprites.h"

#define BASE 16
#define NCORES 16
static const int TAMANHOS[] = { 16, 32, 48, 64, 128, 256 }; /* múltiplos de 16: pixel nítido */
#define NTAM ((int)(sizeof TAMANHOS / sizeof TAMANHOS[0]))

static int indice(char c) {
    for (int i = 0; i < NQ(PALETA); i++)
        if (PALETA[i].c == c) return i + 1; /* 0 fica pro transparente */
    return 0;
}

static char pixel(int x, int y) { return SPR_PARADO[0][y][x + 2]; }

static void u16(FILE *f, unsigned v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); }
static void u32(FILE *f, unsigned v) { u16(f, v & 0xFFFF); u16(f, v >> 16); }

/* 4 bpp com máscara AND: cabe a paleta toda e a borda fica seca como no sprite */
static unsigned bytes_linha_cor(int s) { return (unsigned)((s * 4 + 31) / 32 * 4); }
static unsigned bytes_linha_mascara(int s) { return (unsigned)((s + 31) / 32 * 4); }
static unsigned tamanho_imagem(int s) {
    return 40 + NCORES * 4 + (bytes_linha_cor(s) + bytes_linha_mascara(s)) * (unsigned)s;
}

static void escrever_imagem(FILE *f, int s) {
    int k = s / BASE;
    u32(f, 40); u32(f, (unsigned)s); u32(f, (unsigned)s * 2); u16(f, 1); u16(f, 4);
    u32(f, 0); u32(f, 0); u32(f, 0); u32(f, 0); u32(f, NCORES); u32(f, 0);
    for (int i = 0; i < NCORES; i++) {
        unsigned rgb = i >= 1 && i <= NQ(PALETA) ? PALETA[i - 1].rgb : 0;
        fputc(rgb & 255, f); fputc(rgb >> 8 & 255, f); fputc(rgb >> 16 & 255, f); fputc(0, f);
    }
    unsigned char linha[128];
    for (int y = s - 1; y >= 0; y--) { /* DIB é de baixo pra cima */
        memset(linha, 0, sizeof linha);
        for (int x = 0; x < s; x++) {
            int c = indice(pixel(x / k, y / k));
            linha[x / 2] |= (unsigned char)(x % 2 ? c : c << 4);
        }
        fwrite(linha, 1, bytes_linha_cor(s), f);
    }
    for (int y = s - 1; y >= 0; y--) {
        memset(linha, 0, sizeof linha);
        for (int x = 0; x < s; x++)
            if (pixel(x / k, y / k) == '.') linha[x / 8] |= (unsigned char)(0x80 >> x % 8);
        fwrite(linha, 1, bytes_linha_mascara(s), f);
    }
}

int main(int argc, char **argv) {
    if (argc != 2 || NQ(PALETA) >= NCORES) return 2;
    FILE *f = fopen(argv[1], "wb");
    if (!f) return 1;
    u16(f, 0); u16(f, 1); u16(f, NTAM);
    unsigned offset = 6 + 16 * NTAM;
    for (int i = 0; i < NTAM; i++) {
        int s = TAMANHOS[i];
        fputc(s >= 256 ? 0 : s, f); fputc(s >= 256 ? 0 : s, f);
        fputc(NCORES, f); fputc(0, f); u16(f, 1); u16(f, 4);
        u32(f, tamanho_imagem(s)); u32(f, offset);
        offset += tamanho_imagem(s);
    }
    for (int i = 0; i < NTAM; i++) escrever_imagem(f, TAMANHOS[i]);
    return fclose(f) != 0;
}

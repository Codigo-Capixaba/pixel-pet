#!/usr/bin/env python3
"""Gera as folhas docs/variantes*.png lendo src/sprites.h e src/bichos.h.

Uso: python tools/gerar_variantes.py      (precisa de Pillow: pip install pillow)
Rode depois de mexer em sprites, bichos ou nos textos do balão.
"""
import json
import re
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

RAIZ = Path(__file__).resolve().parent.parent
ESC = 5                      # px por pixel de sprite
CEL_W, CEL_H, PASSO_X, PASSO_Y = 102, 90, 106, 104
COL_NORMAL, COL_FONE, TOPO = 172, 652, 70
LARGURA = 1120

FUNDO, CELULA = (30, 30, 36), (42, 42, 51)
TEXTO, SUAVE = (232, 232, 240), (138, 138, 150)

# (pose, rótulo); ESTRELA e NOTA ficam de fora: são desenhadas nas linhas extras
POSES = [
    ('PARADO', 'Parado'), ('ANDAR', 'Andando'), ('SENTADO', 'Sentado'), ('DORMINDO', 'Dormindo'),
    ('PEGO', 'Pego'), ('CAINDO', 'Caindo'), ('POUSO', 'Pousando'), ('PULO', 'Pulando'),
    ('ACENO', 'Acenando'), ('ESCALANDO', 'Escalando'), ('CHUTANDO', 'Chutando'),
    ('TRABALHANDO', 'No notebook'), ('OUVINDO', 'Dancinha'),
    ('PEGANDO', 'V\u00f4lei: pega'), ('LEVANTANDO', 'V\u00f4lei: levanta'), ('SAQUE', 'V\u00f4lei: saque'),
]
MAX_POR_COLUNA = 4  # mais quadros que isso (o saque tem 6): normal e fone vão em linhas separadas

# nome do arquivo quando difere do id do bicho em bichos.h (links do README)
ARQUIVOS = {'FANTASMA': 'fantasminha', 'ROBO': 'robozinho', 'GOTA': 'gotinha'}

# mesmos textos do balão em src/main.c (desenhar_balao)
BALOES = ['Cerebrando\u2026', 'Chegou novidade!']


def fonte(tam, negrito=False):
    for nome in ('segoeuib.ttf' if negrito else 'segoeui.ttf', 'DejaVuSans-Bold.ttf' if negrito else 'DejaVuSans.ttf'):
        for pasta in ('C:/Windows/Fonts/', '/usr/share/fonts/truetype/dejavu/', ''):
            try:
                return ImageFont.truetype(pasta + nome, tam)
            except OSError:
                pass
    return ImageFont.load_default(tam)


def ler_c(caminho):
    return (RAIZ / caminho).read_text(encoding='utf-8')


def ler_paletas(txt):
    return {
        m.group(1): {c: tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) for c, h in re.findall(r"\{ '(.)', 0x([0-9A-Fa-f]{6}) \}", m.group(2))}
        for m in re.finditer(r'static const Cor (\w+)\[\] = \{(.*?)\};', txt, re.S)
    }


def ler_matrizes(txt, defines):
    """nome -> lista de quadros; cada quadro é uma lista de linhas ('.' = transparente)."""
    saida = {}
    for m in re.finditer(r'static const char \*const (\w+)((?:\[\w*\])+) = \{(.*?)\};', txt, re.S):
        nome, dims, corpo = m.groups()
        linhas = re.findall(r'"([^"]*)"', corpo)
        dim = re.findall(r'\[(\w*)\]', dims)
        alt = defines[dim[1]] if len(dim) == 2 else len(linhas)
        saida[nome] = [linhas[i:i + alt] for i in range(0, len(linhas), alt)]
    return saida


def desenhar_quadro(img, quadro, x, y, paleta, escala=ESC):
    d = ImageDraw.Draw(img)
    for j, linha in enumerate(quadro):
        for i, c in enumerate(linha):
            if c == '.':
                continue
            cor = paleta.get(c)
            if cor:
                d.rectangle([x + i * escala, y + j * escala, x + (i + 1) * escala - 1, y + (j + 1) * escala - 1], fill=cor)


def celula(img, x, y, quadro, paleta, z=None):
    ImageDraw.Draw(img).rectangle([x, y, x + CEL_W - 1, y + CEL_H - 1], fill=CELULA)
    desenhar_quadro(img, quadro, x + 1, y + 5, paleta)
    if z:
        desenhar_quadro(img, z, x + 74, y + 8, paleta, 3)


def balao(img, texto, x, y_base, borda):
    f = fonte(15)
    d = ImageDraw.Draw(img)
    pad = ESC * 2
    tw = int(d.textlength(texto, font=f))
    bw, bh = tw + pad * 2, 19 + pad
    y = y_base - bh
    for j in range(bh):
        for i in range(bw):
            if (i in (0, bw - 1)) and (j in (0, bh - 1)):
                continue
            na_borda = i in (0, bw - 1) or j in (0, bh - 1)
            img.putpixel((x + i, y + j), borda if na_borda else (255, 255, 255))
    d.text((x + pad, y + pad // 2 - 1), texto, font=f, fill=(43, 29, 23))


def cena_balao(img, x, y, quadro, paleta, estrela, texto, borda):
    ImageDraw.Draw(img).rectangle([x, y + 55, x + CEL_W - 1, y + 55 + CEL_H - 1], fill=CELULA)
    desenhar_quadro(img, quadro, x + 1, y + 60, paleta)
    ex, ey = x + CEL_W // 2 - len(estrela[0]) * ESC // 2, y + 55 - (len(estrela) + 1) * ESC
    desenhar_quadro(img, estrela, ex, ey, paleta)
    balao(img, texto, x + CEL_W - ESC * 3, ey + len(estrela) * ESC // 2, borda)


def folha(titulo, sem, fone, paleta, extras=None, estrela=None, borda=(156, 74, 48)):
    # cada linha: (rótulo, [(coluna, quadros)]); pose comprida demais ocupa duas linhas
    linhas = []
    for p, r in POSES:
        if not (sem.get(p) or fone.get(p)):
            continue
        if max(len(sem.get(p, [])), len(fone.get(p, []))) > MAX_POR_COLUNA:
            linhas.append((r, [(COL_NORMAL, sem.get(p, []))]))
            linhas.append((r + ' (fone)', [(COL_NORMAL, fone.get(p, []))]))
        else:
            linhas.append((r, [(COL_NORMAL, [] if p == 'OUVINDO' else sem.get(p, [])), (COL_FONE, fone.get(p, []))]))
    extras = extras or []
    altura = TOPO + len(linhas) * PASSO_Y + 140 + sum(h for _, h, _ in extras) + 20
    img = Image.new('RGB', (LARGURA, altura), FUNDO)
    d = ImageDraw.Draw(img)
    d.text((19, 16), titulo, font=fonte(18, True), fill=TEXTO)
    d.text((COL_NORMAL, 47), 'Normal', font=fonte(13), fill=SUAVE)
    d.text((COL_FONE, 47), 'Com fone (tocando m\u00fasica)', font=fonte(13), fill=SUAVE)

    for k, (rotulo, colunas) in enumerate(linhas):
        y = TOPO + k * PASSO_Y
        d.text((18, y + CEL_H // 2 - 8), rotulo, font=fonte(13), fill=TEXTO)
        for col, quadros in colunas:
            for i, q in enumerate(quadros):
                celula(img, col + i * PASSO_X, y, q, paleta, z=extras_z(rotulo))
    y = TOPO + len(linhas) * PASSO_Y
    d.text((18, y + 80), 'Pensando (bal\u00e3o)', font=fonte(13), fill=TEXTO)
    base = sem['PARADO'][0]
    for i, texto in enumerate(BALOES):
        cena_balao(img, (COL_NORMAL, COL_FONE)[i], y, base, paleta, estrela, texto, borda)
    y += 140
    for rotulo, h, desenho in extras:
        d.text((18, y + h // 2 - 8), rotulo, font=fonte(13), fill=TEXTO)
        desenho(img, y)
        y += h
    return img


Z_QUADRO = None


def extras_z(rotulo):
    return Z_QUADRO if rotulo == dict(POSES)['DORMINDO'] else None


def folha_hd(titulo, dir_hd, paleta, estrela, borda):
    """Folha de variantes para bicho com sprites HD (lê tools/hd/<slug>/manifest.json)."""
    man = json.loads((dir_hd / 'manifest.json').read_text(encoding='utf-8'))
    q_by_id = {q['id']: q for q in man['quadros']}
    imgs_q = {}
    for q in man['quadros']:
        arq = q['arquivo']
        if arq not in imgs_q:
            imgs_q[arq] = Image.open(dir_hd / arq).convert('RGBA')
    fones_loc = man.get('fones', [])
    if fones_loc:
        imgs_f = [Image.open(dir_hd / f['arquivo']).convert('RGBA') for f in fones_loc]
    elif 'fones' in man:
        imgs_f = []
    else:
        dir_f = dir_hd.parent / '_fones'
        imgs_f = [Image.open(dir_f / f'fone_{fid}.png').convert('RGBA') for fid in ('frente', 'lado', 'costas')]

    def quadro_hd(qid, com_fone):
        q = q_by_id[qid]
        im = imgs_q[q['arquivo']].copy()
        if com_fone and q.get('fone_tipo', 0) > 0 and imgs_f:
            fx, fy, fw, fh = q['fone_rect']
            fim = imgs_f[q['fone_tipo'] - 1].resize((fw, fh), Image.LANCZOS)
            im.paste(fim, (fx, fy), fim)
        sx, sy, rot, dy = q.get('sx', 100), q.get('sy', 100), q.get('rot', 0), q.get('dy', 0)
        if sx != 100 or sy != 100:
            bb = im.getbbox()
            if bb:
                c = im.crop(bb)
                nw, nh = max(1, int(round(c.width * sx / 100))), max(1, int(round(c.height * sy / 100)))
                r = c.resize((nw, nh), Image.LANCZOS)
                t = Image.new('RGBA', im.size, (0, 0, 0, 0))
                t.paste(r, ((bb[0] + bb[2] - nw) // 2, bb[3] - nh + dy), r)
                im = t
        if rot:
            im = im.rotate(rot, resample=Image.BICUBIC, expand=False, center=(im.width / 2, im.height * 0.72))
        return im

    def colar_hd(dst, x, y, im, z=None):
        ImageDraw.Draw(dst).rectangle([x, y, x + CEL_W - 1, y + CEL_H - 1], fill=CELULA)
        fit = im.resize((CEL_W - 4, int((CEL_W - 4) * im.height / im.width)), Image.LANCZOS)
        dst.paste(fit, (x + (CEL_W - fit.width) // 2, y + CEL_H - 4 - fit.height), fit)
        if z:
            desenhar_quadro(dst, z, x + 74, y + 8, paleta, 3)

    linhas = []
    for p, r in POSES:
        qs_s, qs_f = man['pose'].get(p, []), man['fone'].get(p, [])
        if not (qs_s or qs_f):
            continue
        if max(len(qs_s), len(qs_f)) > MAX_POR_COLUNA:
            linhas.append((r, [(COL_NORMAL, qs_s, False)]))
            linhas.append((r + ' (fone)', [(COL_NORMAL, qs_f, True)]))
        else:
            linhas.append((r, [(COL_NORMAL, [] if p == 'OUVINDO' else qs_s, False), (COL_FONE, qs_f, True)]))

    altura = TOPO + len(linhas) * PASSO_Y + 140 + 20
    img = Image.new('RGB', (LARGURA, altura), FUNDO)
    d = ImageDraw.Draw(img)
    d.text((19, 16), titulo + ' (HD)', font=fonte(18, True), fill=TEXTO)
    d.text((COL_NORMAL, 47), 'Normal', font=fonte(13), fill=SUAVE)
    d.text((COL_FONE, 47), 'Com fone (tocando m\u00fasica)', font=fonte(13), fill=SUAVE)

    for k, (rotulo, colunas) in enumerate(linhas):
        y = TOPO + k * PASSO_Y
        d.text((18, y + CEL_H // 2 - 8), rotulo, font=fonte(13), fill=TEXTO)
        for col, qids, com_fone in colunas:
            for i, qid in enumerate(qids):
                colar_hd(img, col + i * PASSO_X, y, quadro_hd(qid, com_fone), z=extras_z(rotulo))

    y = TOPO + len(linhas) * PASSO_Y
    d.text((18, y + 80), 'Pensando (bal\u00e3o)', font=fonte(13), fill=TEXTO)
    base = quadro_hd(man['pose']['PARADO'][0], False)
    for i, texto in enumerate(BALOES):
        cx = (COL_NORMAL, COL_FONE)[i]
        colar_hd(img, cx, y + 55, base)
        ex, ey = cx + CEL_W // 2 - len(estrela[0]) * ESC // 2, y + 55 - (len(estrela) + 1) * ESC
        desenhar_quadro(img, estrela, ex, ey, paleta)
        balao(img, texto, cx + CEL_W - ESC * 3, ey + len(estrela) * ESC // 2, borda)
    return img


def main():
    global Z_QUADRO
    sprites, bichos = ler_c('src/sprites.h'), ler_c('src/bichos.h')
    defines = {k: int(v) for k, v in re.findall(r'#define (\w+)\s+(\d+)', sprites + ler_c('src/pet.h'))}
    mats = {**ler_matrizes(sprites, defines), **ler_matrizes(bichos, defines)}
    pals = ler_paletas(sprites + bichos)
    Z_QUADRO = mats['SPR_LETRA_Z'][0]
    estrela = mats['SPR_ESTRELA'][3]

    def quadros(prefixo, pose, fone):
        nome = f'{prefixo}_{pose}' + ('_FONE' if fone and pose != 'OUVINDO' else '')
        if nome not in mats and prefixo == 'SPR':  # poses do vôlei do original saem do gerador de bichos
            nome = 'B_ORIGINAL' + nome[3:]
        return mats.get(nome, [])

    def desenho_estrela_nota(img, y):
        p = pals['PALETA']
        for i, q in enumerate(mats['SPR_ESTRELA']):
            desenhar_quadro(img, q, COL_NORMAL + 10 + i * 70, y + 28, p)
        desenhar_quadro(img, mats['SPR_NOTA'][0], COL_FONE + 20, y + 25, p, 6)

    def desenho_bola(img, y):
        for i, q in enumerate(mats['SPR_BOLA']):
            desenhar_quadro(img, q, COL_NORMAL + 10 + i * 80, y + 20, pals['PALETA'], 5)

    def desenho_volei(img, y):
        p = {**pals['PALETA'], **pals['PALETA_VOLEI']}
        for i, q in enumerate(mats['SPR_VOLEI']):
            desenhar_quadro(img, q, COL_NORMAL + 10 + i * 80, y + 20, p, 5)

    def desenho_plat(img, y):
        desenhar_quadro(img, mats['SPR_PLAT'][0], COL_NORMAL + 10, y + 30, pals['PALETA'], 4)

    extras_original = [
        ('Pensando (estrela) e nota', 104, desenho_estrela_nota),
        ('Bola (rolando)', 104, desenho_bola),
        ('Bola de v\u00f4lei (girando)', 104, desenho_volei),
        ('Plataforma', 104, desenho_plat),
    ]

    saidas = []
    tabela = re.findall(r'\{ L"([^"]*)", (PALETA|PAL_\w+),', bichos)
    for nome_c, pal in tabela:
        nome = re.sub(r'\\x([0-9a-fA-F]{4})', lambda m: chr(int(m.group(1), 16)), nome_c)
        if pal == 'PALETA':
            prefixo, arquivo, extras = 'SPR', 'variantes.png', extras_original
            titulo = 'Pet \u2014 todas as variantes'
        else:
            prefixo = 'B_' + pal[4:]
            slug = ARQUIVOS.get(pal[4:], pal[4:].lower().replace('_', '-'))
            arquivo, extras = f'variantes-{slug}.png', []
            titulo = f'{nome} \u2014 todas as variantes'
        sem = {p: quadros(prefixo, p, False) for p, _ in POSES}
        fone = {p: quadros(prefixo, p, True) for p, _ in POSES}
        paleta = {**pals['PALETA'], **pals[pal]}
        borda = paleta.get('D', (156, 74, 48))
        dir_hd = RAIZ / 'tools' / 'hd' / slug if pal != 'PALETA' else None
        if dir_hd and (dir_hd / 'manifest.json').exists():
            img = folha_hd(titulo, dir_hd, paleta, estrela, borda)
        else:
            img = folha(titulo, sem, fone, paleta, extras, estrela, borda)
        destino = RAIZ / 'docs' / arquivo
        img.save(destino)
        saidas.append(arquivo)
    print(f'{len(saidas)} folhas em docs/: ' + ', '.join(saidas))


if __name__ == '__main__':
    sys.exit(main())

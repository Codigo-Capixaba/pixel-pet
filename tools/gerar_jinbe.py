"""Desenha o Jinbe (tools/hd/jinbe/*.png + manifest.json), que tools/empacotar_hd.py embute no exe.

Uso: python tools/gerar_jinbe.py && python tools/empacotar_hd.py   (só biblioteca padrão)

Cada quadro é um plano 25x30 derivado da BASE, ampliado 2x com EPX/Scale2x e com os detalhes já na
resolução dobrada (52x61 células). Cada célula vira 5x5 px no PNG, que tem a proporção 24:20 da caixa HD.
"""
# ANATOMIA DO ROSTO (confira com a referência do anime antes de mexer em boca, comida ou expressão):
#   - BOCA = o risco ondulado azul-escuro (b) atravessando a parte de baixo do rosto (linhas 13-15 da BASE);
#     as duas PRESAS brancas (W) são os caninos de baixo, subindo dos cantos da boca.
#   - A bolota PRETA logo abaixo da boca (linhas 16-17 da BASE, colunas 9-11) é a BARBICHA no queixo, NÃO a
#     boca. Comida, hashi e mastigar vão na boca (o risco azul-escuro); a barbicha fica preta e parada.
#   - Blocos CREME acima dos olhos = SOBRANCELHAS grossas.
#   - Pedaços CREME dos lados do rosto = COSTELETAS (a barba branca cacheada das laterais).
#   - Zigue-zague vermelho no peito = tatuagem do sol; vermelho nos ombros e nos lados = a capa (atrás do corpo).
import json
import math
import struct
import zlib
from pathlib import Path

BASE = [  # D preto (contorno e cabelo), S cinza, Y dourado, B azul, b azul escuro, C creme,
          # W branco, O laranja, R vermelho, V roxo
    ".........DDD.........",
    "........DDDDD........",
    ".........DYD.........",
    ".......DDSDSDD.......",
    "......DDDSDSDDD......",
    ".....DDDDSDSDDDD.....",
    "....DDBDDSDSDDBDD....",
    "....DBBBBBBBBBBBD....",
    "...DDBCCBBBBBCCBDD...",
    "..DDBBCCCBBBCCCBBDD..",
    ".DDDBBBDBBBBBDBBBDDD.",
    ".DBBBBBBBBBBBBBBBBBD.",
    ".DBCBWBBBBBBBBBWBCBD.",
    "DDDCBWWBBbbbBBWWBCDDD",
    "DDCCBWWbbBBBbbWWBCCDD",
    ".DCCBbbBBBBBBBbbBCCD.",
    "DDCCBBBBBDDDBBBBBCCDD",
    "DDDRBBBBBDDDBBBBBRDDD",
    ".DRRRBBBBBBBBBBBRRRD.",
    ".RRDODDBRBRBRBDDODRR.",
    ".RDOOODDDRRRDDDOOODR.",
    ".DOODOOODDRDDOOODOOD.",
    ".DOODOOOODDDOOOODOOD.",
    "DOODOOOOODDDOOOOODOOD",
    "DOODVVVVVVVVVVVVVDOOD",
    "DBDOOOOODVWVDOOOOODBD",
    ".DDOOOOOOOOOOOOOOODD.",
    ".RDOOOOOOOOOOOOOOODR.",
    ".RDDBDDDDDDDDDDDBDDR.",
    "....DD.........DD....",
]
PW = 25                      # largura do plano (base + 2 colunas de cada lado)
W, H = 2 * PW + 2, 61        # 1 coluna livre de cada lado; linha 0 livre pra linha fina do coque
MARGEM = 1
XADREZ = 'OWV'               # quimono e faixa não arredondam entre si (estampa e faixa retas)
NITIDO = 'Gg'                # notebook: sem suavizar


# ---------- operações no plano ----------

def plano(linhas):
    return [list(l) for l in linhas]


COM_FONE = False  # poses de fone (main): a base já vem de fone, e os braços da pose vão por cima dele


def base():
    p = plano('..' + l + '..' for l in BASE)
    if COM_FONE:
        fone(p, 0)
    return p


def sobrepor(p, x0, y0, linhas):  # '_' mantém o que está embaixo
    for j, l in enumerate(linhas):
        for i, ch in enumerate(l):
            if ch != '_':
                p[y0 + j][x0 + i] = ch


def espelho(linhas):
    return [l[::-1] for l in linhas]


def sobrepor_par(p, x0, y0, linhas):  # lado esquerdo em x0 e o espelho do outro lado
    sobrepor(p, x0, y0, linhas)
    sobrepor(p, PW - x0 - len(linhas[0]), y0, espelho(linhas))


def tirar_linhas(p, tirar, em_cima):  # tira linhas do meio e põe vazias em cima (o resto desce)
    q = [l for k, l in enumerate(p) if k not in tirar]
    return [['.'] * PW for _ in range(em_cima)] + q


def espelhar_plano(p):
    return [l[::-1] for l in p]


# ---------- da grade ampliada ----------

def epx(p, reto):
    h, w = len(p), len(p[0])
    g = lambda x, y: p[y][x] if 0 <= x < w and 0 <= y < h else '.'
    out = [[''] * (2 * w) for _ in range(2 * h)]
    for y in range(h):
        for x in range(w):
            P, A, B, C, D = g(x, y), g(x, y - 1), g(x + 1, y), g(x - 1, y), g(x, y + 1)
            q1 = q2 = q3 = q4 = P
            if y < reto and P not in NITIDO:  # da faixa pra baixo: bloco reto, sem suavizar
                ok = lambda n: n not in NITIDO and not (P in XADREZ and n in XADREZ)
                if C == A and C != D and A != B and ok(A): q1 = A
                if A == B and A != C and B != D and ok(B): q2 = B
                if D == C and D != B and C != A and ok(C): q3 = C
                if B == D and B != A and D != C and ok(D): q4 = D
            out[2 * y][2 * x], out[2 * y][2 * x + 1] = q1, q2
            out[2 * y + 1][2 * x], out[2 * y + 1][2 * x + 1] = q3, q4
    return out


def cruzes(g, dy):
    """estampa: cruzinhas brancas de miolo laranja (3x3), depois do EPX pra ficarem nítidas; só onde o
    3x3 inteiro é laranja; a grade acompanha o corpo (dy = quanto o corpo desceu, em células)"""
    centros = [(x + 4, y + dy) for y in range(38, 48) for x in range(-3, W // 2 - 4)
               if (y % 6 == 1 and x % 6 == 2) or (y % 6 == 4 and x % 6 == 5)]
    centros += [(8 + 4, 52 + dy), (13 + 4, 54 + dy), (18 + 4, 53 + dy)]  # saia: zigue-zague
    for x, y in centros:
        for cx in (x, W - 1 - x):
            if 1 <= y < H - 2 and all(g[y + j][cx + i] == 'O' for i in (-1, 0, 1) for j in (-1, 0, 1)):
                for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    g[y + j][cx + i] = 'W'


def linha_fina(g, topo):
    """células 'L' em volta do contorno escuro até a linha topo (onde o vermelho chega na borda);
    o render desenha só 1 px de tela no lado que encosta"""
    marcar = [(x, y) for y in range(topo) for x in range(W)
              if g[y][x] == '.' and any(0 <= x + i < W and 0 <= y + j < H and g[y + j][x + i] == 'D'
                                        for i in (-1, 0, 1) for j in (-1, 0, 1))]
    for x, y in marcar:
        g[y][x] = 'L'




def quadro(p, dyf=0, dyc=0, dyb=0, olhos='normal', rosto=True, dxf=0):
    """p = plano 25x30; dyf = quanto o rosto desceu (linhas do plano), dyc = o ombro, dyb = a faixa;
    dxf = quanto o rosto foi pro lado (inclinado)"""
    assert len(p) == 30 and all(len(l) == PW for l in p), [len(l) for l in p]
    big = epx(p, 24 + dyb)
    g = [['.'] * W for _ in range(H - 1)]
    for y in range(H - 1):
        for x in range(2 * PW):
            g[y][x + MARGEM] = big[y][x]
    cruzes(g, 2 * dyb)
    cel = lambda px, py: (2 * px + MARGEM, 2 * py)
    if rosto:
        for px in (9 + dxf, 15 + dxf):  # olhos
            x, y = cel(px, 10 + dyf)
            if olhos == 'normal':
                g[y][x] = 'W'
            elif olhos == 'piscar':
                for i in range(-1, 3):
                    g[y][x + i] = 'B'
                    g[y + 1][x + i] = 'D'
                g[y + 1][x - 1] = g[y + 1][x + 2] = 'B'
            elif olhos == 'feliz':  # arco pra cima
                for i in range(-1, 3):
                    g[y][x + i] = g[y + 1][x + i] = 'B'
                g[y][x] = g[y][x + 1] = 'D'
                g[y + 1][x - 1] = g[y + 1][x + 2] = 'D'
            elif olhos == 'susto':  # olho branco arregalado com pupila
                for j in range(-1, 3):
                    for i in range(-1, 3):
                        g[y + j][x + i] = 'D' if 0 <= i <= 1 and 0 <= j <= 1 else 'W'
        for px in (7 + dxf, 8 + dxf):  # brilho na testa
            x, y = cel(px, 7 + dyf)
            if g[y + 1][x] == 'B':
                g[y + 1][x] = 'c'
    g.insert(0, ['.'] * W)
    linha_fina(g, 39 + 2 * dyc)
    return [''.join(r) for r in g]


# ---------- poses ----------

def sentado():  # corpo desce 2 linhas, saia encolhe, pés pra fora
    p = base()
    q = [['.'] * PW for _ in range(2)] + p[:26] + [p[27]] + [list('.DBBD' + 'D' * 15 + 'DBBD.')]
    return q


def sem_maos_baixas(p, dy=0):  # mãos que ficam penduradas ao lado do corpo
    p[25 + dy][3] = p[25 + dy][21] = 'D'


# braço levantado do lado esquerdo (cols 0-6): mão de nadadeira, pulso e a manga laranja descendo inteira
# até o ombro, onde se junta ao vermelho do casaco e à lateral do corpo (sem vão entre braço e corpo)
# a raiz da manga cobre o ombro e entra no peito: o braço fica na frente da capa (camada de trás)
MANGA_ATE_O_OMBRO = ["_DOOD__", "_DOOD__", "_DOOD__", "_DOOD__", "_DOOOD_", "_DOOOO_", "__DDOO_"]
BRACO_A = ["_DDD___", "DBBBD__", "DBBBD__", "_DBD___"] + MANGA_ATE_O_OMBRO   # linhas 10-20, mão por fora
BRACO_B = ["__DDD__", "_DBBBD_", "_DBBBD_", "__DBD__", "_DOOD__"] + MANGA_ATE_O_OMBRO  # linhas 9-20, mão pra dentro


# braço levantado: a manga pendurada daquele lado some (senão ficam dois braços). No lugar dela aparece a
# capa (vermelha, atrás do corpo), por fora do contorno do tronco, descendo até a ponta da capa na barra.
LATERAL_SEM_MANGA = [".DRRD_", ".DRRD_", "DRRD__", "DRRD__", "DRD___", ".RD___"]  # linhas 21-26, cols 2-7


def sem_manga(p, esq=True, dir_=True):
    if esq:
        sobrepor(p, 2, 21, LATERAL_SEM_MANGA)
    if dir_:
        sobrepor(p, PW - 8, 21, espelho(LATERAL_SEM_MANGA))


def bracos_pra_cima(p):
    sem_manga(p)
    sobrepor_par(p, 0, 10, BRACO_A)


def pes(p, esq, dir_):  # posição dos pés: 0 = no chão, 1 = levantado, -1/+1 desloca (balançando)
    for x0, modo in ((6, esq), (17, dir_)):
        azul = x0 if x0 == 6 else x0 + 1
        p[29][x0] = p[29][x0 + 1] = '.'
        p[28][azul] = 'D'
        if modo == 'chao':
            p[29][x0] = p[29][x0 + 1] = 'D'
            p[28][azul] = 'B'
        elif modo in (-1, 1):
            p[29][x0 + modo] = p[29][x0 + 1 + modo] = 'D'
            p[28][azul + modo] = 'B'


def fone(p, dy):
    """fone vermelho: arco por cima do cabelo e conchas dos lados da cabeça"""
    for x in range(7, 18):
        p[5 + dy][x] = 'H'
    for k, x in enumerate((6, 5, 4, 3, 2)):
        p[6 + dy + k][x] = 'H'
        p[6 + dy + k][PW - 1 - x] = 'H'
    sobrepor_par(p, 0, 11 + dy, ["_DHD", "DHhD", "DHhD", "DHhD", "DHhD", "_DD_"])


def notebook(p, tela_cursor, mao_esq, mao_dir):
    """notebook no colo (sentado: tudo 2 linhas abaixo); mãos digitando: linha 24 = alta, 25 = baixa"""
    sem_maos_baixas(p, 2)
    tela = "_gGGGGWWGGGGGg_" if tela_cursor else "_gGGGGGGGGGGGg_"
    sobrepor(p, 5, 22, ["_ggggggggggggg_", "_gGGGGGGGGGGGg_", tela, "_gGGGGGGGGGGGg_",
                        "_ggggggggggggg_", "ggggggggggggggg"])
    mao = ["_DD_", "DBBD", "_DD_"]
    sobrepor(p, 3, mao_esq, mao)
    sobrepor(p, 18, mao_dir, mao)


def parado():
    return quadro(base())


def andar():
    """4 passos: cabeça parada na horizontal; nos dois apoios (pés no chão) o corpo desce só 1 célula
    (tira 1 das 2 linhas da barra de baixo); nos passos, um pé no ar e o braço do outro lado sobe"""
    qs = []
    for esq, dir_, mao in (('chao', 'chao', 0), ('alto', 'chao', 21), ('chao', 'chao', 0), ('chao', 'alto', 3)):
        p = base()
        pes(p, esq, dir_)
        if mao:
            p[25][mao], p[24][mao], p[23][mao] = 'O', 'O', 'B'  # mão sobe 2 linhas
            qs.append(quadro(p))
        else:
            q = quadro(p)
            qs.append(['.' * W] + q[:57] + q[58:])
    return qs


def dormindo():  # o Z do sono é do app
    return [quadro(sentado(), 2, 2, 2, olhos='piscar')]


def pego():
    qs = []
    for d in (-1, 1):
        p = base()
        pes(p, d, d)
        qs.append(quadro(p, olhos='susto'))
    return qs


def caindo(olhos='susto'):
    p = base()
    bracos_pra_cima(p)
    pes(p, -1, 1)
    return quadro(p, olhos=olhos)


def pouso():
    p = tirar_linhas(base(), (4, 21), 2)
    return quadro(p, 1, 1, 0, olhos='piscar')


def chutando():
    """chute na bola: o pé direito vai pra frente (o render espelha) e o braço do outro lado sobe"""
    p = base()
    pes(p, 'chao', 1)
    p[25][3], p[24][3], p[23][3] = 'O', 'O', 'B'  # mão esquerda sobe 2 linhas, como no passo
    return quadro(p)


def aceno():
    qs = []
    for braco, y0 in ((BRACO_A, 10), (BRACO_B, 9)):
        p = base()
        sem_manga(p, esq=False)
        sobrepor(p, PW - 7, y0, espelho(braco))
        qs.append(quadro(p, olhos='feliz'))
    qs.append(quadro(base()))
    return qs


def de_costas():
    """de costas (desenho de referência): cabelo só na cabeça (coque e listra cinza); a capa vermelha começa num
    arco arredondado, como sobre ombros redondos, e desce cobrindo tudo até os pés, com 3 dobras"""
    b = base()
    p = [['.'] * PW for _ in range(30)]
    topo = lambda x: 13 + round(4 * ((x - 12) / 9) ** 2)  # borda de cima da capa, em arco
    capa = lambda x, y: y <= 27 and ((3 <= x <= 21 and y >= topo(x)) or (y >= 23 and 2 <= x <= 22))
    for y in range(18):  # cabelo: a silhueta da cabeça acima da capa
        for x in range(PW):
            if b[y][x] != '.' and not capa(x, y):
                p[y][x] = b[y][x] if b[y][x] in 'SY' else 'D'
    for y in range(3, 12):
        if p[y][11] == 'D':
            p[y][11] = p[y][13] = 'S'
    for y in range(30):
        for x in range(PW):
            if capa(x, y):
                borda = y == 27 or any(not capa(x + i, y + j) for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)))
                p[y][x] = 'D' if borda else ('r' if x in (8, 12, 16) and y >= topo(x) + 2 else 'R')
    return p


PE_COSTAS = ["DBBD", "DDDD"]  # linhas 28-29


def escalando():
    """de costas: só o pé de apoio aparece embaixo; braços levantados na frente"""
    p = de_costas()
    sobrepor(p, 5, 28, PE_COSTAS)  # pé de apoio (o outro está levantado, escondido pela capa)
    sobrepor(p, 1, 4, ["_DDD__", "DBBBD_", "DBBBD_", "_DBD__"] + ["_DOOD_"] * 9 + ["_DOOOD"])  # esquerdo no alto
    sobrepor(p, 18, 11, ["___DDD_", "__DBBBD", "__DBBBD", "___DBD_", "__DOOD_", "__DOOD_", "_DOOOD_"])  # direito embaixo
    return [quadro(p, rosto=False), quadro(espelhar_plano(p), rosto=False)]


def trabalhando(com_fone):
    qs = []
    for cursor, me, md in ((1, 24, 25), (1, 25, 24), (0, 25, 25)):
        p = sentado()
        notebook(p, cursor, me, md)
        if com_fone:
            fone(p, 2)
        qs.append(quadro(p, 2, 2, 2))
    return qs


def ouvindo():
    p = base()
    fone(p, 0)
    q1 = tirar_linhas(p, (26,), 1)  # cabeça balança: tudo acima da saia desce 1 linha
    return [quadro(p, olhos='feliz'), quadro(q1, 1, 1, 1, olhos='feliz')]


def levantando():  # vôlei: braços pra cima, olhando a bola
    return caindo('normal')


def saque():
    """segura, joga a bola, salta, arma o braço, bate e cai"""
    joga, bate, _ = aceno()
    return [parado(), joga, caindo('normal'), bate, chutando(), pouso()]


# ---------- rotina, carta e karatê ----------

MAO = ["_DD_", "DBBD", "_DD_"]
CAMA_W, CAMA_H = 60, 76  # cama na resolução dobrada: pouco mais larga que o corpo; mais alta (o Z acima)


def risco(g, x0, y0, x1, y1, c):
    """linha de 1 célula na grade de saída (resolução dobrada), por cima do que estiver lá"""
    n = max(abs(x1 - x0), abs(y1 - y0))
    for k in range(n + 1):
        g[round(y0 + (y1 - y0) * k / n)][round(x0 + (x1 - x0) * k / n)] = c


def grade(q):
    return [list(l) for l in q]


def texto(g):
    return [''.join(l) for l in g]


def cama():
    """dormindo na cama vista de cima e de frente (estilo Stardew/Pokémon): cabeceira em cima, a cabeça de frente
    (o rosto aprovado do PARADO, de olhos fechados, barbicha intacta) no travesseiro, o cobertor cobrindo o corpo
    na direção de quem olha, o lençol dobrado embaixo do queixo com as duas mãos por cima, peseira e pés da
    cama na linha do chão. Já na resolução dobrada, CAMA_W x CAMA_H: um pouco mais larga que o corpo e mais
    alta."""
    p = base()
    em_pe = quadro(p, olhos='piscar')
    dx = (CAMA_W - W) // 2           # a cabeça centrada na cama
    topo_cab = 9                     # linha da cama onde fica a linha 0 do quadro em pé
    qs = []
    for _ in range(1):
        g = [['.'] * CAMA_W for _ in range(CAMA_H)]

        def caixa(xa, ya, xb, yb, c):
            for y in range(ya, yb + 1):
                for x in range(xa, xb + 1):
                    g[y][x] = c

        chao = CAMA_H - 1
        caixa(0, 5, 3, chao, 'M'); caixa(CAMA_W - 4, 5, CAMA_W - 1, chao, 'M')         # colunas
        caixa(1, 4, 2, 4, 'M'); caixa(CAMA_W - 3, 4, CAMA_W - 2, 4, 'M')               # pomos
        caixa(0, chao - 4, 3, chao, 'm'); caixa(CAMA_W - 4, chao - 4, CAMA_W - 1, chao, 'm')  # pés
        caixa(4, 9, CAMA_W - 5, 27, 'M'); caixa(6, 8, CAMA_W - 7, 8, 'M')              # cabeceira, arredondada
        caixa(4, 27, CAMA_W - 5, 27, 'm')
        for x in (16, 29, 30, 43):                                                      # ripas da cabeceira
            caixa(x, 11, x, 25, 'm')
        caixa(4, 28, CAMA_W - 5, chao - 13, 'W')                                       # colchão
        trav = lambda x, y: 8 <= x <= CAMA_W - 9 and 20 <= y <= 46 and \
            not ((x in (8, CAMA_W - 9)) and y in (20, 46))
        for y in range(20, 47):                                                         # travesseiro
            for x in range(8, CAMA_W - 8):
                if trav(x, y):
                    borda = not all(trav(x + i, y + j) for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)))
                    g[y][x] = 'A' if borda or y == 45 else 'W'
        for y in range(H):                                                              # a cabeça no travesseiro
            for x in range(W):
                c = em_pe[y][x]
                if y < 37 and c not in '.R' and (c != 'L' or g[topo_cab + y][dx + x] == '.'):  # sem a capa
                    g[topo_cab + y][dx + x] = c
        caixa(4, 46, CAMA_W - 5, 50, 'W')                                               # lençol dobrado
        caixa(4, 46, CAMA_W - 5, 46, 'A'); caixa(4, 50, CAMA_W - 5, 50, 'A')
        caixa(4, 51, CAMA_W - 5, chao - 14, 'Q')                                        # cobertor
        caixa(4, chao - 14, CAMA_W - 5, chao - 14, 'q')
        for x, y0 in ((21, 54), (38, 54)):                                              # o volume das pernas
            caixa(x, y0, x, chao - 16, 'q')
        caixa(4, 51, 4, chao - 14, 'q'); caixa(CAMA_W - 5, 51, CAMA_W - 5, chao - 14, 'q')
        caixa(4, chao - 13, CAMA_W - 5, chao - 5, 'M'); caixa(4, chao - 13, CAMA_W - 5, chao - 13, 'm')  # peseira
        caixa(4, chao - 5, CAMA_W - 5, chao - 5, 'm')
        mao = ["..DDDD..", ".DBBBBD.", "DBccBBBD", "DBBBBBBD", "DbBbBbBD", ".DDDDDD."]  # as mãos por cima
        for x0 in (dx + 9, dx + W - 17):
            for j, l in enumerate(mao):
                for i, c in enumerate(l):
                    if c != '.':
                        g[45 + j][x0 + i] = c
        qs.append([''.join(l) for l in g[4:]])  # as linhas do Z, vazias, saem
    return qs


TIGELA = ["__WWWYWWW__", "DWWWWWWWWWD", "DRRRRRRRRRD", "DRRRRRRRRRD", "_DRRRRRRRD_", "__DDDDDDD__"]  # linhas 21-26


def boca_aberta(g, dy, grande):
    """abre a boca (o risco azul-escuro, não a barbicha): o vão escuro embaixo do meio da onda; as presas ficam.
    dy = quanto o corpo desceu na saída (sentado: 4)"""
    for y in range(29 + dy, (32 if grande else 31) + dy):
        for x in range(21 if grande else 23, 31 if grande else 29):
            if g[y][x] in 'Bb':
                g[y][x] = 'D'
    if grande:
        for x in range(23, 29):
            g[31 + dy][x] = 'R'  # língua


def almoco():
    """sentado com a tigela de arroz no colo: hashi na tigela, leva o arroz à BOCA (o risco azul-escuro, acima da
    barbicha), mastiga de olhos fechados abrindo e fechando a boca"""
    qs = []
    for k in range(4):
        p = sentado()
        sem_maos_baixas(p, 2)
        if k == 1:  # braço direito dobrado: a mão sobe até o lado da boca
            sobrepor(p, PW - 8, 23, espelho(LATERAL_SEM_MANGA))
            sobrepor(p, PW - 7, 15, espelho(BRACO_A))
        sobrepor(p, 7, 21, TIGELA)
        sobrepor(p, 3, 23, MAO)            # mão esquerda segurando a tigela
        if k != 1:
            sobrepor(p, 18, 23, MAO)       # mão direita com o hashi na tigela
        g = grade(quadro(p, 2, 2, 2, olhos='feliz' if k >= 2 else 'normal'))
        if k == 1:  # da mão até a boca entreaberta, com um grão na ponta
            boca_aberta(g, 4, False)
            risco(g, 44, 30, 29, 33, 'm')
            risco(g, 44, 33, 30, 34, 'm')
            g[33][27] = g[33][28] = g[34][28] = 'W'
        else:       # da mão até o arroz
            risco(g, 48, 50, 30, 44, 'm')
            risco(g, 48, 47, 31, 43, 'm')
            if k == 3:  # mastigando: boca aberta; no quadro 2, fechada
                boca_aberta(g, 4, True)
        qs.append(texto(g))
    return qs


def envelope(g, aberto, papel):
    """envelope na grade de saída: 22x12 células em (15, 39); fechado com o V e o lacre, aberto com a aba pra
    cima; papel = a carta saindo, com as linhas escritas"""
    x0, y0, x1, y1 = 15, 39, 36, 50
    if aberto:  # aba aberta: triângulo pra cima, atrás do papel
        for y in range(y0 - 6, y0 + 1):
            meia = (y - (y0 - 6)) * 11 // 6
            for x in range(25 - meia, 27 + meia):
                if x0 <= x <= x1:
                    borda = x in (25 - meia, 26 + meia) or y == y0 - 6
                    g[y][x] = 'D' if borda else 'E'
    if papel:
        for y in range(y0 - 9, y0 + 3):
            for x in range(19, 33):
                g[y][x] = 'D' if x in (19, 32) or y == y0 - 9 else 'W'
        for y in (y0 - 6, y0 - 3, y0):
            for x in range(21, 31 if y != y0 else 27):
                g[y][x] = 'g'
    for y in range(y0 + (3 if papel else 0), y1 + 1):  # frente do envelope
        for x in range(x0, x1 + 1):
            g[y][x] = 'D' if x in (x0, x1) or y in (y0, y1) or (papel and y == y0 + 3) else 'E'
    if not aberto:  # V da aba fechada e o lacre na ponta
        risco(g, x0 + 1, y0 + 1, 25, y0 + 6, 'D')
        risco(g, x1 - 1, y0 + 1, 26, y0 + 6, 'D')
        for y in (y0 + 6, y0 + 7):
            for x in (24, 25, 26, 27):
                g[y][x] = 'R'


def carta():
    """chegou a resposta: segura o envelope com as duas mãos; susto, abre a aba, a carta sai e ele sorri"""
    qs = []
    for olhos, aberto, papel in (('susto', False, False), ('normal', True, False), ('feliz', True, True)):
        p = base()
        sem_maos_baixas(p)
        sem = quadro(p, olhos=olhos)
        sobrepor(p, 4, 21, MAO)   # mãos nas colunas 5 e 17, segurando as pontas
        sobrepor(p, 16, 21, MAO)
        com = quadro(p, olhos=olhos)
        g = grade(sem)
        envelope(g, aberto, papel)
        for y in range(H):        # as mãos ficam por cima do envelope
            for x in range(W):
                if com[y][x] != sem[y][x]:
                    g[y][x] = com[y][x]
        qs.append(texto(g))
    return qs


def soco():
    """karatê de homem-peixe: guarda, recua o punho, soco reto pra direita (o render espelha), guarda de novo"""
    qs = []
    for k in range(3):
        p = base()
        pes(p, -1, 1)
        sem_maos_baixas(p)
        sobrepor(p, 6, 20, MAO)                     # punho esquerdo no peito
        if k == 0:
            sobrepor(p, 14, 20, MAO)                # punho direito no peito
        elif k == 1:
            sobrepor(p, 19, 23, MAO)                # punho direito recuado no quadril
        else:                                       # soco: braço direito esticado na horizontal
            sem_manga(p, esq=False)
            sobrepor(p, 17, 19, ["DDDDD", "OOOOO", "DDDDD"])
            sobrepor(p, 21, 18, ["_DDD", "DBBD", "DBBD", "DBBD", "_DDD"])
        qs.append(quadro(p))
    return qs + [qs[0]]


# braço meio erguido (espreguiçando): a mão na altura do ombro, por fora do rosto, e a manga até o ombro
BRACO_MEIO = ["_DDD___", "DBBBD__", "DBBBD__", "_DBD___"] + MANGA_ATE_O_OMBRO[4:]  # linhas 14-20


def espreguicar():
    """hora da pausa: braços meio erguidos de olhos fechados; braços retos pra cima com um bocejo (a BOCA, o risco
    azul-escuro, abre; as presas ficam e a barbicha preta não mexe); a mesma pose de boca fechada; sorriso. Os
    braços sempre na frente da capa (sem_manga põe a capa por fora do tronco, atrás)"""
    p = base()
    sem_manga(p)
    sobrepor_par(p, 0, 14, BRACO_MEIO)
    meio = quadro(p, olhos='piscar')
    p = base()
    bracos_pra_cima(p)
    fechada = quadro(p, olhos='piscar')
    g = grade(fechada)
    boca_aberta(g, 0, True)
    return [meio, texto(g), fechada, quadro(base(), olhos='feliz')]


ONDA_W, ONDA_H = 20, 36
ONDA_Y = 23  # linha do punho no soco (~41) menos o meio da onda (18)


def onda():
    """onda de água na frente do punho, já na resolução dobrada (sem EPX): arcos com centro em (-6, 18),
    abertos ±50°, que se afastam do punho"""
    qs = []
    for k in range(3):
        g = [['.'] * ONDA_W for _ in range(ONDA_H)]

        def arco(r, c, larg, ralo=False):
            for y in range(ONDA_H):
                for x in range(ONDA_W):
                    dx, dy = x + 0.5 + 6, y + 0.5 - 18
                    if abs(math.degrees(math.atan2(dy, dx))) <= 50 and abs(math.hypot(dx, dy) - r) <= larg / 2:
                        if not ralo or (x * 7 + y * 3) % 4:
                            g[y][x] = c

        gotas = {0: [(12, 9), (13, 26), (10, 4)], 1: [(17, 12), (18, 25), (15, 5)], 2: [(19, 8), (18, 30), (16, 17)]}
        if k == 0:
            arco(8, 'U', 2.4)
        elif k == 1:
            arco(8, 'A', 1.2)
            arco(13, 'U', 2.4)
            arco(14.4, 'W', 0.8)  # espuma na crista
        else:
            for r in (8, 13, 18):
                arco(r, 'A', 1.3, ralo=True)
        for x, y in gotas[k]:
            g[y][x] = 'A' if k else 'U'
        qs.append([''.join(l) for l in g])
    return qs


BRACO_COSTAS = ["_D_", "DOD", "DOD", "DOD", "DOD", "DOD", "DBD", "DBD", "_D_"]  # linhas 17-25, cols 0-2


def costas():
    """de costas parado (janela de casa): os dois pés no chão e os braços pra baixo, dos lados da capa"""
    p = de_costas()
    sobrepor_par(p, 5, 28, PE_COSTAS)
    sobrepor_par(p, 0, 17, BRACO_COSTAS)
    return [quadro(p, rosto=False)]


def soco_com_onda():
    """a guarda, o recuo, o soco com a onda se afastando em três quadros e a guarda de novo. Grade mais larga, com o
    corpo no meio: a onda sai pela direita"""
    guarda, recua, bate, _ = soco()
    qs = []
    for q, o in ((guarda, None), (recua, None), *((bate, o) for o in onda()), (guarda, None)):
        g = [['.'] * SOCO_W for _ in range(H)]
        for y in range(H):
            for x in range(W):
                g[y][(SOCO_W - W) // 2 + x] = q[y][x]
        for y, l in enumerate(o or []):
            for x, c in enumerate(l):
                x1 = (SOCO_W - W) // 2 + W - 4 + x
                if c != '.' and x1 < SOCO_W:
                    g[ONDA_Y + y][x1] = c
        qs.append(texto(g))
    return qs


SOCO_W = 74


# ---------- saída ----------

PALETA = {
    '.': (0, 0, 0, 0),
    'D': (0x14, 0x14, 0x18, 255), 'S': (0xA4, 0xA4, 0xAC, 255), 'Y': (0xF5, 0xB8, 0x2E, 255),
    'k': (0x4C, 0x5A, 0x80, 255), 'L': (0xC8, 0xC8, 0xC8, 128),  # L: linha clara em volta do contorno
    'B': (0x41, 0xC4, 0xFF, 255), 'b': (0x0E, 0x9B, 0xE8, 255), 'c': (0x9F, 0xE4, 0xFF, 255),
    'C': (0xFF, 0xEB, 0xB0, 255), 'W': (0xFF, 0xFF, 0xFF, 255), 'O': (0xFF, 0x98, 0x0A, 255),
    'R': (0xF2, 0x45, 0x3A, 255), 'r': (0xB8, 0x30, 0x2A, 255), 'V': (0x6C, 0x3B, 0xBA, 255),
    'G': (0x4A, 0x4A, 0x55, 255), 'g': (0x8C, 0x8C, 0x99, 255),
    'H': (0xD6, 0x45, 0x45, 255), 'h': (0x8E, 0x2B, 0x2B, 255), 'A': (0xBF, 0xE6, 0xF5, 255),
    'M': (0x8B, 0x5A, 0x2B, 255), 'm': (0x5E, 0x3A, 0x1A, 255), 'Q': (0x3F, 0xA3, 0x6B, 255),
    'q': (0x2B, 0x7A, 0x4E, 255), 'E': (0xF7, 0xF3, 0xE8, 255), 'U': (0x3F, 0xA9, 0xF5, 255),
}
CELULA = 5
PNG_W, PNG_H = 366, H * CELULA  # 24:20, a caixa HD_UW x HD_UH do src/hd.h
DIR = Path(__file__).resolve().parent / 'hd' / 'jinbe'


def png(q):
    h, w = len(q), len(q[0])
    cel = min(CELULA, PNG_H / h)  # a cama é mais alta que ele em pé: encolhe pra caber
    x0 = (PNG_W - w * cel) / 2
    colunas = [int((x + 0.5 - x0) // cel) for x in range(PNG_W)]
    linhas = b''
    for y in range(PNG_H):
        l = q[int((y + 0.5) // (PNG_H / h))]
        linhas += b'\0' + b''.join(bytes(PALETA[l[x] if 0 <= x < w else '.']) for x in colunas)
    bloco = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    return (b'\x89PNG\r\n\x1a\n' + bloco(b'IHDR', struct.pack('>IIBBBBB', PNG_W, PNG_H, 8, 6, 0, 0, 0))
            + bloco(b'IDAT', zlib.compress(linhas, 9)) + bloco(b'IEND', b''))


def poses(com_fone):
    global COM_FONE
    COM_FONE = com_fone
    p = {
        'PARADO': [parado(), quadro(base(), olhos='piscar')], 'ANDAR': andar(),
        'SENTADO': [quadro(sentado(), 2, 2, 2)], 'DORMINDO': dormindo(), 'PEGO': pego(),
        'CAINDO': [caindo()], 'POUSO': [pouso()], 'PULO': [pouso(), caindo('feliz'), parado()],
        'ACENO': aceno(), 'CHUTANDO': [chutando()],
        'PEGANDO': [quadro(tirar_linhas(base(), (4, 21), 2), 1, 1, 0)], 'LEVANTANDO': [levantando()], 'SAQUE': saque(),
        'ALMOCO': almoco(), 'CARTA': carta(), 'SOCO': soco_com_onda(), 'ESPREGUICAR': espreguicar(),
    }
    COM_FONE = False  # estes resolvem o fone do jeito deles
    p.update({'TRABALHANDO': trabalhando(com_fone), 'ESCALANDO': escalando(), 'OUVINDO': ouvindo(),
              'CAMA': cama(), 'COSTAS': costas()})
    return p


def main():
    DIR.mkdir(parents=True, exist_ok=True)
    for velho in DIR.glob('*.png'):
        velho.unlink()
    ids, quadros, mapas = {}, [], {}
    for chave, sufixo in (('pose', ''), ('fone', '_fone')):
        mapas[chave] = {}
        for pose, qs in poses(chave == 'fone').items():
            mapas[chave][pose] = []
            for i, q in enumerate(qs):
                assert len(q) >= H and all(len(l) == len(q[0]) for l in q), (pose, i)
                desenho = ''.join(q)
                if desenho not in ids:  # quadro repetido entra uma vez só
                    ids[desenho] = f'{pose.lower()}{sufixo}_{i}'
                    (DIR / f'{ids[desenho]}.png').write_bytes(png(q))
                    quadros.append({'id': ids[desenho], 'arquivo': f'{ids[desenho]}.png'})
                mapas[chave][pose].append(ids[desenho])
    man = {'nome': 'Jinbe', 'src_w': PNG_W, 'src_h': PNG_H, 'quadros': quadros, 'fones': [], **mapas}
    (DIR / 'manifest.json').write_text(json.dumps(man, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    print(f'{len(quadros)} quadros em {DIR}')


if __name__ == '__main__':
    main()

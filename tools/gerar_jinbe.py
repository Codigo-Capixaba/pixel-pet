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


# ---------- saída ----------

PALETA = {
    '.': (0, 0, 0, 0),
    'D': (0x14, 0x14, 0x18, 255), 'S': (0xA4, 0xA4, 0xAC, 255), 'Y': (0xF5, 0xB8, 0x2E, 255),
    'k': (0x4C, 0x5A, 0x80, 255), 'L': (0xC8, 0xC8, 0xC8, 128),  # L: linha clara em volta do contorno
    'B': (0x41, 0xC4, 0xFF, 255), 'b': (0x0E, 0x9B, 0xE8, 255), 'c': (0x9F, 0xE4, 0xFF, 255),
    'C': (0xFF, 0xEB, 0xB0, 255), 'W': (0xFF, 0xFF, 0xFF, 255), 'O': (0xFF, 0x98, 0x0A, 255),
    'R': (0xF2, 0x45, 0x3A, 255), 'r': (0xB8, 0x30, 0x2A, 255), 'V': (0x6C, 0x3B, 0xBA, 255),
    'G': (0x4A, 0x4A, 0x55, 255), 'g': (0x8C, 0x8C, 0x99, 255),
    'H': (0xD6, 0x45, 0x45, 255), 'h': (0x8E, 0x2B, 0x2B, 255),
}
CELULA = 5
PNG_W, PNG_H = 366, H * CELULA  # 24:20, a caixa HD_UW x HD_UH do src/hd.h
DIR = Path(__file__).resolve().parent / 'hd' / 'jinbe'


def png(q):
    lado = (PNG_W - W * CELULA) // 2
    vazio = bytes(PALETA['.'])
    linhas = b''
    for l in q:
        linha = b'\0' + vazio * lado + b''.join(bytes(PALETA[c]) * CELULA for c in l) + vazio * lado
        linhas += linha * CELULA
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
    }
    COM_FONE = False  # estes resolvem o fone do jeito deles
    p.update({'TRABALHANDO': trabalhando(com_fone), 'ESCALANDO': escalando(), 'OUVINDO': ouvindo()})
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
                assert len(q) == H and all(len(l) == W for l in q), (pose, i)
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
